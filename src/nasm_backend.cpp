#include "nasm_backend.hpp"

#include "assembly_builder.hpp"

#include <algorithm>
#include <optional>
#include <variant>
#include <vector>

namespace {
    // Decides where each slot and value lives on the stack. Slots keep their place for the whole
    // function. A value only needs one until its last use, and then a later value can take it over.
    class stack_layout
    {
    public:
        explicit stack_layout(const ir::function& function)
            : m_value_places(function.values.size(), 0)
            , m_last_uses(function.values.size(), 0)
            , m_place_count(function.slots.size())
        {
            const auto first_value_place = m_place_count;
            for (const auto& block : function.blocks)
            {
                place_values(block, first_value_place);
            }
        }

        [[nodiscard]] std::string address(ir::slot_id slot) const { return place_address(slot.index); }
        [[nodiscard]] std::string address(ir::value_id value) const { return place_address(m_value_places[value.index]); }
        [[nodiscard]] size_t size_in_bytes() const { return m_place_count * 8; }

    private:
        static std::string place_address(size_t place)
        {
            return "qword [rbp - " + std::to_string((place + 1) * 8) + "]";
        }

        struct step_values
        {
            std::vector<ir::value_id> used;
            std::optional<ir::value_id> set;
        };

        static std::optional<ir::value_id> value_in(const ir::operand& operand)
        {
            const auto* value = std::get_if<ir::value_id>(&operand);
            return value != nullptr ? std::optional(*value) : std::nullopt;
        }

        // The value that the end of a block reads, if it reads one
        static std::optional<ir::value_id> value_in(const ir::terminator& end)
        {
            if (const auto* branch = std::get_if<ir::branch>(&end))
            {
                return value_in(branch->condition);
            }
            if (const auto* leave = std::get_if<ir::leave>(&end))
            {
                return value_in(leave->result);
            }
            return {};
        }

        static step_values values_in(const ir::instruction& step)
        {
            step_values values;
            const auto use = [&values](const ir::operand& operand) {
                if (const auto value = value_in(operand))
                {
                    values.used.push_back(value.value());
                }
            };
            if (const auto* load = std::get_if<ir::load>(&step))
            {
                values.set = load->result;
            }
            else if (const auto* store = std::get_if<ir::store>(&step))
            {
                use(store->from);
            }
            else if (const auto* binary = std::get_if<ir::binary>(&step))
            {
                use(binary->lhs);
                use(binary->rhs);
                values.set = binary->result;
            }
            return values;
        }

        // Values never leave their block, so every block can use the same places
        void place_values(const ir::block& block, size_t first_place)
        {
            const auto step_count = block.instructions.size();
            for (size_t i = 0; i < step_count; ++i)
            {
                const auto values = values_in(block.instructions[i]);
                for (const auto value : values.used)
                {
                    m_last_uses[value.index] = i;
                }
                if (values.set.has_value())
                {
                    // A value that no step uses keeps its place
                    m_last_uses[values.set->index] = step_count;
                }
            }
            // The end of the block comes after every step, so its value has to last until then
            if (const auto value = value_in(block.end.value()))
            {
                m_last_uses[value->index] = step_count;
            }

            std::vector<size_t> free_places;
            size_t next_place = first_place;
            for (size_t i = 0; i < step_count; ++i)
            {
                const auto values = values_in(block.instructions[i]);
                for (const auto value : values.used)
                {
                    if (m_last_uses[value.index] == i)
                    {
                        free_places.push_back(m_value_places[value.index]);
                        m_last_uses[value.index] = step_count; // in case the step uses it twice
                    }
                }
                if (values.set.has_value())
                {
                    if (free_places.empty())
                    {
                        free_places.push_back(next_place++);
                    }
                    m_value_places[values.set->index] = free_places.back();
                    free_places.pop_back();
                }
            }
            m_place_count = std::max(m_place_count, next_place);
        }

        std::vector<size_t> m_value_places;
        std::vector<size_t> m_last_uses; // the position in the block of the step that last uses each value
        size_t m_place_count;
    };

    // The ending of the set instruction for a comparison, or nothing if this isn't one
    std::optional<std::string> comparison_condition(ir::operation op)
    {
        switch (op)
        {
            case ir::operation::equal: return "e";
            case ir::operation::not_equal: return "ne";
            case ir::operation::less: return "l";
            case ir::operation::less_equal: return "le";
            case ir::operation::greater: return "g";
            case ir::operation::greater_equal: return "ge";
            default: return {};
        }
    }

    class function_generator
    {
    public:
        function_generator(const ir::function& function, assembly_builder& output)
            : m_function(function)
            , m_output(output)
            , m_layout(function)
        {
        }

        void generate()
        {
            m_output.reserve_stack(m_layout.size_in_bytes());
            for (m_block = 0; m_block < m_function.blocks.size(); ++m_block)
            {
                const auto& block = m_function.blocks[m_block];
                m_output.write_label(label({ m_block }), block.label);
                for (const auto& step : block.instructions)
                {
                    std::visit(*this, step);
                }
                std::visit(*this, block.end.value());
            }
        }

        void operator()(const ir::load& step)
        {
            m_output.move("rax", m_layout.address(step.from));
            m_output.move(m_layout.address(step.result), "rax");
        }
        void operator()(const ir::store& step)
        {
            m_output.move("rax", text(step.from));
            m_output.move(m_layout.address(step.to), "rax");
        }
        void operator()(const ir::binary& step)
        {
            m_output.move("rax", text(step.lhs));
            m_output.move("rbx", text(step.rhs));
            if (const auto condition = comparison_condition(step.op))
            {
                m_output.compare_and_set("rax", "rbx", condition.value());
            }
            else if (step.op == ir::operation::add)
            {
                m_output.add("rax", "rbx");
            }
            else if (step.op == ir::operation::subtract)
            {
                m_output.sub("rax", "rbx");
            }
            else if (step.op == ir::operation::multiply)
            {
                m_output.mul("rax", "rbx");
            }
            else
            {
                m_output.div("rbx");
            }
            m_output.move(m_layout.address(step.result), "rax");
        }
        void operator()(const ir::jump& end)
        {
            go_to(end.to);
        }
        void operator()(const ir::branch& end)
        {
            m_output.move("rax", text(end.condition));
            m_output.compare_and_jump("rax", "0", label(end.if_false));
            go_to(end.if_true);
        }
        void operator()(const ir::leave& end)
        {
            m_output.move("rax", text(end.result));
            m_output.exit_program();
        }

    private:
        static std::string label(ir::block_id block)
        {
            return "L" + std::to_string(block.index);
        }
        [[nodiscard]] std::string text(const ir::operand& operand) const
        {
            if (const auto* number = std::get_if<int64_t>(&operand))
            {
                return std::to_string(*number);
            }
            return m_layout.address(std::get<ir::value_id>(operand));
        }
        void go_to(ir::block_id block)
        {
            // The next block follows straight on, so there is no need to jump to it
            if (block.index != m_block + 1)
            {
                m_output.jump_to_label(label(block));
            }
        }

        const ir::function& m_function;
        assembly_builder& m_output;
        stack_layout m_layout;
        size_t m_block = 0;
    };
}

std::string generate_nasm(const ir::program& program, target target)
{
    assembly_builder output(target);
    output.write_header();
    // Main is the only function until the language has them
    for (const auto& function : program.functions)
    {
        function_generator(function, output).generate();
    }
    return output.str();
}

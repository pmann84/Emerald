#include "nasm_backend.hpp"

#include "assembly_builder.hpp"
#include "overloaded.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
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
            return std::visit(overloaded{
                [](const ir::jump&) -> std::optional<ir::value_id> { return {}; },
                [](const ir::branch& branch) { return value_in(branch.condition); },
                [](const ir::leave& leave) { return value_in(leave.result); }
            }, end);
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
            std::visit(overloaded{
                [&](const ir::load& load) { values.set = load.result; },
                [&](const ir::store& store) { use(store.from); },
                [&](const ir::binary& binary) {
                    use(binary.lhs);
                    use(binary.rhs);
                    values.set = binary.result;
                },
                [&](const ir::convert& convert) {
                    use(convert.from);
                    values.set = convert.result;
                }
            }, step);
            return values;
        }

        // Values never leave their block, so every block can use the same places
        void place_values(const ir::block& block, size_t first_place)
        {
            const auto step_count = block.steps.size();
            for (size_t i = 0; i < step_count; ++i)
            {
                const auto values = values_in(block.steps[i].what);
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
                const auto values = values_in(block.steps[i].what);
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
            // Making room on the stack counts as part of the first statement
            const auto& first = m_function.blocks.front();
            m_output.set_source_line(first.steps.empty() ? first.end_line : first.steps.front().line);
            m_output.reserve_stack(m_layout.size_in_bytes());
            for (m_block = 0; m_block < m_function.blocks.size(); ++m_block)
            {
                const auto& block = m_function.blocks[m_block];
                m_output.write_label(label({ m_block }), block.label);
                for (const auto& step : block.steps)
                {
                    m_output.set_source_line(step.line);
                    std::visit(*this, step.what);
                }
                m_output.set_source_line(block.end_line);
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
            if (ir::type_of(m_function, step.lhs) == ir::type::floating)
            {
                float_operation(step.op);
            }
            else
            {
                integer_operation(step.op);
            }
            m_output.move(m_layout.address(step.result), "rax");
        }
        void operator()(const ir::convert& step)
        {
            // Booleans are kept as 1 and 0, so there is nothing to work out
            m_output.move("rax", text(step.from));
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
        // These work on rax and rbx, and leave the result in rax
        void integer_operation(ir::operation op)
        {
            switch (op)
            {
                case ir::operation::add: m_output.add("rax", "rbx"); break;
                case ir::operation::subtract: m_output.sub("rax", "rbx"); break;
                case ir::operation::multiply: m_output.mul("rax", "rbx"); break;
                case ir::operation::divide: m_output.div("rbx"); break;
                case ir::operation::equal: m_output.compare_and_set("rax", "rbx", "e"); break;
                case ir::operation::not_equal: m_output.compare_and_set("rax", "rbx", "ne"); break;
                case ir::operation::less: m_output.compare_and_set("rax", "rbx", "l"); break;
                case ir::operation::less_equal: m_output.compare_and_set("rax", "rbx", "le"); break;
                case ir::operation::greater: m_output.compare_and_set("rax", "rbx", "g"); break;
                case ir::operation::greater_equal: m_output.compare_and_set("rax", "rbx", "ge"); break;
            }
        }
        void float_operation(ir::operation op)
        {
            switch (op)
            {
                case ir::operation::add: m_output.float_arithmetic("add"); break;
                case ir::operation::subtract: m_output.float_arithmetic("sub"); break;
                case ir::operation::multiply: m_output.float_arithmetic("mul"); break;
                case ir::operation::divide: m_output.float_arithmetic("div"); break;
                case ir::operation::equal: m_output.float_equal(); break;
                case ir::operation::not_equal: m_output.float_not_equal(); break;
                // Swapping the sides gives the right answer for "not a number", which is never less or greater
                case ir::operation::less: m_output.float_compare("rbx", "rax", "a"); break;
                case ir::operation::less_equal: m_output.float_compare("rbx", "rax", "ae"); break;
                case ir::operation::greater: m_output.float_compare("rax", "rbx", "a"); break;
                case ir::operation::greater_equal: m_output.float_compare("rax", "rbx", "ae"); break;
            }
        }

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
            if (const auto* number = std::get_if<double>(&operand))
            {
                return std::to_string(std::bit_cast<uint64_t>(*number));
            }
            if (const auto* truth = std::get_if<bool>(&operand))
            {
                return *truth ? "1" : "0";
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

std::string generate_nasm(const ir::program& program, target target, const std::string& source_path)
{
    assembly_builder output(target, source_path);
    output.write_header();
    // Main is the only function until the language has them
    for (const auto& function : program.functions)
    {
        function_generator(function, output).generate();
    }
    return output.str();
}

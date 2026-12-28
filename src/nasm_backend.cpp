#include "nasm_backend.hpp"

#include "assembly_builder.hpp"
#include "overloaded.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace {
    // Decides where each slot and value lives on the stack. The caller leaves the inputs above rbp, and the rest
    // go below it. A value only needs its place until its last use, and then a later value can take it over.
    class stack_layout
    {
    public:
        explicit stack_layout(const ir::function& function)
            : m_value_places(function.values.size(), 0)
            , m_last_uses(function.values.size(), 0)
            , m_slots(function.slots)
            , m_inputs(function.inputs)
        {
            for (size_t i = m_inputs; i < m_slots.size(); ++i)
            {
                m_place_count = std::max(m_place_count, m_slots[i].place + 1);
            }
            const auto first_value_place = m_place_count;
            for (const auto& block : function.blocks)
            {
                place_values(block, first_value_place);
            }
        }

        [[nodiscard]] std::string address(ir::slot_id slot) const
        {
            // The caller's rbp and the address to go back to come between rbp and the first input
            return slot.index < m_inputs ? "qword [rbp + " + std::to_string((slot.index + 2) * 8) + "]"
                                         : place_address(m_slots[slot.index].place);
        }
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
                [](const ir::leave& leave) {
                    return leave.result.has_value() ? value_in(leave.result.value()) : std::nullopt;
                }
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
                },
                [&](const ir::call& call) {
                    std::for_each(call.inputs.begin(), call.inputs.end(), use);
                    values.set = call.result;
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
        std::span<const ir::slot> m_slots;
        size_t m_inputs;
        size_t m_place_count = 0;
    };

    class function_generator
    {
    public:
        function_generator(const ir::program& program, ir::function_id id, assembly_builder& output)
            : m_program(&program)
            , m_function(program.functions[id.index])
            , m_is_main(id.index == 0)
            , m_output(output)
            , m_layout(m_function)
        {
        }

        void generate()
        {
            if (m_is_main)
            {
                // Making room on the stack counts as part of the first statement
                const auto& first = m_function.blocks.front();
                m_output.start_program();
                m_output.set_source_line(first.steps.empty() ? first.end_line : first.steps.front().line);
            }
            else
            {
                // Debuggers skip the line that a function starts with, so it can't be the first statement's
                m_output.set_source_line(m_function.line);
                m_output.start_function(label(m_function));
            }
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
        void operator()(const ir::call& step)
        {
            const auto bytes = std::to_string(step.inputs.size() * 8);
            if (!step.inputs.empty())
            {
                m_output.sub("rsp", bytes);
            }
            // The last input is the furthest from what the stack has reached so far, so starting with the first would
            // skip over memory that Windows hasn't added yet
            for (size_t i = step.inputs.size(); i > 0; --i)
            {
                m_output.move("rax", text(step.inputs[i - 1]));
                m_output.move("qword [rsp + " + std::to_string((i - 1) * 8) + "]", "rax");
            }
            m_output.call(label(m_program->functions[step.to.index]));
            if (!step.inputs.empty())
            {
                m_output.add("rsp", bytes);
            }
            if (step.result.has_value())
            {
                m_output.move(m_layout.address(step.result.value()), "rax");
            }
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
            if (end.result.has_value())
            {
                m_output.move("rax", text(end.result.value()));
            }
            if (m_is_main)
            {
                m_output.exit_program();
            }
            else
            {
                m_output.return_to_caller();
            }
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
            // The dot makes it belong to the function that it's in
            return ".L" + std::to_string(block.index);
        }
        static std::string label(const ir::function& function)
        {
            // Without the start, a function could have the same name as a register or an instruction
            return "fn_" + function.name;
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

        const ir::program* m_program;
        const ir::function& m_function;
        bool m_is_main;
        assembly_builder& m_output;
        stack_layout m_layout;
        size_t m_block = 0;
    };
}

std::string generate_nasm(const ir::program& program, target target, const std::string& source_path)
{
    assembly_builder output(target, source_path);
    output.write_header();
    for (size_t i = 0; i < program.functions.size(); ++i)
    {
        function_generator(program, { i }, output).generate();
    }
    return output.str();
}

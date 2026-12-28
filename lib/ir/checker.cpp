#include "checker.hpp"

#include "printer.hpp"

namespace {
    using namespace ir;

    class function_checker
    {
    public:
        function_checker(const program& program, const function& function, std::vector<std::string>& problems)
            : m_program(&program)
            , m_function(function)
            , m_problems(problems)
            , m_set_in(function.values.size())
        {
        }

        void check()
        {
            if (m_function.blocks.empty())
            {
                report("has no blocks");
            }
            if (m_function.inputs > m_function.slots.size())
            {
                report("has more inputs than slots");
            }
            for (m_block = 0; m_block < m_function.blocks.size(); ++m_block)
            {
                const auto& block = m_function.blocks[m_block];
                for (const auto& step : block.steps)
                {
                    std::visit(*this, step.what);
                }
                if (block.end.has_value())
                {
                    std::visit(*this, block.end.value());
                }
                else
                {
                    report_in_block("there is no end");
                }
            }
        }

        void operator()(const load& step)
        {
            const bool exists = use(step.from);
            set(step.result, exists ? std::optional(m_function.slots[step.from.index].kind) : std::nullopt);
        }
        void operator()(const store& step)
        {
            const auto from = use(step.from);
            if (use(step.to) && from.has_value() && from != m_function.slots[step.to.index].kind)
            {
                report_in_block("stores the wrong type");
            }
        }
        void operator()(const binary& step)
        {
            const auto lhs = use(step.lhs);
            const auto rhs = use(step.rhs);
            if (lhs.has_value() && rhs.has_value())
            {
                const bool only_equality = lhs == type::boolean
                    && step.op != operation::equal && step.op != operation::not_equal;
                if (lhs != rhs || only_equality)
                {
                    report_in_block("uses the wrong types together");
                }
            }
            set(step.result, is_comparison(step.op) ? std::optional(type::boolean) : lhs);
        }
        void operator()(const convert& step)
        {
            const auto from = use(step.from);
            if (from.has_value() && from != type::boolean)
            {
                report_in_block("converts the wrong type");
            }
            set(step.result, type::integer);
        }
        void operator()(const call& step)
        {
            const bool exists = step.to.index < m_program->functions.size();
            if (!exists)
            {
                report_in_block("calls a function that doesn't exist");
            }
            const auto* callee = exists ? &m_program->functions[step.to.index] : nullptr;
            if (exists && step.inputs.size() != callee->inputs)
            {
                report_in_block("calls " + callee->name + " with the wrong number of inputs");
            }
            for (size_t i = 0; i < step.inputs.size(); ++i)
            {
                const auto input = use(step.inputs[i]);
                if (exists && i < callee->inputs && i < callee->slots.size() && input.has_value()
                    && input != callee->slots[i].kind)
                {
                    report_in_block("calls " + callee->name + " with the wrong type of input");
                }
            }
            if (step.result.has_value())
            {
                if (exists && !callee->result.has_value())
                {
                    report_in_block("uses the result of " + callee->name + ", which doesn't give one");
                }
                set(step.result.value(), exists ? callee->result : std::nullopt);
            }
        }
        void operator()(const jump& end)
        {
            use(end.to);
        }
        void operator()(const branch& end)
        {
            if (use(end.condition) == type::floating)
            {
                report_in_block("branches on the wrong type");
            }
            use(end.if_true);
            use(end.if_false);
        }
        void operator()(const leave& end)
        {
            if (end.result.has_value() != m_function.result.has_value())
            {
                report_in_block(end.result.has_value() ? "returns a result, but shouldn't" : "doesn't return a result");
                return;
            }
            const auto result = end.result.has_value() ? use(end.result.value()) : std::nullopt;
            if (result.has_value() && result != m_function.result)
            {
                report_in_block("returns the wrong type");
            }
        }

    private:
        // Returns false if there is no such slot
        bool use(slot_id slot)
        {
            const bool exists = slot.index < m_function.slots.size();
            if (!exists)
            {
                report_in_block("uses a slot that doesn't exist");
            }
            return exists;
        }
        void use(block_id block)
        {
            if (block.index >= m_function.blocks.size())
            {
                report_in_block("goes to a block that doesn't exist");
            }
        }
        // Returns the type, or nothing if there is no such value
        std::optional<type> use(const operand& operand)
        {
            if (const auto* value = std::get_if<value_id>(&operand))
            {
                if (value->index >= m_set_in.size())
                {
                    report_in_block("uses a value that doesn't exist");
                    return {};
                }
                if (!m_set_in[value->index].has_value())
                {
                    report_in_block("uses " + value_name(*value) + " before it is set");
                }
                else if (m_set_in[value->index] != m_block)
                {
                    report_in_block("uses " + value_name(*value) + ", which was set in another block");
                }
            }
            return type_of(m_function, operand);
        }
        // The type is nothing if a mistake that has been reported means that we can't tell
        void set(value_id value, std::optional<type> kind)
        {
            if (value.index >= m_set_in.size())
            {
                report_in_block("sets a value that doesn't exist");
                return;
            }
            if (m_set_in[value.index].has_value())
            {
                report_in_block("sets " + value_name(value) + " twice");
            }
            if (kind.has_value() && m_function.values[value.index] != kind)
            {
                report_in_block("sets " + value_name(value) + " to the wrong type");
            }
            m_set_in[value.index] = m_block;
        }

        void report(const std::string& problem)
        {
            m_problems.push_back("function " + m_function.name + " " + problem);
        }
        void report_in_block(const std::string& problem)
        {
            report("in block " + block_names(m_function)[m_block] + " " + problem);
        }

        const program* m_program;
        const function& m_function;
        std::vector<std::string>& m_problems;
        std::vector<std::optional<size_t>> m_set_in; // the block that sets each value
        size_t m_block = 0;
    };
}

std::vector<std::string> ir::check(const program& program)
{
    std::vector<std::string> problems;
    for (const auto& function : program.functions)
    {
        function_checker(program, function, problems).check();
    }
    return problems;
}

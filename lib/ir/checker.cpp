#include "checker.hpp"

namespace {
    using namespace ir;

    class function_checker
    {
    public:
        function_checker(const function& function, std::vector<std::string>& problems)
            : m_function(function)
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
            for (m_block = 0; m_block < m_function.blocks.size(); ++m_block)
            {
                const auto& block = m_function.blocks[m_block];
                for (const auto& step : block.instructions)
                {
                    std::visit(*this, step);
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
            use(step.from);
            set(step.result);
        }
        void operator()(const store& step)
        {
            use(step.from);
            use(step.to);
        }
        void operator()(const binary& step)
        {
            use(step.lhs);
            use(step.rhs);
            set(step.result);
        }
        void operator()(const jump& end)
        {
            use(end.to);
        }
        void operator()(const branch& end)
        {
            use(end.condition);
            use(end.if_true);
            use(end.if_false);
        }
        void operator()(const leave& end)
        {
            use(end.result);
        }

    private:
        void use(slot_id slot)
        {
            if (slot.index >= m_function.slots.size())
            {
                report_in_block("uses a slot that doesn't exist");
            }
        }
        void use(block_id block)
        {
            if (block.index >= m_function.blocks.size())
            {
                report_in_block("goes to a block that doesn't exist");
            }
        }
        void use(const operand& operand)
        {
            const auto* value = std::get_if<value_id>(&operand);
            if (value == nullptr)
            {
                return;
            }
            if (value->index >= m_set_in.size())
            {
                report_in_block("uses a value that doesn't exist");
            }
            else if (!m_set_in[value->index].has_value())
            {
                report_in_block("uses " + name(*value) + " before it is set");
            }
            else if (m_set_in[value->index] != m_block)
            {
                report_in_block("uses " + name(*value) + ", which was set in another block");
            }
        }
        void set(value_id value)
        {
            if (value.index >= m_set_in.size())
            {
                report_in_block("sets a value that doesn't exist");
            }
            else if (m_set_in[value.index].has_value())
            {
                report_in_block("sets " + name(value) + " twice");
            }
            else
            {
                m_set_in[value.index] = m_block;
            }
        }

        static std::string name(value_id value)
        {
            return "v" + std::to_string(value.index + 1);
        }
        void report(const std::string& problem)
        {
            m_problems.push_back("function " + m_function.name + " " + problem);
        }
        void report_in_block(const std::string& problem)
        {
            report("in block " + m_function.blocks[m_block].label + " " + problem);
        }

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
        function_checker(function, problems).check();
    }
    return problems;
}

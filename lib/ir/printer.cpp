#include "printer.hpp"

#include <array>
#include <charconv>
#include <map>
#include <sstream>

namespace {
    using namespace ir;

    std::string operation_name(operation op)
    {
        switch (op)
        {
            case operation::add: return "add";
            case operation::subtract: return "subtract";
            case operation::multiply: return "multiply";
            case operation::divide: return "divide";
            case operation::equal: return "equal";
            case operation::not_equal: return "not_equal";
            case operation::less: return "less";
            case operation::less_equal: return "less_equal";
            case operation::greater: return "greater";
            case operation::greater_equal: return "greater_equal";
        }
        return "unknown";
    }

    // Two variables can share a name, so the second x is printed as x.2 and so on.
    // Names in Emerald can't contain a dot, so these never clash with a real one.
    template<typename T>
    std::vector<std::string> unique_names(const std::vector<T>& items, std::string T::*name)
    {
        std::map<std::string, size_t> seen;
        std::vector<std::string> names;
        for (const auto& item : items)
        {
            const auto count = ++seen[item.*name];
            names.push_back(count == 1 ? item.*name : item.*name + "." + std::to_string(count));
        }
        return names;
    }

    // The shortest text that reads back as the same number, with a dot or an exponent in it to tell it from an integer
    std::string float_text(double number)
    {
        std::array<char, 32> buffer{};
        const auto end = std::to_chars(buffer.data(), buffer.data() + buffer.size(), number).ptr;
        const std::string text(buffer.data(), end);
        return text.find_first_of(".e") == std::string::npos ? text + ".0" : text;
    }

    class function_printer
    {
    public:
        function_printer(const program& program, const function& function, std::ostream& os)
            : m_program(&program)
            , m_function(function)
            , m_os(os)
            , m_slots(unique_names(function.slots, &slot::name))
            , m_labels(block_names(function))
        {
        }

        void print()
        {
            m_os << "fn " << m_function.name << "(";
            for (size_t i = 0; i < m_function.inputs; ++i)
            {
                m_os << (i > 0 ? ", " : "") << m_slots[i] << ": " << type_name(m_function.slots[i].kind);
            }
            m_os << ")";
            if (m_function.result.has_value())
            {
                m_os << " -> " << type_name(m_function.result.value());
            }
            m_os << " {\n";
            for (size_t i = m_function.inputs; i < m_function.slots.size(); ++i)
            {
                m_os << "    slot " << m_slots[i] << ": " << type_name(m_function.slots[i].kind) << "\n";
            }
            for (size_t i = 0; i < m_function.blocks.size(); ++i)
            {
                if (i > 0 || m_function.slots.size() > m_function.inputs)
                {
                    m_os << "\n";
                }
                m_os << m_labels[i] << ":\n";
                for (const auto& step : m_function.blocks[i].steps)
                {
                    m_os << "    ";
                    std::visit(*this, step.what);
                    m_os << "\n";
                }
                if (m_function.blocks[i].end.has_value())
                {
                    m_os << "    ";
                    std::visit(*this, m_function.blocks[i].end.value());
                    m_os << "\n";
                }
            }
            m_os << "}\n";
        }

        void operator()(const load& step)
        {
            write_result(step.result);
            m_os << "load " << m_slots.at(step.from.index);
        }
        void operator()(const store& step)
        {
            m_os << "store " << m_slots.at(step.to.index) << ", " << text(step.from);
        }
        void operator()(const binary& step)
        {
            write_result(step.result);
            m_os << operation_name(step.op) << " " << text(step.lhs) << ", " << text(step.rhs);
        }
        void operator()(const convert& step)
        {
            write_result(step.result);
            m_os << "convert " << text(step.from);
        }
        void operator()(const call& step)
        {
            if (step.result.has_value())
            {
                write_result(step.result.value());
            }
            m_os << "call " << m_program->functions.at(step.to.index).name << "(";
            for (size_t i = 0; i < step.inputs.size(); ++i)
            {
                m_os << (i > 0 ? ", " : "") << text(step.inputs[i]);
            }
            m_os << ")";
        }
        void operator()(const jump& end)
        {
            m_os << "jump " << m_labels.at(end.to.index);
        }
        void operator()(const branch& end)
        {
            m_os << "branch " << text(end.condition) << ", " << m_labels.at(end.if_true.index) << ", " << m_labels.at(end.if_false.index);
        }
        void operator()(const leave& end)
        {
            m_os << "return";
            if (end.result.has_value())
            {
                m_os << " " << text(end.result.value());
            }
        }

    private:
        static std::string text(const operand& operand)
        {
            if (const auto* number = std::get_if<int64_t>(&operand))
            {
                return std::to_string(*number);
            }
            if (const auto* number = std::get_if<double>(&operand))
            {
                return float_text(*number);
            }
            if (const auto* truth = std::get_if<bool>(&operand))
            {
                return *truth ? "true" : "false";
            }
            return value_name(std::get<value_id>(operand));
        }
        void write_result(value_id result)
        {
            m_os << value_name(result) << ": " << type_name(m_function.values.at(result.index)) << " = ";
        }

        const program* m_program;
        const function& m_function;
        std::ostream& m_os;
        std::vector<std::string> m_slots;
        std::vector<std::string> m_labels;
    };
}

std::string ir::print(const program& program)
{
    std::ostringstream os;
    for (size_t i = 0; i < program.functions.size(); ++i)
    {
        if (i > 0)
        {
            os << "\n";
        }
        function_printer(program, program.functions[i], os).print();
    }
    return os.str();
}

std::string ir::value_name(value_id value)
{
    return "%" + std::to_string(value.index + 1);
}

std::vector<std::string> ir::block_names(const function& function)
{
    return unique_names(function.blocks, &block::label);
}

std::string ir::type_name(type kind)
{
    switch (kind)
    {
        case type::integer: return "int";
        case type::floating: return "float";
        case type::boolean: return "bool";
    }
    return "unknown";
}

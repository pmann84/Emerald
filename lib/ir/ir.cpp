#include "ir.hpp"

bool ir::is_comparison(operation op)
{
    switch (op)
    {
        case operation::add:
        case operation::subtract:
        case operation::multiply:
        case operation::divide:
            return false;
        case operation::equal:
        case operation::not_equal:
        case operation::less:
        case operation::less_equal:
        case operation::greater:
        case operation::greater_equal:
            return true;
    }
    return false;
}

ir::type ir::type_of(const function& function, const operand& operand)
{
    if (const auto* value = std::get_if<value_id>(&operand))
    {
        return function.values.at(value->index);
    }
    if (std::holds_alternative<double>(operand))
    {
        return type::floating;
    }
    return std::holds_alternative<bool>(operand) ? type::boolean : type::integer;
}

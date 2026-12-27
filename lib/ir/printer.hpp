#pragma once

#include "ir.hpp"

#include <string>
#include <vector>

namespace ir
{
    // Writes a program as text for people to read
    std::string print(const program& program);

    // What a type is called in Emerald
    std::string type_name(type kind);

    // How a value is printed, such as %1. Names in Emerald can't start with %, so it never looks like a variable
    std::string value_name(value_id value);

    // How each block of a function is printed. Labels can repeat, so the second "then" is then.2 and so on
    std::vector<std::string> block_names(const function& function);
}

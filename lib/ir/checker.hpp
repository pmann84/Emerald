#pragma once

#include "ir.hpp"

#include <string>
#include <vector>

namespace ir
{
    // Looks for mistakes that the compiler made while building the program, and describes each one.
    // An empty list means that the program is safe to turn into assembly. The rules are:
    // - every function has a block to start at, and every block has an end
    // - slots, values and blocks that are mentioned exist
    // - every value is set exactly once, and only used after that in the same block
    std::vector<std::string> check(const program& program);
}

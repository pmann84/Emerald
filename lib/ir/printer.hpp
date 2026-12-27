#pragma once

#include "ir.hpp"

#include <string>

namespace ir
{
    // Writes a program as text for people to read
    std::string print(const program& program);
}

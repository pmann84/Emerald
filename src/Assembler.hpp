#pragma once

#include "target.hpp"

#include <string>

class Assembler
{
public:
    explicit Assembler(const std::string& outName, target target);

    // Returns false if the assembly could not be written or assembled
    [[nodiscard]] bool generate(const std::string& asmStr);

private:
    std::string m_outName;
    target m_target;
};

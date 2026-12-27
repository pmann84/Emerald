#pragma once

#include <string>

class Assembler
{
public:
    explicit Assembler(const std::string& outName);

    // Returns false if the assembly could not be written or assembled
    [[nodiscard]] bool generate(const std::string& asmStr);

private:
    std::string m_outName;
};

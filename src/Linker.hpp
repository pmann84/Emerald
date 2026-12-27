#pragma once


#include <string>

class Linker
{
public:
    explicit Linker(const std::string& outName);

    // Returns false if linking failed
    [[nodiscard]] bool link();

private:
    std::string m_outName;
};

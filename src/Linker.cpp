#include "Linker.hpp"
#include "Process.hpp"

Linker::Linker(const std::string& outName) : m_outName(outName)
{
}

bool Linker::link()
{
    return runProcess({ "ld", m_outName + ".o", "-o", m_outName });
}

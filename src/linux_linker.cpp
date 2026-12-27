#include "linux_linker.hpp"
#include "Process.hpp"

linux_linker::linux_linker(const std::string& out_name) : m_out_name(out_name)
{
}

bool linux_linker::link()
{
    return runProcess({ "ld", m_out_name + ".o", "-o", m_out_name });
}

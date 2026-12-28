#include "linux_linker.hpp"
#include "Process.hpp"

linux_linker::linux_linker(const std::string& out_name) : m_out_name(out_name)
{
}

bool linux_linker::link()
{
    // -x leaves out the labels inside functions, so that debuggers show the function's name instead
    return runProcess({ "ld", "-x", m_out_name + ".o", "-o", m_out_name });
}

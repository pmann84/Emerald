#include "linker.hpp"

#include "linux_linker.hpp"
#include "windows_linker.hpp"

std::unique_ptr<linker> make_linker(target target, const std::string& out_name)
{
    if (target == target::windows_x64)
    {
        return std::make_unique<windows_linker>(out_name);
    }
    return std::make_unique<linux_linker>(out_name);
}

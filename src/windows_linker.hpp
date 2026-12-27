#pragma once

#include "linker.hpp"

// Links with link.exe from Visual Studio and kernel32.lib from the Windows SDK
class windows_linker : public linker
{
public:
    explicit windows_linker(const std::string& out_name);

    [[nodiscard]] bool link() override;

private:
    std::string m_out_name;
};

#pragma once

#include "linker.hpp"

class linux_linker : public linker
{
public:
    explicit linux_linker(const std::string& out_name);

    [[nodiscard]] bool link() override;

private:
    std::string m_out_name;
};

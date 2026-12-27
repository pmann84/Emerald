#pragma once

#include "target.hpp"

#include <memory>
#include <string>

class linker
{
public:
    virtual ~linker() = default;

    // Returns false if linking failed
    [[nodiscard]] virtual bool link() = 0;
};

// Creates the linker for the target. The name is the output file without an extension
std::unique_ptr<linker> make_linker(target target, const std::string& out_name);

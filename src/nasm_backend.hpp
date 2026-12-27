#pragma once

#include "target.hpp"

#include <ir/ir.hpp>

#include <string>

// Turns the middle layer into NASM assembly. The program must have passed ir::check.
//
// This is the simplest backend that works: every slot and value lives on the stack, and each step
// brings what it needs into registers and puts its result back.
//
// Debuggers look for the source at the path given, so it should be a full one.
std::string generate_nasm(const ir::program& program, target target, const std::string& source_path);

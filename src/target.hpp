#pragma once

// The operating system that the compiled program will run on
enum class target
{
    linux_x64,
    windows_x64
};

// Programs are always built for the system that the compiler is running on
#ifdef _WIN32
constexpr target host_target = target::windows_x64;
#else
constexpr target host_target = target::linux_x64;
#endif

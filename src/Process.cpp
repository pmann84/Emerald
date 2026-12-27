#include "Process.hpp"

#include <iostream>

#ifdef _WIN32
#include <process.h>
#else
#include <spawn.h>
#include <sys/wait.h>

#include <cerrno>
#include <cstring>

extern char** environ;
#endif

bool runProcess(const std::vector<std::string>& command)
{
    for (const auto& part : command)
    {
        std::cout << part << (&part == &command.back() ? "" : " ");
    }
    std::cout << std::endl;

#ifdef _WIN32
    // Windows joins the arguments back into one string, so any with spaces need quotes
    std::vector<std::string> arguments;
    for (const auto& part : command)
    {
        arguments.push_back(part.find(' ') == std::string::npos ? part : "\"" + part + "\"");
    }
    std::vector<const char*> argv;
    for (const auto& argument : arguments)
    {
        argv.push_back(argument.c_str());
    }
    argv.push_back(nullptr);
    const auto status = _spawnvp(_P_WAIT, command.front().c_str(), argv.data());
    if (status == -1)
    {
        std::cerr << "Error: Could not run " << command.front() << ". Is it installed?" << std::endl;
    }
    return status == 0;
#else
    std::vector<char*> argv;
    for (const auto& argument : command)
    {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);

    pid_t pid = 0;
    if (const int error = posix_spawnp(&pid, argv.front(), nullptr, nullptr, argv.data(), environ); error != 0)
    {
        std::cerr << "Error: Could not run " << command.front() << ": " << std::strerror(error) << std::endl;
        return false;
    }
    int status = 0;
    while (waitpid(pid, &status, 0) == -1)
    {
        if (errno != EINTR)
        {
            return false;
        }
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

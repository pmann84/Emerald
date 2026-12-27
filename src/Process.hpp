#pragma once

#include <string>
#include <vector>

// Runs a program found on the PATH and waits for it. Arguments are passed as they are, without a shell.
// Returns true if the program started and reported success.
bool runProcess(const std::vector<std::string>& command);

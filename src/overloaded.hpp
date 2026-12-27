#pragma once

// Lets std::visit pick from a list of lambdas by type. It doesn't compile if a type is missing
template<typename... Ts>
struct overloaded : Ts... { using Ts::operator()...; };

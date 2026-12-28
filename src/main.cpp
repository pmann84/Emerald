#include "../lib/Tokeniser.hpp"
#include "Parser.hpp"
#include "ir_generator.hpp"
#include "nasm_backend.hpp"
#include "Assembler.hpp"
#include "linker.hpp"
#include "target.hpp"
#include "../lib/CompilerError.hpp"

#include <ir/checker.hpp>
#include <ir/printer.hpp>

#include <sage/argparse/argparse.hpp>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

// Prints everything the error handler has collected, and returns true if any of it was an error
static bool reportErrors(const ErrorHandler& errorHandler)
{
    // The statements outside functions are checked before the ones inside, so put the errors in the order of the source
    std::vector<Message> errors(errorHandler.begin(), errorHandler.end());
    std::stable_sort(errors.begin(), errors.end(), [](const Message& a, const Message& b) {
        return std::pair(a.Info.Line, a.Info.Pos) < std::pair(b.Info.Line, b.Info.Pos);
    });
    for (const auto& error : errors)
    {
        std::cerr << error << '\n';
    }
    return errorHandler.hasErrored();
}

// The full path of the source, for debuggers to find it by
static std::string full_path(const std::string& path)
{
    try
    {
        return std::filesystem::absolute(path).string();
    }
    catch (const std::exception&)
    {
        // Windows can't write some folder names as ordinary text. Debuggers may not find the source then
        return path;
    }
}

int main(int argc, char** argv)
{
    // Parse the arguments
    auto argParser = sage::argparse::argument_parser("Emerald", "");
    argParser.add_argument("src").help("Source file to compile.");
    argParser.add_argument({"-o", "-out"}).help("Optional output name.");
    argParser.add_argument("--emit").help("Set to ir to print the middle layer instead of making a program.");
    try
    {
        argParser.parse_args(argc, argv);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }

    std::string emit;
    const bool print_ir = argParser.try_get<std::string>("emit", emit);
    if (print_ir && emit != "ir")
    {
        std::cerr << "Error: Can't emit \"" << emit << "\". The only choice is ir." << std::endl;
        return 1;
    }

    // Get the source file path
    auto srcFilePath = argParser.get<std::string>("src");

    // Open the file for reading
    std::fstream srcFile(srcFilePath, std::ios::in | std::ios::binary);
    if (!srcFile) {
        std::cerr << "Emerald source file " << srcFilePath << " not found." << std::endl;
        return 1;
    }

    // Read the file into a stream
    std::string srcStr;
    {
        std::stringstream srcStream;
        if (srcFile.is_open()) {
            srcStream << srcFile.rdbuf();
            srcStr = srcStream.str();
        } else {
            std::cerr << "Failed to open Emerald source file " << srcFilePath << std::endl;
            return 1;
        }
    }

    // Initialise an error handler to accumulate
    // and errors
    ErrorHandler errorHandler;

    // Lexing
    Tokeniser tokeniser(std::move(srcStr), srcFilePath, errorHandler);
    auto tokens = tokeniser.tokenise();
    if (reportErrors(errorHandler))
    {
        return 1;
    }

    // Parsing
    Parser parser(std::move(tokens), errorHandler);
    const auto ast = parser.parse();
    if (reportErrors(errorHandler))
    {
        return 1;
    }

    // Middle layer
    const auto program = ir_generator(errorHandler).generate(ast);
    if (reportErrors(errorHandler))
    {
        return 1;
    }
    if (const auto problems = ir::check(program); !problems.empty())
    {
        for (const auto& problem : problems)
        {
            std::cerr << "Error: Mistake inside the compiler: " << problem << std::endl;
        }
        return 1;
    }
    if (print_ir)
    {
        std::cout << ir::print(program) << std::flush;
        if (!std::cout)
        {
            std::cerr << "Error: Could not write the middle layer." << std::endl;
            return 1;
        }
        return 0;
    }

    // Construct output name
    std::string outName = "out";
    argParser.try_get<std::string>("out", outName);

    // Generate assembly
    const auto generatedAsm = generate_nasm(program, host_target, full_path(srcFilePath));
    Assembler assembler(outName, host_target);
    if (!assembler.generate(generatedAsm))
    {
        return 1;
    }

    // Link
    return make_linker(host_target, outName)->link() ? 0 : 1;
}

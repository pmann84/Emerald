#include "../lib/Tokeniser.hpp"
#include "Parser.hpp"
#include "Generator.hpp"
#include "Assembler.hpp"
#include "linker.hpp"
#include "target.hpp"
#include "../lib/CompilerError.hpp"

#include <sage/argparse/argparse.hpp>

#include <iostream>
#include <fstream>
#include <sstream>

// Prints everything the error handler has collected, and returns true if any of it was an error
static bool reportErrors(const ErrorHandler& errorHandler)
{
    for (const auto& error : errorHandler)
    {
        std::cerr << error << std::endl;
    }
    return errorHandler.hasErrored();
}

int main(int argc, char** argv)
{
    // Parse the arguments
    auto argParser = sage::argparse::argument_parser("Emerald", "");
    argParser.add_argument("src").help("Source file to compile.");
    argParser.add_argument({"-o", "-out"}).help("Optional output name.");
    argParser.parse_args(argc, argv);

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

    // Generation
    Generator generator(ast, host_target, errorHandler);
    const auto generatedAsm = generator.generateProgram();
    if (reportErrors(errorHandler))
    {
        return 1;
    }

    // Construct output name
    std::string outName = "out";
    argParser.try_get<std::string>("out", outName);

    // Generate assembly
    Assembler assembler(outName, host_target);
    if (!assembler.generate(generatedAsm))
    {
        return 1;
    }

    // Link
    return make_linker(host_target, outName)->link() ? 0 : 1;
}

#include "Assembler.hpp"
#include "Process.hpp"

#include <fstream>
#include <iostream>

Assembler::Assembler(const std::string& outName) : m_outName(outName)
{
}

bool Assembler::generate(const std::string& asmStr)
{
    const auto asmFilename = m_outName + ".asm";

    // Output to a file for assemblage and linking
    {
        std::ofstream outputFile(asmFilename);
        outputFile << asmStr;
        outputFile.close();
        if (!outputFile)
        {
            std::cerr << "Error: Could not write " << asmFilename << std::endl;
            return false;
        }
    }

    return runProcess({ "nasm", "-felf64", asmFilename, "-o", m_outName + ".o" });
}

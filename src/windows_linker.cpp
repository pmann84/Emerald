#include "windows_linker.hpp"
#include "Process.hpp"

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <vector>

namespace fs = std::filesystem;

namespace {
    std::string environment_variable(const char* name)
    {
        const char* value = std::getenv(name);
        return value == nullptr ? "" : value;
    }

    // Splits a version such as 14.29.30133 into numbers, so that 14.9 sorts before 14.29
    std::vector<int> version_numbers(const std::string& version)
    {
        std::vector<int> numbers;
        const char* position = version.data();
        const char* end = position + version.size();
        while (position < end)
        {
            int number = 0;
            const auto result = std::from_chars(position, end, number);
            if (result.ec != std::errc{})
            {
                break;
            }
            numbers.push_back(number);
            position = result.ptr == end ? end : result.ptr + 1;
        }
        return numbers;
    }

    std::vector<fs::path> subfolders(const fs::path& folder)
    {
        std::vector<fs::path> found;
        std::error_code error;
        for (const auto& entry : fs::directory_iterator(folder, error))
        {
            if (entry.is_directory(error))
            {
                found.push_back(entry.path());
            }
        }
        return found;
    }

    // Looks for the file inside each version folder, and picks the newest version that has it
    std::optional<fs::path> find_newest(const std::vector<fs::path>& version_folders, const fs::path& file)
    {
        std::optional<fs::path> newest;
        std::vector<int> newest_version;
        for (const auto& folder : version_folders)
        {
            std::error_code error;
            const auto version = version_numbers(folder.filename().string());
            if (fs::exists(folder / file, error) && (!newest.has_value() || version > newest_version))
            {
                newest = folder / file;
                newest_version = version;
            }
        }
        return newest;
    }

    std::vector<fs::path> program_files_folders()
    {
        std::vector<fs::path> folders;
        for (const char* name : { "ProgramFiles", "ProgramFiles(x86)" })
        {
            if (const auto folder = environment_variable(name); !folder.empty())
            {
                folders.emplace_back(folder);
            }
        }
        return folders;
    }

    std::optional<fs::path> find_link_exe()
    {
        const fs::path file = fs::path("bin") / "Hostx64" / "x64" / "link.exe";

        // A Visual Studio command prompt says which tools to use
        if (const auto tools = environment_variable("VCToolsInstallDir"); !tools.empty())
        {
            std::error_code error;
            if (fs::exists(fs::path(tools) / file, error))
            {
                return fs::path(tools) / file;
            }
        }

        // Otherwise look in <Program Files>/Microsoft Visual Studio/<year>/<edition>
        std::vector<fs::path> toolsets;
        for (const auto& program_files : program_files_folders())
        {
            for (const auto& year : subfolders(program_files / "Microsoft Visual Studio"))
            {
                for (const auto& edition : subfolders(year))
                {
                    const auto found = subfolders(edition / "VC" / "Tools" / "MSVC");
                    toolsets.insert(toolsets.end(), found.begin(), found.end());
                }
            }
        }
        return find_newest(toolsets, file);
    }

    std::optional<fs::path> find_kernel32_lib()
    {
        std::vector<fs::path> sdks;
        for (const auto& program_files : program_files_folders())
        {
            const auto found = subfolders(program_files / "Windows Kits" / "10" / "Lib");
            sdks.insert(sdks.end(), found.begin(), found.end());
        }
        return find_newest(sdks, fs::path("um") / "x64" / "kernel32.lib");
    }
}

windows_linker::windows_linker(const std::string& out_name) : m_out_name(out_name)
{
}

bool windows_linker::link()
{
    const auto link_exe = find_link_exe();
    if (!link_exe.has_value())
    {
        std::cerr << "Error: Could not find link.exe. Install Visual Studio or its Build Tools, with the C++ tools." << std::endl;
        return false;
    }
    const auto kernel32 = find_kernel32_lib();
    if (!kernel32.has_value())
    {
        std::cerr << "Error: Could not find kernel32.lib. Install the Windows SDK from the Visual Studio Installer." << std::endl;
        return false;
    }
    return runProcess({
        link_exe->string(),
        "/NOLOGO",
        "/DEBUG", // writes a .pdb file, which is where debuggers look
        "/INCREMENTAL:NO", // or /DEBUG also writes a file for faster linking next time
        m_out_name + ".obj",
        kernel32->string(),
        "/OUT:" + m_out_name + ".exe",
        "/SUBSYSTEM:CONSOLE",
        "/ENTRY:start",
        "/STACK:8388608", // the 8 MB that programs get on Linux, because the usual 1 MB doesn't allow for much recursion
        "/NODEFAULTLIB"
    });
}

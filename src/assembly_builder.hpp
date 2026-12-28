#pragma once

#include "target.hpp"

#include <cstddef>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

class assembly_builder
{
public:
    assembly_builder(target target, std::string source_path)
        : m_target(target), m_source_path(std::move(source_path)) {}

    // Says which line of the source the assembly after this comes from, for debuggers. Line 0 means
    // that it doesn't come from one, so that debuggers don't stop there
    void set_source_line(size_t line) {
        if (line != m_source_line) {
            write_source_line(line);
        }
    }

    void move(const std::string& dest, const std::string& src, const std::string& comment = "") {
        m_os << "\tmov " << dest << ", " << src;
        write_comment_and_end_line(comment);
    }
    void write_label(const std::string& label, const std::string& comment = "") {
        m_os << label << ":";
        write_comment_and_end_line(comment);
    }
    void jump_to_label(const std::string& label, const std::string& comment = "") {
        m_os << "\tjmp " << label;
        write_comment_and_end_line(comment);
    }
    // Jumps to the label if the two are equal
    void compare_and_jump(const std::string& cmp1, const std::string& cmp2, const std::string& label, const std::string& cmpComment = "") {
        m_os << "\tcmp " << cmp1 << ", " << cmp2;
        write_comment_and_end_line(cmpComment);
        m_os << "\tje " << label;
        end_line();
    }
    // Sets rax to 1 if the comparison is true, or 0 if not. The condition is the ending of a
    // set instruction for signed numbers, such as "l" for less than or "e" for equal
    void compare_and_set(const std::string& lhs, const std::string& rhs, const std::string& condition) {
        m_os << "\tcmp " << lhs << ", " << rhs << "\n";
        m_os << "\tset" << condition << " al\n";
        m_os << "\tmovzx rax, al\n";
    }
    void add(const std::string& lhs, const std::string& rhs, const std::string& comment = "") {
        m_os << "\tadd " << lhs << ", " << rhs;
        write_comment_and_end_line(comment);
    }
    void sub(const std::string& lhs, const std::string& rhs, const std::string& comment = "") {
        m_os << "\tsub " << lhs << ", " << rhs;
        write_comment_and_end_line(comment);
    }
    void mul(const std::string& lhs, const std::string& rhs, const std::string& comment = "") {
        m_os << "\timul " << lhs << ", " << rhs;
        write_comment_and_end_line(comment);
    }
    // Divides rax by the register and leaves the result in rax
    void div(const std::string& reg, const std::string& comment = "") {
        // cqo extends the sign of rax into rdx, which idiv reads as the top half of the number
        m_os << "\tcqo\n";
        m_os << "\tidiv " << reg;
        write_comment_and_end_line(comment);
    }
    // Floats are kept in ordinary registers between steps. These work on the floats in rax and rbx, and leave
    // the result in rax. The operation is the start of its instruction, such as "add"
    void float_arithmetic(const std::string& operation) {
        move_to_float_registers("rax", "rbx");
        m_os << "\t" << operation << "sd xmm0, xmm1\n";
        m_os << "\tmovq rax, xmm0\n";
    }
    // Sets rax to 1 if the comparison is true, or 0 if not. The condition is "a" for greater than, or "ae" for
    // greater than or equal
    void float_compare(const std::string& lhs, const std::string& rhs, const std::string& condition) {
        move_to_float_registers(lhs, rhs);
        m_os << "\tucomisd xmm0, xmm1\n";
        m_os << "\tset" << condition << " al\n";
        m_os << "\tmovzx rax, al\n";
    }
    // The parity flag is set if either side is "not a number", which isn't equal to anything
    void float_equal() {
        move_to_float_registers("rax", "rbx");
        m_os << "\tucomisd xmm0, xmm1\n\tsete al\n\tsetnp bl\n\tand al, bl\n\tmovzx rax, al\n";
    }
    void float_not_equal() {
        move_to_float_registers("rax", "rbx");
        m_os << "\tucomisd xmm0, xmm1\n\tsetne al\n\tsetp bl\n\tor al, bl\n\tmovzx rax, al\n";
    }
    void write_comment_and_end_line(const std::string& comment = "") {
        if (!comment.empty()) {
            m_os << " ; " << comment;
        }
        end_line();
    }
    void write_header() {
        switch (m_target) {
            case target::linux_x64:
                m_os << "global _start\n\n";
                // NASM leaves line 1 out of the debug information if it comes first, so something
                // else has to. This is never run, and line 0 means that it isn't from the source
                write_source_line(0);
                m_os << "\tint3\n";
                break;
            case target::windows_x64:
                m_os << "global start\n";
                m_os << "extern ExitProcess\n\n";
                m_os << "section .text\n\n";
                break;
        }
    }
    // The system starts the program here
    void start_program() {
        m_os << (m_target == target::linux_x64 ? "_start:\n" : "start:\n");
    }
    // Called functions have to keep rbp for their caller, and nothing else
    void start_function(const std::string& label) {
        // Debuggers show the names of global labels
        m_os << "global " << label << (m_target == target::linux_x64 ? ":function" : "") << "\n";
        write_label(label);
        m_os << "\tpush rbp\n";
    }
    void call(const std::string& label) {
        m_os << "\tcall " << label << "\n";
    }
    void return_to_caller() {
        move("rsp", "rbp");
        m_os << "\tpop rbp\n";
        m_os << "\tret\n";
    }
    // Makes room on the stack for a function's variables and values. They sit just below rbp
    void reserve_stack(size_t bytes) {
        move("rbp", "rsp");
        // Both systems notice that the stack is full when the program touches memory just past its end. Touching
        // each 4096 byte page means that a function with a lot of variables can't jump over that
        for (size_t touched = 4096; touched < bytes; touched += 4096) {
            move("qword [rbp - " + std::to_string(touched) + "]", "0");
        }
        if (m_target == target::windows_x64 && bytes > 0) {
            // Windows also adds stack memory one page at a time, as each page is touched. The last touch is at
            // the very end, so that whatever is called next starts within reach
            move("qword [rbp - " + std::to_string(bytes) + "]", "0");
        }
        sub("rsp", std::to_string(bytes));
    }
    // Ends the program with the exit code in rax
    void exit_program() {
        switch (m_target) {
            case target::linux_x64:
                move("rdi", "rax");
                move("rax", "60");
                m_os << "\tsyscall\n";
                break;
            case target::windows_x64:
                move("rcx", "rax");
                // Windows functions need the stack on a 16 byte boundary with 32 bytes spare
                m_os << "\tand rsp, -16\n";
                m_os << "\tsub rsp, 32\n";
                m_os << "\tcall ExitProcess\n";
                break;
        }
    }

    [[nodiscard]] std::string str() const {
        return m_os.str();
    }

private:
    void move_to_float_registers(const std::string& lhs, const std::string& rhs) {
        m_os << "\tmovq xmm0, " << lhs << "\n";
        m_os << "\tmovq xmm1, " << rhs << "\n";
    }
    void write_source_line(size_t line) {
        m_source_line = line;
        if (m_source_path.find_first_of("\r\n") != std::string::npos) {
            return; // NASM can't read a path like this, so the program goes without debug information
        }
        // Quotes let a path have an apostrophe in it. NASM can't escape quotes, so a path that has some is
        // written without any around it, which works but makes NASM print warnings
        const std::string quote = m_source_path.find('"') == std::string::npos ? "\"" : "";
        // CodeView, the format on Windows, has a special number for lines that debuggers should skip
        constexpr size_t codeview_hidden_line = 0xfeefee;
        const auto number = line == 0 && m_target == target::windows_x64 ? codeview_hidden_line : line;
        m_os << "%line " << number << "+0 " << quote << m_source_path << quote << "\n";
    }
    void end_line() {
        m_os << "\n";
    }

private:
    target m_target;
    std::string m_source_path;
    std::optional<size_t> m_source_line; // nothing until the first line is written
    std::stringstream m_os;
};

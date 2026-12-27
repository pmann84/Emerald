#pragma once

#include "target.hpp"

#include <sstream>
#include <string>

class assembly_builder
{
public:
    explicit assembly_builder(target target) : m_target(target) {}

    void push(const std::string& reg) {
        m_os << "\tpush " << reg;
        end_line();
    }
    void pop(const std::string& reg) {
        m_os << "\tpop " << reg;
        end_line();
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
    template<typename RhsT>
    void add(const std::string& lhs, RhsT rhs, const std::string& comment = "") {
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
                m_os << "_start:\n";
                break;
            case target::windows_x64:
                m_os << "global start\n";
                m_os << "extern ExitProcess\n\n";
                m_os << "section .text\n\n";
                m_os << "start:\n";
                break;
        }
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
    void end_line() {
        m_os << "\n";
    }

private:
    target m_target;
    std::stringstream m_os;
};

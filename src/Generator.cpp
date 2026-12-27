#include "Generator.hpp"
#include "NodeVisitor.hpp"

#include <algorithm>
#include <sstream>

Generator::Generator(Node::Program root, ErrorHandler& errorHandler) : m_root(std::move(root)), m_errorHandler(errorHandler)
{

}

std::string Generator::generateProgram()
{
    output() <<"global _start\n\n_start:\n";

    for (const auto* statement : m_root.statements) {
        generateStatement(statement);
    }

    // A program that doesn't return still has to exit
    output() << "\tmov rax, 60\n";
    output() << "\tmov rdi, 0\n";
    output() << "\tsyscall\n";
    return output().str();
}

void Generator::generateStatement(const Node::Stmt* statement)
{
    StatementVisitor statementVisitor(*this);
    std::visit(statementVisitor, *statement);
}

void Generator::generateExpr(const Node::Expr* expr)
{
    ExprVisitor exprVisitor(*this);
    std::visit(exprVisitor, expr->expr);
}

void Generator::generateBinExp(const Node::BinExpr *binExpr)
{
    BinExprVisitor binExprVisitor(*this);
    std::visit(binExprVisitor, *binExpr);
}

void Generator::generateRelExp(const Node::RelExpr *relExpr) {
    RelExprVisitor relExprVisitor(*this);
    std::visit(relExprVisitor, *relExpr);
}

void Generator::generateEqlExp(const Node::EqlExpr *eqlExpr) {
    EqlExprVisitor eqlExprVisitor(*this);
    std::visit(eqlExprVisitor, *eqlExpr);
}

void Generator::generateTerm(const Node::Term *term)
{
    TermVisitor termVisitor(*this);
    std::visit(termVisitor, *term);
}

void Generator::generateScope(const Node::Scope *scope)
{
    if (scope) {
        beginScope();
        for (const auto *stmt: scope->statements) {
            generateStatement(stmt);
        }
        endScope();
    }
}

void Generator::generateIfPredicate(const Node::IfPredicate *ifPredicate, const std::string& endLabel) {
    IfPredicateVisitor ifPredicateVisitor(*this, endLabel);
    std::visit(ifPredicateVisitor, *ifPredicate);
}

std::stringstream &Generator::output()
{
    return m_outputStream;
}

void Generator::push(const std::string& reg)
{
    output() << "\tpush " << reg << "\n";
    m_stackLocation++;
}

void Generator::pop(const std::string& reg)
{
    output() << "\tpop " << reg << "\n";
    m_stackLocation--;
}

void Generator::move(const std::string& dest, const std::string& src) {
    output() << "\tmov " << dest << ", " << src << "\n";
}

std::vector<Variable> &Generator::variables()
{
    return m_variables;
}

const Variable* Generator::findVariable(const std::string& name) const
{
    // Search from the newest variable so that inner scopes hide outer ones
    const auto it = std::find_if(
            m_variables.rbegin(),
            m_variables.rend(),
            [&name](const Variable& var) { return var.name == name; });
    return it == m_variables.rend() ? nullptr : &*it;
}

std::vector<size_t> &Generator::scopes()
{
    return m_scopes;
}

size_t Generator::stackLocation() const
{
    return m_stackLocation;
}

ErrorHandler &Generator::errors()
{
    return m_errorHandler;
}

void Generator::beginScope()
{
    m_scopes.push_back(m_variables.size());
}

void Generator::endScope()
{
    size_t popCount = m_variables.size() - m_scopes.back();
    // stack grows from the top to adding is popping off!
    m_outputStream << "\tadd rsp, " << popCount * 8 << "\n";
    m_stackLocation -= popCount;
    for (size_t i = 0; i < popCount; ++i)
    {
        m_variables.pop_back();
    }
    m_scopes.pop_back();
}

std::string Generator::createLabel()
{
    std::stringstream ss;
    ss << "L" << m_labelIndex++;
    return ss.str();
}

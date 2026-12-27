#include "Generator.hpp"
#include "NodeVisitor.hpp"

#include <algorithm>

Generator::Generator(Node::Program root, target target, ErrorHandler& errorHandler)
    : m_root(std::move(root))
    , m_builder(target)
    , m_error_handler(errorHandler)
{

}

std::string Generator::generateProgram()
{
    output().write_header();

    for (const auto* statement : m_root.statements) {
        generate_statement(statement);
    }

    // A program that doesn't return still has to exit
    output().move("rax", "0");
    output().exit_program();
    return output().str();
}

void Generator::generate_statement(const Node::Stmt* statement)
{
    StatementVisitor statementVisitor(*this);
    std::visit(statementVisitor, *statement);
}

void Generator::generate_expr(const Node::Expr* expr)
{
    ExprVisitor exprVisitor(*this);
    std::visit(exprVisitor, expr->expr);
}

void Generator::generate_bin_exp(const Node::BinExpr *binExpr)
{
    BinExprVisitor binExprVisitor(*this);
    std::visit(binExprVisitor, *binExpr);
}

void Generator::generate_rel_exp(const Node::RelExpr *relExpr) {
    RelExprVisitor relExprVisitor(*this);
    std::visit(relExprVisitor, *relExpr);
}

void Generator::generate_eql_exp(const Node::EqlExpr *eqlExpr) {
    EqlExprVisitor eqlExprVisitor(*this);
    std::visit(eqlExprVisitor, *eqlExpr);
}

void Generator::generate_comparison(const Node::Expr* lhs, const Node::Expr* rhs, const std::string& condition)
{
    generate_expr(rhs);
    generate_expr(lhs);
    pop("rax");
    pop("rbx");
    output().compare_and_set("rax", "rbx", condition);
    push("rax");
}

void Generator::generate_term(const Node::Term *term)
{
    TermVisitor termVisitor(*this);
    std::visit(termVisitor, *term);
}

void Generator::generate_scope(const Node::Scope *scope)
{
    if (scope) {
        begin_scope();
        for (const auto *stmt: scope->statements) {
            generate_statement(stmt);
        }
        end_scope();
    }
}

void Generator::generate_if_predicate(const Node::IfPredicate *ifPredicate, const std::string& endLabel) {
    IfPredicateVisitor ifPredicateVisitor(*this, endLabel);
    std::visit(ifPredicateVisitor, *ifPredicate);
}

assembly_builder &Generator::output()
{
    return m_builder;
}

void Generator::push(const std::string& reg)
{
    output().push(reg);
    m_stackLocation++;
}

void Generator::pop(const std::string& reg)
{
    output().pop(reg);
    m_stackLocation--;
}

std::vector<variable> &Generator::variables()
{
    return m_variables;
}

const variable* Generator::find_variable(const std::string& name) const
{
    // Search from the newest variable so that inner scopes hide outer ones
    const auto it = std::find_if(
            m_variables.rbegin(),
            m_variables.rend(),
            [&name](const variable& var) { return var.name == name; });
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
    return m_error_handler;
}

void Generator::begin_scope()
{
    m_scopes.push_back(m_variables.size());
}

void Generator::end_scope()
{
    size_t popCount = m_variables.size() - m_scopes.back();
    // stack grows from the top to adding is popping off!
    output().add("rsp", popCount * 8);
    m_stackLocation -= popCount;
    for (size_t i = 0; i < popCount; ++i)
    {
        m_variables.pop_back();
    }
    m_scopes.pop_back();
}

std::string Generator::next_label()
{
    return m_labels.next();
}

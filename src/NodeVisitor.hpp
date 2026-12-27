#pragma once

#include <string>
#include <algorithm>
#include "Nodes.hpp"

class Generator;

class NodeVisitor
{
public:
    explicit NodeVisitor(Generator& generator) : m_generator(generator) {}

protected:
    Generator& generator() { return m_generator; }
    assembly_builder& output() { return m_generator.output(); }
    std::vector<variable>& variables() { return m_generator.variables(); }
    ErrorHandler& errors() { return m_generator.errors(); }
    std::vector<size_t>& scopes() { return m_generator.scopes(); }
    size_t stackLocation() { return m_generator.stackLocation(); }

private:
    Generator& m_generator;
};

class TermVisitor : public NodeVisitor
{
public:
    explicit TermVisitor(Generator& generator): NodeVisitor((generator)) {}

    void operator()(const Node::Identifier* indentExpr)
    {
        const std::string identifier = indentExpr->identifier.value().value();
        const variable* found = generator().find_variable(identifier);
        if (found == nullptr)
        {
            errors() << make_error(indentExpr->identifier, "Undeclared variable ", identifier, ".");
            return;
        }

        const auto offset = generator().stackLocation() - found->stackPosition - 1;
        // This pushes a copy of the item in rsp + offset to the top of the stack.
        // We * 8 here because it's the size in bytes (64bit -> 8, 32bit -> 4)
        generator().push("QWORD [rsp + " + std::to_string(offset * 8) + "]");
    }
    void operator()(const Node::IntLiteral* intLitExpr)
    {
        output().move("rax", intLitExpr->intLit.value().value());
        generator().push("rax");
    }
    void operator()(const Node::TermParen* parenTerm)
    {
        generator().generate_expr(parenTerm->expr);
    }
};

class ExprVisitor : public NodeVisitor
{
public:
    explicit ExprVisitor(Generator& generator): NodeVisitor(generator) {}
    void operator()(const Node::Term* term)
    {
        generator().generate_term(term);
    }
    void operator()(const Node::BinExpr* binExpr)
    {
        generator().generate_bin_exp(binExpr);
    }
    void operator()(const Node::RelExpr* relExpr) {
        generator().generate_rel_exp(relExpr);
    }
    void operator()(const Node::EqlExpr* eqlExpr) {
        generator().generate_eql_exp(eqlExpr);
    }
};

class BinExprVisitor : public NodeVisitor
{
public:
    explicit BinExprVisitor(Generator& generator): NodeVisitor(generator) {}
    void operator()(const Node::BinaryExpr::Add* add)
    {
        // This pushes both onto the stop of the stack
        generator().generate_expr(add->rhs);
        generator().generate_expr(add->lhs);

        generator().pop("rax");
        generator().pop("rbx");
        output().add("rax", "rbx");
        generator().push("rax");
    }
    void operator()(const Node::BinaryExpr::Multiply* mult)
    {
        // This pushes both onto the stop of the stack
        generator().generate_expr(mult->rhs);
        generator().generate_expr(mult->lhs);

        generator().pop("rax");
        generator().pop("rbx");
        output().mul("rax", "rbx");
        generator().push("rax");
    }
    void operator()(const Node::BinaryExpr::Minus* minus)
    {
        // This pushes both onto the stop of the stack
        // Need to do RHS first otherwise we are minus-ing in the wrong order (associativity and all that)
        generator().generate_expr(minus->rhs);
        generator().generate_expr(minus->lhs);
        generator().pop("rax");
        generator().pop("rbx");
        output().sub("rax", "rbx");
        generator().push("rax");
    }
    void operator()(const Node::BinaryExpr::Divide* div)
    {
        // This pushes both onto the stop of the stack
        generator().generate_expr(div->rhs);
        generator().generate_expr(div->lhs);

        generator().pop("rax");
        generator().pop("rbx");
        output().div("rbx");
        generator().push("rax");
    }
};

class StatementVisitor : public NodeVisitor
{
public:
    explicit StatementVisitor(Generator& generator): NodeVisitor(generator) {}
    void operator()(const Node::Statement::Let* letStatement)
    {
        size_t offset = 0;
        if (!scopes().empty())
        {
            offset = scopes().back();
        }
        auto it = std::find_if(
                variables().begin() + offset,
                variables().end(),
                [&letStatement](const variable& var) { return var.name == letStatement->identifier.value().value(); });
        if (it != variables().end())
        {
            errors() << make_error(letStatement->identifier, "Identifier ", letStatement->identifier.value().value(), " already used.");
        } else {
            // The variable only exists after its expression, so "let x = x;" uses an outer x
            const auto stackPosition = generator().stackLocation();
            generator().generate_expr(letStatement->letExpr); // This inserts the variable onto the stack
            variables().push_back({ .name = letStatement->identifier.value().value(), .stackPosition = stackPosition });
        }
    }
    void operator()(const Node::Statement::Assign* assignStatement) {
        const std::string identifier = assignStatement->identifier.value().value();
        const variable* found = generator().find_variable(identifier);
        if (found == nullptr) {
            errors() << make_error(assignStatement->identifier, "Undeclared variable ", identifier, ".");
        } else {
            generator().generate_expr(assignStatement->assignExpr); // This evaluates the expression onto the stack
            generator().pop("rax");

            const auto offset = generator().stackLocation() - found->stackPosition - 1;
            output().move("[rsp + " + std::to_string(offset * 8) + "]", "rax");
        }
    }
    void operator()(const Node::Statement::Return* returnStatement)
    {
        generator().generate_expr(returnStatement->returnExpr);
        generator().pop("rax");
        output().exit_program();
    }
    void operator()(const Node::Scope* statementScope)
    {
        generator().generate_scope(statementScope);
    }
    void operator()(const Node::Statement::If* ifStatement)
    {
        // Puts the result of the expr on the top of the stack
        generator().generate_expr(ifStatement->expr);
        // Pop the top of the stack (the result of the expr above) into rax
        generator().pop("rax");
        const auto nextLabel = generator().next_label();
        const auto endLabel = generator().next_label();
        output().compare_and_jump("rax", "0", nextLabel, "begin if");
        generator().generate_scope(ifStatement->scope);
        output().jump_to_label(endLabel, "end if");
        output().write_label(nextLabel);
        if (ifStatement->pred.has_value()) {
            generator().generate_if_predicate(ifStatement->pred.value(), endLabel);
        }
        output().write_label(endLabel, "end of if block");
    }
    void operator()(const Node::Statement::While* whileStatement) {
        const auto whileLabel = generator().next_label();
        const auto endLabel = generator().next_label();
        // The condition is inside the loop, because it has to be worked out again every time round
        output().write_label(whileLabel, "begin while");
        generator().generate_expr(whileStatement->expr);
        generator().pop("rax");
        output().compare_and_jump("rax", "0", endLabel);
        generator().generate_scope(whileStatement->scope);
        output().jump_to_label(whileLabel);
        output().write_label(endLabel, "end of while block");
    }
};

class IfPredicateVisitor : public NodeVisitor
{
public:
    explicit IfPredicateVisitor(Generator& generator, const std::string& endLabel)
    : NodeVisitor(generator)
    , m_endLabel(endLabel)
    {}

    void operator()(const Node::Statement::ElseIf* elseIfStatement) {
        // Puts the result of the expr on the top of the stack
        generator().generate_expr(elseIfStatement->expr);
        // Pop the top of the stack (the result of the expr above) into rax
        generator().pop("rax");
        const auto nextLabel = generator().next_label();
        output().compare_and_jump("rax", "0", nextLabel, "begin else if");
        generator().generate_scope(elseIfStatement->scope);
        output().jump_to_label(m_endLabel, "end else if");
        output().write_label(nextLabel);
        if (elseIfStatement->pred.has_value()) {
            generator().generate_if_predicate(elseIfStatement->pred.value(), m_endLabel);
        }
    }
    void operator()(const Node::Statement::Else* elseStatement) {
        output().write_comment_and_end_line("begin else");
        generator().generate_scope(elseStatement->scope);
    }

private:
    const std::string& m_endLabel;
};

class RelExprVisitor : public NodeVisitor {
public:
    explicit RelExprVisitor(Generator& generator): NodeVisitor(generator) {}
    void operator()(const Node::RelationalExpr::LessThan* lessThanExpr) {
        generator().generate_comparison(lessThanExpr->lhs, lessThanExpr->rhs, "l");
    }
    void operator()(const Node::RelationalExpr::GreaterThan* greaterThanExpr) {
        generator().generate_comparison(greaterThanExpr->lhs, greaterThanExpr->rhs, "g");
    }
    void operator()(const Node::RelationalExpr::LessThanEqual* lessThanEqlExpr) {
        generator().generate_comparison(lessThanEqlExpr->lhs, lessThanEqlExpr->rhs, "le");
    }
    void operator()(const Node::RelationalExpr::GreaterThanEqual* greaterThanEqlExpr) {
        generator().generate_comparison(greaterThanEqlExpr->lhs, greaterThanEqlExpr->rhs, "ge");
    }
};

class EqlExprVisitor : public NodeVisitor {
public:
    explicit EqlExprVisitor(Generator& generator): NodeVisitor(generator) {}
    void operator()(const Node::EqualityExpr::Equal* eqlExpr) {
        generator().generate_comparison(eqlExpr->lhs, eqlExpr->rhs, "e");
    }
    void operator()(const Node::EqualityExpr::NotEqual* notEqlExpr) {
        generator().generate_comparison(notEqlExpr->lhs, notEqlExpr->rhs, "ne");
    }
};

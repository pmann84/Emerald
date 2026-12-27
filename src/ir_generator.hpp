#pragma once

#include "Nodes.hpp"

#include <CompilerError.hpp>
#include <ir/ir.hpp>

#include <optional>
#include <string>
#include <vector>

// Translates the syntax tree into the middle layer
class ir_generator
{
public:
    explicit ir_generator(ErrorHandler& error_handler);

    // The result is only complete if there were no errors
    [[nodiscard]] ir::program generate(const Node::Program& program);

private:
    struct variable
    {
        std::string name;
        ir::slot_id slot;
        bool can_change = false;
    };

    void generate_statement(const Node::Stmt& statement);
    void generate_variable(const Node::Statement::Variable& statement);
    void generate_assign(const Node::Statement::Assign& statement);
    void generate_if(const Node::Statement::If& statement);
    void generate_while(const Node::Statement::While& statement);
    // Runs one of two paths, and carries on in the done block after either of them
    void generate_choice(const Node::Expr& condition, const Node::Scope& scope,
                         const std::optional<Node::IfPredicate*>& otherwise, ir::block_id done);
    void generate_scope(const Node::Scope& scope);

    ir::operand generate_expr(const Node::Expr& expr);
    ir::operand generate_term(const Node::Term& term);
    ir::operand generate_operation(ir::operation op, const Node::Expr& lhs, const Node::Expr& rhs);

    // Returns nullptr if there is no such variable
    [[nodiscard]] const variable* find_variable(const std::string& name) const;

    // Steps are added to the current block, until it is given an end
    void add(ir::instruction instruction);
    void end_block(ir::terminator end);
    // Ends the block where the statements in it run out, which isn't at a statement of its own
    void end_block_after_statements(ir::terminator end);
    ir::block_id create_block(const std::string& label);
    // Every block is continued in once
    void continue_in(ir::block_id block);
    ir::value_id create_value();
    // Drops blocks that nothing goes to, such as the code after a return, and puts the rest in order
    void remove_unreachable_blocks();

    ErrorHandler& m_error_handler;
    ir::function m_function;
    ir::block_id m_block{0};
    size_t m_line = 0; // the line of the source that new steps come from
    std::vector<ir::block_id> m_block_order; // the order that blocks were continued in
    std::vector<variable> m_variables;
    size_t m_scope_start = 0; // the first variable in the innermost scope
};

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
        std::optional<ir::type> type; // nothing if a mistake means that we can't tell
        bool counts_loop = false; // true if a for loop counts with it
    };

    // The result of an expression
    struct typed_operand
    {
        ir::operand operand;
        std::optional<ir::type> type; // nothing if a mistake in it has been reported
    };
    // What an expression with a reported mistake gives
    static constexpr typed_operand mistake{ .operand = int64_t{0}, .type = {} };

    void generate_statement(const Node::Stmt& statement);
    void generate_variable(const Node::Statement::Variable& statement);
    void generate_assign(const Node::Statement::Assign& statement);
    void generate_if(const Node::Statement::If& statement);
    void generate_while(const Node::Statement::While& statement);
    void generate_for(const Node::Statement::For& statement);
    // One end of a for loop
    ir::operand generate_loop_end(const Node::Expr& expr);
    // Adds 1 to an int variable
    void add_one(ir::slot_id slot);
    // Runs one of two paths, and carries on in the done block after either of them
    void generate_choice(const Node::Expr& condition, const Node::Scope& scope,
                         const std::optional<Node::IfPredicate*>& otherwise, ir::block_id done);
    void generate_scope(const Node::Scope& scope);

    typed_operand generate_expr(const Node::Expr& expr);
    typed_operand generate_term(const Node::Term& term);
    typed_operand generate_operation(ir::operation op, const Node::Expr& expr, const Node::Expr& lhs, const Node::Expr& rhs);
    // The type that an operation gives. Reports an error and returns nothing if it can't use these operands
    std::optional<ir::type> check_operation(ir::operation op, const Node::Expr& expr,
                                            const typed_operand& left, const typed_operand& right);
    ir::operand generate_condition(const Node::Expr& expr);
    // The exit code of the program
    ir::operand generate_result(const Node::Expr& expr);

    // Returns nothing if there is no such type
    std::optional<ir::type> find_type(const Token& name);
    // Reports an error if the variable can't hold the value
    void check_fits(const std::string& name, std::optional<ir::type> type, const typed_operand& value, const Node::Expr& expr);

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
    ir::value_id create_value(ir::type type);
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

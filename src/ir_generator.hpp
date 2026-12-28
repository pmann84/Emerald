#pragma once

#include "Nodes.hpp"

#include <CompilerError.hpp>
#include <ir/ir.hpp>

#include <cstddef>
#include <map>
#include <optional>
#include <set>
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
        const char* fixed_because = nullptr; // why it can't change, or nothing if it can
        std::optional<ir::type> type; // nothing if a mistake means that we can't tell
    };

    // The result of an expression
    struct typed_operand
    {
        ir::operand operand;
        std::optional<ir::type> type; // nothing if a mistake in it has been reported
    };
    // What an expression with a reported mistake gives
    static constexpr typed_operand mistake{ .operand = int64_t{0}, .type = {} };

    // What a call needs to know about a function
    struct signature
    {
        struct input
        {
            std::string name;
            std::optional<ir::type> type; // nothing if a mistake means that we can't tell
        };

        std::string name;
        std::vector<input> inputs;
        std::optional<ir::type> result;
        bool is_repeated = false; // true if another function has the same name
        bool result_is_mistake = false; // true if it should have a result, but not of a type that exists
    };

    // Finds out what the function takes and gives, so that it can be called from anywhere in the program
    void add_signature(const Node::Statement::Function& function);
    // Turns statements into a function. The declaration is nothing for main
    ir::function generate_function(const std::vector<Node::Stmt*>& statements, const Node::Statement::Function* declaration, size_t id);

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

    void generate_return(const Node::Statement::Return& statement);
    // Runs a function. Whoever needs the result has to check that there is one
    typed_operand generate_call(const Node::Call& call, bool needs_result);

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
    // The change is true for an assignment, and false for reading the variable
    void report_undeclared(const Token& name, bool is_change);
    // Creates a slot that is needed until m_next_place goes back to what it was before
    ir::slot_id create_slot(const std::string& name, ir::type type);

    // Steps are added to the current block, until it is given an end
    void add(ir::instruction instruction);
    void end_block(ir::terminator end);
    // Ends the block where the statements in it run out, which isn't at a statement of its own
    void end_block_after_statements(ir::terminator end);
    ir::block_id create_block(const std::string& label);
    // Every block is continued in once
    void continue_in(ir::block_id block);
    ir::value_id create_value(ir::type type);
    // Which blocks the function can get to
    [[nodiscard]] std::vector<bool> find_reachable_blocks() const;
    // Drops blocks that nothing goes to, such as the code after a return, and puts the rest in order
    void remove_unreachable_blocks(const std::vector<bool>& reachable);

    ErrorHandler& m_error_handler;
    std::vector<signature> m_functions; // in the same order as in the program, so main is first
    std::map<std::string, size_t> m_function_ids; // the position of each function by name, except for main
    std::set<std::string> m_main_variables; // the names that main has outside any scope
    size_t m_current = 0; // the position of the function being generated
    ir::function m_function;
    ir::block_id m_block{0};
    size_t m_line = 0; // the line of the source that new steps come from
    std::vector<ir::block_id> m_block_order; // the order that blocks were continued in
    std::vector<variable> m_variables;
    size_t m_next_place = 0; // the first place in memory that no variable needs at the moment
    size_t m_scope_start = 0; // the first variable in the innermost scope
};

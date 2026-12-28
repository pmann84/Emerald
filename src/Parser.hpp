#pragma once

#include "../lib/Tokeniser.hpp"
#include "ArenaAllocator.hpp"
#include "Nodes.hpp"

#include <optional>
#include <string>
#include <vector>

class Parser
{
public:
    explicit Parser(std::vector<Token> tokens, ErrorHandler& errorHandler);

    // The nodes in the returned program are owned by this parser
    Node::Program parse();

private:
    // Thrown after an error has been recorded, to get back to the statement loop
    struct ParseFailure {};

    [[nodiscard]] std::optional<Token> peek(size_t offset = 0) const;
    [[nodiscard]] bool next_is(Token::Kind kind, size_t offset = 0) const;
    Token consume();
    std::optional<Token> try_consume(Token::Kind kind);
    // Errors are reported at the last token read, which is where something is missing
    void expect(Token::Kind kind, const std::string& error);

    // Records an error at the next token, or at the last one if there are no more
    [[noreturn]] void fail(const std::string& message);
    [[noreturn]] void fail_at(const Token& token, const std::string& message);
    // Skips the rest of a broken statement so that later errors can still be found
    void skip_statement();
    // Goes past any brackets that the broken statement, which began at start, is still inside of
    void skip_open_brackets(size_t start);

    // Returns nothing if the statement had an error
    std::optional<Node::Stmt*> parse_statement_or_skip(bool is_top_level);
    // Functions can only be at the top level
    Node::Stmt* parse_statement(bool is_top_level);
    std::optional<Node::Term*> parse_term();
    Node::Expr* parse_expr(const std::string& error, int min_precedence = 0);
    Node::Expr* make_operation(const Token& op, Node::Expr* lhs, Node::Expr* rhs);
    Node::Expr* parse_condition(const std::string& keyword);
    Node::Statement::For* parse_for();
    // Reads the < or <= on either side of the counter. Returns true if it is <=, which includes that end
    bool parse_for_limit();
    Node::Statement::Function* parse_function();
    Node::Statement::Function::Input parse_input();
    // Reads what comes after the name of the function
    Node::Call* parse_call(const Token& name);
    Node::Scope* parse_scope();
    std::optional<Node::IfPredicate*> parse_if_predicate();

private:
    const std::vector<Token> m_tokens;
    size_t m_token_pos = 0;
    ArenaAllocator m_allocator;
    ErrorHandler& m_error_handler;
};

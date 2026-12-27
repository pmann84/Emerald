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
    [[nodiscard]] bool nextIs(Token::Kind kind, size_t offset = 0) const;
    Token consume();
    std::optional<Token> tryConsume(Token::Kind kind);
    // Errors are reported at the last token read, which is where something is missing
    void expect(Token::Kind kind, const std::string& error);

    // Records an error at the next token, or at the last one if there are no more
    [[noreturn]] void fail(const std::string& message);
    [[noreturn]] void failAt(const Token& token, const std::string& message);
    // Skips the rest of a broken statement so that later errors can still be found
    void skipStatement();

    // Returns nothing if the statement had an error
    std::optional<Node::Stmt*> parseStatementOrSkip();
    Node::Stmt* parseStatement();
    std::optional<Node::Term*> parseTerm();
    Node::Expr* parseExpr(const std::string& error, int minPrecedence = 0);
    Node::Expr* parseCondition();
    Node::Scope* parseScope();
    std::optional<Node::IfPredicate*> parseIfPredicate();

private:
    const std::vector<Token> m_tokens;
    size_t m_tokenPos = 0;
    ArenaAllocator m_allocator;
    ErrorHandler& m_errorHandler;
};

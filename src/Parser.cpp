#include "Parser.hpp"

#include <charconv>
#include <cstdint>

Parser::Parser(std::vector<Token> tokens, ErrorHandler& errorHandler) :
    m_tokens(std::move(tokens)),
    m_allocator(1024 * 1024),
    m_errorHandler(errorHandler)
{
}

std::optional<Token> Parser::peek(size_t offset) const
{
    if (m_tokenPos + offset >= m_tokens.size())
    {
        return {};
    }
    return m_tokens.at(m_tokenPos + offset);
}

bool Parser::nextIs(Token::Kind kind, size_t offset) const
{
    return m_tokenPos + offset < m_tokens.size() && m_tokens[m_tokenPos + offset].kind() == kind;
}

Token Parser::consume()
{
    return m_tokens.at(m_tokenPos++);
}

std::optional<Token> Parser::tryConsume(Token::Kind kind)
{
    if (nextIs(kind))
    {
        return consume();
    }
    return {};
}

void Parser::expect(Token::Kind kind, const std::string& error)
{
    if (!tryConsume(kind))
    {
        failAt(m_tokens.at(m_tokenPos > 0 ? m_tokenPos - 1 : 0), error);
    }
}

void Parser::fail(const std::string& message)
{
    const auto next = peek();
    failAt(next.has_value() ? next.value() : m_tokens.back(), message);
}

void Parser::failAt(const Token& token, const std::string& message)
{
    m_errorHandler << makeError(token.info().value_or(Token::Info{}), message);
    throw ParseFailure{};
}

void Parser::skipStatement()
{
    size_t depth = 0;
    while (peek().has_value())
    {
        if (nextIs(Token::Kind::OpenCurly))
        {
            depth++;
        }
        else if (nextIs(Token::Kind::CloseCurly))
        {
            if (depth == 0)
            {
                // This closes the scope that the broken statement is in
                return;
            }
            depth--;
            if (depth == 0 && !nextIs(Token::Kind::Else, 1))
            {
                consume();
                return;
            }
        }
        else if (nextIs(Token::Kind::SemiColon) && depth == 0)
        {
            consume();
            return;
        }
        consume();
    }
}

Node::Program Parser::parse()
{
    m_tokenPos = 0;
    Node::Program program;
    while (peek().has_value())
    {
        if (nextIs(Token::Kind::CloseCurly))
        {
            m_errorHandler << makeError(consume().info().value_or(Token::Info{}), "Unexpected }.");
        }
        else if (const auto statement = parseStatementOrSkip())
        {
            program.statements.push_back(statement.value());
        }
    }
    return program;
}

std::optional<Node::Stmt*> Parser::parseStatementOrSkip()
{
    const size_t start = m_tokenPos;
    try
    {
        return parseStatement();
    }
    catch (const ParseFailure&)
    {
        // A missing semicolon is noticed after a complete statement, so when the next token is on a
        // later line it starts a new statement and must not be skipped
        const bool startsNewLine = m_tokenPos > start && peek().has_value()
            && peek()->info()->Line > m_tokens[m_tokenPos - 1].info()->Line;
        if (!startsNewLine)
        {
            skipStatement();
        }
        return {};
    }
}

Node::Expr* Parser::parseExpr(const std::string& error, int minPrecedence)
{
    const auto firstTerm = parseTerm();
    if (!firstTerm.has_value())
    {
        fail(error);
    }

    auto* lhs = m_allocator.alloc<Node::Expr>(firstTerm.value());
    while (peek().has_value())
    {
        const auto precedence = binaryPrecedence(peek()->kind());
        if (!precedence.has_value() || precedence.value() < minPrecedence)
        {
            break;
        }

        const Token op = consume();
        auto* rhs = parseExpr("Expected an expression after the operator.", precedence.value() + 1);

        Node::BinExpr* binary = nullptr;
        switch (op.kind())
        {
            case Token::Kind::Plus:
                binary = m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Add>(lhs, rhs));
                break;
            case Token::Kind::Minus:
                binary = m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Minus>(lhs, rhs));
                break;
            case Token::Kind::Asterisk:
                binary = m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Multiply>(lhs, rhs));
                break;
            case Token::Kind::ForwardSlash:
                binary = m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Divide>(lhs, rhs));
                break;
            default:
                failAt(op, "Unknown operator.");
        }
        lhs = m_allocator.alloc<Node::Expr>(binary);
    }
    return lhs;
}

Node::Stmt* Parser::parseStatement()
{
    if (tryConsume(Token::Kind::Return))
    {
        auto* expr = parseExpr("Invalid expression after return.");
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::Return>(expr));
    }

    if (tryConsume(Token::Kind::Let))
    {
        const auto identifier = tryConsume(Token::Kind::Identifier);
        if (!identifier.has_value())
        {
            fail("Expected a variable name after let.");
        }
        expect(Token::Kind::Equals, "Expected = after variable name.");
        auto* expr = parseExpr("Invalid expression in variable definition.");
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::Let>(identifier.value(), expr));
    }

    if (nextIs(Token::Kind::Identifier) && nextIs(Token::Kind::Equals, 1))
    {
        const Token identifier = consume();
        consume(); // consume equals
        auto* expr = parseExpr("Invalid expression in variable assignment.");
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::Assign>(identifier, expr));
    }

    if (nextIs(Token::Kind::OpenCurly))
    {
        return m_allocator.alloc<Node::Stmt>(parseScope());
    }

    if (tryConsume(Token::Kind::If))
    {
        auto* condition = parseCondition();
        auto* scope = parseScope();
        const auto predicate = parseIfPredicate();
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::If>(condition, scope, predicate));
    }

    if (nextIs(Token::Kind::While))
    {
        // TODO: Parse while statement
        fail("while loops are not supported yet.");
    }

    fail("Invalid statement.");
}

std::optional<Node::Term*> Parser::parseTerm()
{
    if (const auto intLit = tryConsume(Token::Kind::IntLit))
    {
        const std::string digits = intLit->value().value();
        int64_t value = 0;
        if (std::from_chars(digits.data(), digits.data() + digits.size(), value).ec != std::errc{})
        {
            failAt(intLit.value(), "Number " + digits + " is too big.");
        }
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::IntLiteral>(intLit.value()));
    }

    if (const auto identifier = tryConsume(Token::Kind::Identifier))
    {
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::Identifier>(identifier.value()));
    }

    if (tryConsume(Token::Kind::OpenParen))
    {
        auto* expr = parseExpr("Expected expression after open parenthesis.");
        expect(Token::Kind::CloseParen, "Expected close parenthesis.");
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::TermParen>(expr));
    }
    return {};
}

Node::Expr* Parser::parseCondition()
{
    expect(Token::Kind::OpenParen, "Expected ( after if.");
    auto* condition = parseExpr("Expected an expression in the if condition.");
    expect(Token::Kind::CloseParen, "Expected ) after if expression.");
    return condition;
}

Node::Scope* Parser::parseScope()
{
    expect(Token::Kind::OpenCurly, "Expected {.");
    auto* scope = m_allocator.alloc<Node::Scope>();
    while (peek().has_value() && !nextIs(Token::Kind::CloseCurly))
    {
        if (const auto statement = parseStatementOrSkip())
        {
            scope->statements.push_back(statement.value());
        }
    }
    expect(Token::Kind::CloseCurly, "Expected }.");
    return scope;
}

std::optional<Node::IfPredicate*> Parser::parseIfPredicate()
{
    if (!tryConsume(Token::Kind::Else))
    {
        return {};
    }

    if (tryConsume(Token::Kind::If))
    {
        auto* condition = parseCondition();
        auto* scope = parseScope();
        const auto predicate = parseIfPredicate();
        return m_allocator.alloc<Node::IfPredicate>(
            m_allocator.alloc<Node::Statement::ElseIf>(condition, scope, predicate));
    }
    return m_allocator.alloc<Node::IfPredicate>(m_allocator.alloc<Node::Statement::Else>(parseScope()));
}

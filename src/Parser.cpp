#include "Parser.hpp"

#include <charconv>
#include <cstdint>
#include <iterator>

Parser::Parser(std::vector<Token> tokens, ErrorHandler& errorHandler) :
    m_tokens(std::move(tokens)),
    m_allocator(1024 * 1024),
    m_error_handler(errorHandler)
{
}

std::optional<Token> Parser::peek(size_t offset) const
{
    if (m_token_pos + offset >= m_tokens.size())
    {
        return {};
    }
    return m_tokens.at(m_token_pos + offset);
}

bool Parser::next_is(Token::Kind kind, size_t offset) const
{
    return m_token_pos + offset < m_tokens.size() && m_tokens[m_token_pos + offset].kind() == kind;
}

Token Parser::consume()
{
    return m_tokens.at(m_token_pos++);
}

std::optional<Token> Parser::try_consume(Token::Kind kind)
{
    if (next_is(kind))
    {
        return consume();
    }
    return {};
}

void Parser::expect(Token::Kind kind, const std::string& error)
{
    if (!try_consume(kind))
    {
        fail_at(m_tokens.at(m_token_pos > 0 ? m_token_pos - 1 : 0), error);
    }
}

void Parser::fail(const std::string& message)
{
    const auto next = peek();
    fail_at(next.has_value() ? next.value() : m_tokens.back(), message);
}

void Parser::fail_at(const Token& token, const std::string& message)
{
    m_error_handler << make_error(token, message);
    throw ParseFailure{};
}

void Parser::skip_statement()
{
    size_t depth = 0;
    while (peek().has_value())
    {
        if (next_is(Token::Kind::OpenCurly))
        {
            depth++;
        }
        else if (next_is(Token::Kind::CloseCurly))
        {
            if (depth == 0)
            {
                // This closes the scope that the broken statement is in
                return;
            }
            depth--;
            if (depth == 0 && !next_is(Token::Kind::Else, 1))
            {
                consume();
                return;
            }
        }
        else if (next_is(Token::Kind::SemiColon) && depth == 0)
        {
            consume();
            return;
        }
        consume();
    }
}

Node::Program Parser::parse()
{
    m_token_pos = 0;
    Node::Program program;
    while (peek().has_value())
    {
        if (next_is(Token::Kind::CloseCurly))
        {
            m_error_handler << make_error(consume(), "Unexpected }.");
        }
        else if (const auto statement = parse_statement_or_skip())
        {
            program.statements.push_back(statement.value());
        }
    }
    return program;
}

std::optional<Node::Stmt*> Parser::parse_statement_or_skip()
{
    const size_t start = m_token_pos;
    try
    {
        return parse_statement();
    }
    catch (const ParseFailure&)
    {
        // A missing semicolon is noticed after a complete statement, so when the next token is on a
        // later line it starts a new statement and must not be skipped
        const bool startsNewLine = m_token_pos > start && peek().has_value()
            && peek()->info()->Line > m_tokens[m_token_pos - 1].info()->Line;
        if (!startsNewLine)
        {
            skip_statement();
        }
        return {};
    }
}

Node::Expr* Parser::parse_expr(const std::string& error, int min_precedence)
{
    const auto start = peek();
    const auto firstTerm = parse_term();
    if (!firstTerm.has_value())
    {
        fail(error);
    }

    auto* lhs = m_allocator.alloc<Node::Expr>(firstTerm.value(), start->info().value());
    while (peek().has_value())
    {
        const auto precedence = peek()->binary_precedence();
        if (!precedence.has_value() || precedence.value() < min_precedence)
        {
            break;
        }

        const Token op = consume();
        auto* rhs = parse_expr("Expected an expression after the operator.", precedence.value() + 1);

        lhs = make_operation(op, lhs, rhs);
    }
    return lhs;
}

Node::Expr* Parser::make_operation(const Token& op, Node::Expr* lhs, Node::Expr* rhs)
{
    switch (op.kind())
    {
        case Token::Kind::Plus:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Add>(lhs, rhs)), op.info().value());
        case Token::Kind::Minus:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Minus>(lhs, rhs)), op.info().value());
        case Token::Kind::Asterisk:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Multiply>(lhs, rhs)), op.info().value());
        case Token::Kind::ForwardSlash:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Divide>(lhs, rhs)), op.info().value());
        case Token::Kind::LessThan:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::LessThan>(lhs, rhs)), op.info().value());
        case Token::Kind::GreaterThan:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::GreaterThan>(lhs, rhs)), op.info().value());
        case Token::Kind::LessThanEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::LessThanEqual>(lhs, rhs)), op.info().value());
        case Token::Kind::GreaterThanEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::GreaterThanEqual>(lhs, rhs)), op.info().value());
        case Token::Kind::EqualsEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::EqlExpr>(m_allocator.alloc<Node::EqualityExpr::Equal>(lhs, rhs)), op.info().value());
        case Token::Kind::NotEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::EqlExpr>(m_allocator.alloc<Node::EqualityExpr::NotEqual>(lhs, rhs)), op.info().value());
        default:
            fail_at(op, "Unknown operator.");
    }
}

Node::Stmt* Parser::parse_statement()
{
    const auto line = m_tokens.at(m_token_pos).info()->Line;
    if (try_consume(Token::Kind::Return))
    {
        auto* expr = parse_expr("Invalid expression after return.");
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::Return>(expr), line);
    }

    if (next_is(Token::Kind::Def) || next_is(Token::Kind::Mut))
    {
        const bool can_change = consume().kind() == Token::Kind::Mut;
        const auto identifier = try_consume(Token::Kind::Identifier);
        if (!identifier.has_value())
        {
            fail(std::string("Expected a variable name after ") + (can_change ? "mut." : "def."));
        }
        std::optional<Token> type;
        if (try_consume(Token::Kind::Colon))
        {
            type = try_consume(Token::Kind::Identifier);
            if (!type.has_value())
            {
                fail("Expected a type after :.");
            }
        }
        expect(Token::Kind::Equals, type.has_value() ? "Expected = after the type." : "Expected = after variable name.");
        auto* expr = parse_expr("Invalid expression in variable definition.");
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::Variable>(identifier.value(), expr, can_change, type), line);
    }

    if (next_is(Token::Kind::Identifier) && next_is(Token::Kind::Equals, 1))
    {
        const Token identifier = consume();
        consume(); // consume equals
        auto* expr = parse_expr("Invalid expression in variable assignment.");
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::Assign>(identifier, expr), line);
    }

    const bool names_new_variable = next_is(Token::Kind::Identifier, 1)
        && (next_is(Token::Kind::Equals, 2) || next_is(Token::Kind::Colon, 2));
    if (next_is(Token::Kind::Identifier)
        && (names_new_variable || next_is(Token::Kind::Def, 1) || next_is(Token::Kind::Mut, 1)))
    {
        // Written the way another language does it, such as "let x = 1;" or "let mut x = 1;"
        const Token word = consume();
        fail_at(word, "Expected def or mut before a new variable, not " + word.value().value() + ".");
    }

    if (next_is(Token::Kind::OpenCurly))
    {
        return m_allocator.alloc<Node::Stmt>(parse_scope(), line);
    }

    if (try_consume(Token::Kind::If))
    {
        auto* condition = parse_condition("if");
        auto* scope = parse_scope();
        const auto predicate = parse_if_predicate();
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::If>(condition, scope, predicate), line);
    }

    if (try_consume(Token::Kind::While))
    {
        auto* condition = parse_condition("while");
        auto* scope = parse_scope();
        return m_allocator.alloc<Node::Stmt>(m_allocator.alloc<Node::Statement::While>(condition, scope), line);
    }

    fail("Invalid statement.");
}

std::optional<Node::Term*> Parser::parse_term()
{
    if (const auto intLit = try_consume(Token::Kind::IntLit))
    {
        const std::string digits = intLit->value().value();
        int64_t value = 0;
        if (std::from_chars(digits.data(), digits.data() + digits.size(), value).ec != std::errc{})
        {
            fail_at(intLit.value(), "Number " + digits + " is too big.");
        }
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::IntLiteral>(intLit.value()));
    }

    if (const auto floatLit = try_consume(Token::Kind::FloatLit))
    {
        const std::string digits = floatLit->value().value();
        double value = 0;
        if (std::from_chars(digits.data(), std::next(digits.data(), static_cast<std::ptrdiff_t>(digits.size())), value).ec != std::errc{})
        {
            fail_at(floatLit.value(), "Number " + digits + " is too big or too small.");
        }
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::FloatLiteral>(value));
    }

    if (next_is(Token::Kind::True) || next_is(Token::Kind::False))
    {
        const bool value = consume().kind() == Token::Kind::True;
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::BoolLiteral>(value));
    }

    if (const auto identifier = try_consume(Token::Kind::Identifier))
    {
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::Identifier>(identifier.value()));
    }

    if (try_consume(Token::Kind::OpenParen))
    {
        auto* expr = parse_expr("Expected expression after open parenthesis.");
        expect(Token::Kind::CloseParen, "Expected close parenthesis.");
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::TermParen>(expr));
    }
    return {};
}

Node::Expr* Parser::parse_condition(const std::string& keyword)
{
    expect(Token::Kind::OpenParen, "Expected ( after " + keyword + ".");
    auto* condition = parse_expr("Expected an expression in the " + keyword + " condition.");
    expect(Token::Kind::CloseParen, "Expected ) after " + keyword + " expression.");
    return condition;
}

Node::Scope* Parser::parse_scope()
{
    expect(Token::Kind::OpenCurly, "Expected {.");
    auto* scope = m_allocator.alloc<Node::Scope>();
    while (peek().has_value() && !next_is(Token::Kind::CloseCurly))
    {
        if (const auto statement = parse_statement_or_skip())
        {
            scope->statements.push_back(statement.value());
        }
    }
    expect(Token::Kind::CloseCurly, "Expected }.");
    return scope;
}

std::optional<Node::IfPredicate*> Parser::parse_if_predicate()
{
    if (!try_consume(Token::Kind::Else))
    {
        return {};
    }

    if (const auto keyword = try_consume(Token::Kind::If))
    {
        auto* condition = parse_condition("if");
        auto* scope = parse_scope();
        const auto predicate = parse_if_predicate();
        return m_allocator.alloc<Node::IfPredicate>(
            m_allocator.alloc<Node::Statement::ElseIf>(condition, scope, predicate, keyword->info()->Line));
    }
    return m_allocator.alloc<Node::IfPredicate>(m_allocator.alloc<Node::Statement::Else>(parse_scope()));
}

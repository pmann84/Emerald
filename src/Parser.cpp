#include "Parser.hpp"

#include <charconv>
#include <cstdint>
#include <iterator>
#include <utility>

namespace
{
    constexpr const char* for_example = "A for loop is written like for (0 <= i < 10).";

    bool can_start_statement(Token::Kind kind)
    {
        switch (kind)
        {
            case Token::Kind::Fn:
            case Token::Kind::Return:
            case Token::Kind::Def:
            case Token::Kind::Mut:
            case Token::Kind::If:
            case Token::Kind::For:
            case Token::Kind::While:
            case Token::Kind::Identifier:
            case Token::Kind::OpenCurly:
                return true;
            default:
                return false;
        }
    }

    // Whether a statement that begins with this has a scope as part of it
    bool has_scope(Token::Kind kind)
    {
        return kind == Token::Kind::If || kind == Token::Kind::While || kind == Token::Kind::For || kind == Token::Kind::Fn;
    }
}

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
        else if (const auto statement = parse_statement_or_skip(true))
        {
            program.statements.push_back(statement.value());
        }
    }
    return program;
}

std::optional<Node::Stmt*> Parser::parse_statement_or_skip(bool is_top_level)
{
    const size_t start = m_token_pos;
    try
    {
        return parse_statement(is_top_level);
    }
    catch (const ParseFailure&)
    {
        skip_open_brackets(start);
        // A missing semicolon is noticed after a complete statement, so when the next token is on a
        // later line it starts a new statement and must not be skipped
        const bool startsNewLine = m_token_pos > start && peek().has_value()
            && peek()->info()->Line > m_tokens[m_token_pos - 1].info()->Line;
        // The scope of an if, loop or function can be on a line of its own, and is still part of it
        const bool isOwnScope = next_is(Token::Kind::OpenCurly) && has_scope(m_tokens[start].kind());
        if (!startsNewLine || isOwnScope || !can_start_statement(peek()->kind()))
        {
            skip_statement();
        }
        return {};
    }
}

void Parser::skip_open_brackets(size_t start)
{
    const auto change_in_depth = [this](size_t position) {
        const auto kind = m_tokens[position].kind();
        return kind == Token::Kind::OpenParen ? 1 : kind == Token::Kind::CloseParen ? -1 : 0;
    };
    const auto starts_or_ends_scope = [this](size_t position) {
        const auto kind = m_tokens[position].kind();
        return kind == Token::Kind::OpenCurly || kind == Token::Kind::CloseCurly;
    };

    int depth = 0;
    for (size_t position = start; position < m_token_pos; ++position)
    {
        depth += change_in_depth(position);
    }
    // A loop written like C++ has semicolons that don't end the statement, and it might not have brackets at all
    const bool is_loop = m_tokens[start].kind() == Token::Kind::For;
    const bool is_bare_loop = is_loop && start + 1 < m_tokens.size() && m_tokens[start + 1].kind() != Token::Kind::OpenParen;
    if (depth <= 0 && !is_bare_loop)
    {
        return;
    }

    for (size_t position = m_token_pos; depth > 0 && position < m_tokens.size() && !starts_or_ends_scope(position); ++position)
    {
        if (m_tokens[position].kind() == Token::Kind::SemiColon && !is_loop)
        {
            break;
        }
        depth += change_in_depth(position);
        if (depth == 0)
        {
            m_token_pos = position + 1;
            return;
        }
    }

    // There is nothing to close them, so all that is certain is that the rest of a loop's line belongs to it
    if (is_loop)
    {
        const auto line = m_tokens[m_token_pos - 1].info()->Line;
        while (peek().has_value() && peek()->info()->Line == line && !starts_or_ends_scope(m_token_pos))
        {
            consume();
        }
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
    const auto position = op.info().value();
    switch (op.kind())
    {
        case Token::Kind::Plus:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Add>(lhs, rhs)), position);
        case Token::Kind::Minus:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Minus>(lhs, rhs)), position);
        case Token::Kind::Asterisk:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Multiply>(lhs, rhs)), position);
        case Token::Kind::ForwardSlash:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::BinExpr>(m_allocator.alloc<Node::BinaryExpr::Divide>(lhs, rhs)), position);
        case Token::Kind::LessThan:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::LessThan>(lhs, rhs)), position);
        case Token::Kind::GreaterThan:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::GreaterThan>(lhs, rhs)), position);
        case Token::Kind::LessThanEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::LessThanEqual>(lhs, rhs)), position);
        case Token::Kind::GreaterThanEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::RelExpr>(m_allocator.alloc<Node::RelationalExpr::GreaterThanEqual>(lhs, rhs)), position);
        case Token::Kind::EqualsEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::EqlExpr>(m_allocator.alloc<Node::EqualityExpr::Equal>(lhs, rhs)), position);
        case Token::Kind::NotEquals:
            return m_allocator.alloc<Node::Expr>(m_allocator.alloc<Node::EqlExpr>(m_allocator.alloc<Node::EqualityExpr::NotEqual>(lhs, rhs)), position);
        default:
            fail_at(op, "Unknown operator.");
    }
}

Node::Stmt* Parser::parse_statement(bool is_top_level)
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

    if (next_is(Token::Kind::Identifier) && next_is(Token::Kind::OpenParen, 1))
    {
        auto* call = parse_call(consume());
        expect(Token::Kind::SemiColon, "Expected ; after expression.");
        return m_allocator.alloc<Node::Stmt>(call, line);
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

    if (try_consume(Token::Kind::For))
    {
        return m_allocator.alloc<Node::Stmt>(parse_for(), line);
    }

    if (try_consume(Token::Kind::Fn))
    {
        auto* function = parse_function();
        if (!is_top_level)
        {
            m_error_handler << make_error(function->name, "A function can't be inside another function or a block.");
        }
        return m_allocator.alloc<Node::Stmt>(function, line);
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
        return m_allocator.alloc<Node::Term>(m_allocator.alloc<Node::IntLiteral>(value));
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
        if (next_is(Token::Kind::OpenParen))
        {
            return m_allocator.alloc<Node::Term>(parse_call(identifier.value()));
        }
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

Node::Statement::For* Parser::parse_for()
{
    // The ends can be sums, but a comparison in one would take the < that belongs to the loop
    expect(Token::Kind::OpenParen, "Expected ( after for.");
    auto* start = parse_expr(for_example, Token::sum_precedence);
    const bool includes_start = parse_for_limit();
    const auto counter = try_consume(Token::Kind::Identifier);
    if (!counter.has_value())
    {
        fail(for_example);
    }
    const bool includes_end = parse_for_limit();
    auto* end = parse_expr(for_example, Token::sum_precedence);
    expect(Token::Kind::CloseParen, "Expected ) after the end of the for loop's range.");
    auto* scope = parse_scope();
    return m_allocator.alloc<Node::Statement::For>(start, includes_start, counter.value(), includes_end, end, scope);
}

bool Parser::parse_for_limit()
{
    if (next_is(Token::Kind::GreaterThan) || next_is(Token::Kind::GreaterThanEquals))
    {
        fail("A for loop counts up, so it needs < or <= here.");
    }
    if (!next_is(Token::Kind::LessThan) && !next_is(Token::Kind::LessThanEquals))
    {
        fail(for_example);
    }
    return consume().kind() == Token::Kind::LessThanEquals;
}

Node::Statement::Function* Parser::parse_function()
{
    const auto name = try_consume(Token::Kind::Identifier);
    if (!name.has_value())
    {
        fail("Expected a function name after fn.");
    }
    expect(Token::Kind::OpenParen, "Expected ( after the function name.");
    std::vector<Node::Statement::Function::Input> inputs;
    bool has_more = !next_is(Token::Kind::CloseParen);
    while (has_more)
    {
        inputs.push_back(parse_input());
        has_more = try_consume(Token::Kind::Comma).has_value();
    }
    expect(Token::Kind::CloseParen, "Expected , or ) after the input.");

    std::optional<Token> result;
    if (try_consume(Token::Kind::Arrow))
    {
        result = try_consume(Token::Kind::Identifier);
        if (!result.has_value())
        {
            fail("Expected a type after ->.");
        }
    }
    else if (!next_is(Token::Kind::OpenCurly))
    {
        fail("Expected -> or { after the inputs.");
    }
    auto* scope = parse_scope();
    return m_allocator.alloc<Node::Statement::Function>(name.value(), std::move(inputs), result, scope);
}

Node::Statement::Function::Input Parser::parse_input()
{
    const auto name = try_consume(Token::Kind::Identifier);
    if (!name.has_value())
    {
        fail("Expected the name of an input.");
    }
    expect(Token::Kind::Colon, "Expected : and a type after the input's name.");
    const auto type = try_consume(Token::Kind::Identifier);
    if (!type.has_value())
    {
        fail("Expected a type after :.");
    }
    return { .name = name.value(), .type = type.value() };
}

Node::Call* Parser::parse_call(const Token& name)
{
    consume(); // the opening bracket
    std::vector<Node::Expr*> inputs;
    bool has_more = !next_is(Token::Kind::CloseParen);
    while (has_more)
    {
        inputs.push_back(parse_expr("Expected a value to give the function."));
        has_more = try_consume(Token::Kind::Comma).has_value();
    }
    expect(Token::Kind::CloseParen, "Expected , or ) after the value.");
    return m_allocator.alloc<Node::Call>(name, std::move(inputs));
}

Node::Scope* Parser::parse_scope()
{
    expect(Token::Kind::OpenCurly, "Expected {.");
    auto* scope = m_allocator.alloc<Node::Scope>();
    while (peek().has_value() && !next_is(Token::Kind::CloseCurly))
    {
        if (const auto statement = parse_statement_or_skip(false))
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

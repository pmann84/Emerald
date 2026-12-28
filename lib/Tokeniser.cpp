#include "Tokeniser.hpp"

#include <cctype>
#include <sstream>

std::map<char, Token::Kind> Tokeniser::SymbolTokenMap = {
    {';', Token::Kind::SemiColon},
    {'(', Token::Kind::OpenParen},
    {')', Token::Kind::CloseParen},
    {'=', Token::Kind::Equals},
    {'+', Token::Kind::Plus},
    {'*', Token::Kind::Asterisk},
    {'-', Token::Kind::Minus},
    {'/', Token::Kind::ForwardSlash},
    {'\\', Token::Kind::BackSlash},
    {'{', Token::Kind::OpenCurly},
    {'}', Token::Kind::CloseCurly},
    {'[', Token::Kind::OpenSquare},
    {']', Token::Kind::CloseSquare},
    {'<', Token::Kind::LessThan},
    {'>', Token::Kind::GreaterThan},
    {'.', Token::Kind::Dot},
    {',', Token::Kind::Comma},
    {':', Token::Kind::Colon},
    {'\'', Token::Kind::SingleQuote},
    {'\"', Token::Kind::DoubleQuote},
    {'|', Token::Kind::Pipe},
    {'!', Token::Kind::Exclamation}
};

std::map<std::string, Token::Kind> Tokeniser::TwoSymbolTokenMap = {
    {"==", Token::Kind::EqualsEquals},
    {"!=", Token::Kind::NotEquals},
    {"<=", Token::Kind::LessThanEquals},
    {">=", Token::Kind::GreaterThanEquals},
    {"->", Token::Kind::Arrow}
};

std::map<std::string, Token::Kind> Tokeniser::KeywordTokenMap = {
    {"fn", Token::Kind::Fn},
    {"return", Token::Kind::Return},
    {"def", Token::Kind::Def},
    {"mut", Token::Kind::Mut},
    {"if", Token::Kind::If},
    {"for", Token::Kind::For},
    {"else", Token::Kind::Else},
    {"while", Token::Kind::While},
    {"true", Token::Kind::True},
    {"false", Token::Kind::False}
};

namespace {
    // The <cctype> functions are undefined for negative values, which a plain char can hold
    bool isSpace(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }
    bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
    bool isIdentifierStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_'; }
    bool isIdentifierPart(char c) { return isIdentifierStart(c) || isDigit(c); }
    // Every byte after the first in a multi-byte UTF-8 character looks like 10xxxxxx
    bool isUtf8Continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }
}

Tokeniser::Tokeniser(std::string source, std::string filename, ErrorHandler& errorHandler)
    : m_src(std::move(source))
    , m_filename(std::move(filename))
    , m_errorHandler(errorHandler)
{
}

TokenVector Tokeniser::tokenise()
{
    // Start from the beginning in case tokenise is called twice
    m_srcPos = 0;
    m_posInLine = 1;
    m_lineNo = 1;

    TokenVector tokens{};
    while (peek().has_value())
    {
        const char current = peek().value();
        const Token::Info info = getCurrentTokenInfo();

        if (isSpace(current))
        {
            consume();
        }
        else if (isIdentifierStart(current))
        {
            std::string word;
            while (peek().has_value() && isIdentifierPart(peek().value()))
            {
                word += consume();
            }

            // Check if it's a key word
            if (const auto keyword = KeywordTokenMap.find(word); keyword != KeywordTokenMap.end())
            {
                tokens.push_back(makeToken(keyword->second, info));
            }
            else
            {
                tokens.push_back(makeToken(Token::Kind::Identifier, info, word));
            }
        }
        else if (isDigit(current))
        {
            std::string number;
            while (peek().has_value() && isDigit(peek().value()))
            {
                number += consume();
            }
            // A dot only belongs to the number if there are digits after it
            const bool isFloat = peek() == '.' && peek(1).has_value() && isDigit(peek(1).value());
            if (isFloat)
            {
                number += consume();
                while (peek().has_value() && isDigit(peek().value()))
                {
                    number += consume();
                }
            }
            tokens.push_back(makeToken(isFloat ? Token::Kind::FloatLit : Token::Kind::IntLit, info, number));
        }
        else if (current == '#')
        {
            skipComment();
        }
        else if (const auto symbols = TwoSymbolTokenMap.find(m_src.substr(m_srcPos, 2)); symbols != TwoSymbolTokenMap.end())
        {
            consume();
            consume();
            tokens.push_back(makeToken(symbols->second, info));
        }
        else if (const auto symbol = SymbolTokenMap.find(current); symbol != SymbolTokenMap.end())
        {
            consume();
            tokens.push_back(makeToken(symbol->second, info));
        }
        else
        {
            std::string character(1, consume());
            while (peek().has_value() && isUtf8Continuation(peek().value()))
            {
                character += consume();
            }
            m_errorHandler << make_error(info, "Unexpected character '" + character + "'.");
        }
    }
    return tokens;
}

void Tokeniser::skipComment()
{
    const Token::Info info = getCurrentTokenInfo();
    consume(); // the opening #

    if (peek() != '*')
    {
        // Single line comment, which runs up to the end of the line
        while (peek().has_value() && peek() != '\n')
        {
            consume();
        }
        return;
    }

    // Multi-line comment, which runs up to the closing *#
    consume();
    while (peek().has_value())
    {
        if (peek() == '*' && peek(1) == '#')
        {
            consume();
            consume();
            return;
        }
        consume();
    }
    m_errorHandler << make_error(info, "Comment is never closed, expected *#.");
}

std::optional<char> Tokeniser::peek(size_t offset) const
{
    if (m_srcPos + offset >= m_src.size())
    {
        return {};
    }
    return m_src.at(m_srcPos + offset);
}

char Tokeniser::consume()
{
    const char consumed = m_src.at(m_srcPos++);
    if (consumed == '\n')
    {
        m_lineNo++;
        m_posInLine = 1;
    }
    else
    {
        m_posInLine++;
    }
    return consumed;
}

Token::Info Tokeniser::getCurrentTokenInfo() const
{
    Token::Info info = { .File = m_filename, .Line = m_lineNo, .Pos = m_posInLine };
    return info;
}

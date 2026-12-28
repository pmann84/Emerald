#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <optional>

class Token
{
public:
    struct Info
    {
        std::string File;
        size_t Line = 0;
        size_t Pos = 0;
    };

    enum class Kind
    {
        Fn,
        Return,
        Def,
        Mut,
        If,
        Else,
        For,
        While,
        IntLit,
        FloatLit,
        True,
        False,
        Identifier,
        OpenParen,
        CloseParen,
        OpenCurly,
        CloseCurly,
        OpenSquare,
        CloseSquare,
        Equals,
        EqualsEquals,
        NotEquals,
        Plus,
        Asterisk,
        Minus,
        ForwardSlash,
        BackSlash,
        LessThan,
        GreaterThan,
        LessThanEquals,
        GreaterThanEquals,
        Arrow,
        Hash,
        SemiColon,
        Dot,
        Comma,
        Colon,
        SingleQuote,
        DoubleQuote,
        Pipe,
        Comment,
        Exclamation,
        Unexpected
    };

    explicit Token(Kind kind, std::optional<Info> info, std::optional<std::string> value);

    [[nodiscard]] Kind kind() const { return m_kind; }
    [[nodiscard]] std::optional<Info> info() const { return m_info; }
    [[nodiscard]] std::optional<std::string> value() const { return m_value; }

    // The precedence of + and -. Everything that binds more loosely is a comparison
    static constexpr uint8_t sum_precedence = 2;

    // How tightly an operator binds, or nothing if this isn't an operator between two values
    [[nodiscard]] std::optional<uint8_t> binary_precedence() const
    {
        switch (kind())
        {
            case Kind::EqualsEquals:
            case Kind::NotEquals:
                return 0;
            case Kind::LessThan:
            case Kind::GreaterThan:
            case Kind::LessThanEquals:
            case Kind::GreaterThanEquals:
                return 1;
            case Kind::Minus:
            case Kind::Plus:
                return sum_precedence;
            case Kind::Asterisk:
            case Kind::ForwardSlash:
                return 3;
            default:
                return {};
        }
    }

private:
    Kind m_kind;
    std::optional<Info> m_info;
    std::optional<std::string> m_value;
};

using TokenVector = std::vector<Token>;

inline Token makeToken(Token::Kind kind, std::optional<Token::Info> info, std::optional<std::string> value) {
    Token t(kind, info, std::move(value));
    return t;
}

inline Token makeToken(Token::Kind kind, std::optional<Token::Info> info) {
    Token t(kind, info, {});
    return t;
}

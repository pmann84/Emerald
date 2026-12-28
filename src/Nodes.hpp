#pragma once

#include <Token.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace Node {
    struct IntLiteral
    {
        int64_t value = 0;
    };

    struct FloatLiteral
    {
        double value = 0;
    };

    struct BoolLiteral
    {
        bool value = false;
    };

    struct Identifier
    {
        Token identifier;
    };

    struct Expr;

    namespace BinaryExpr {
        struct Add
        {
            Expr *lhs, *rhs;
        };

        struct Multiply
        {
            Expr *lhs, *rhs;
        };

        struct Minus
        {
            Expr *lhs, *rhs;
        };

        struct Divide
        {
            Expr *lhs, *rhs;
        };
    }

    using BinExpr = std::variant<BinaryExpr::Add*, BinaryExpr::Multiply*, BinaryExpr::Minus*, BinaryExpr::Divide*>;

    namespace RelationalExpr {
        struct LessThan {
            Expr *lhs, *rhs;
        };
        struct GreaterThan {
            Expr *lhs, *rhs;
        };
        struct LessThanEqual {
            Expr *lhs, *rhs;
        };
        struct GreaterThanEqual {
            Expr *lhs, *rhs;
        };
    }

    using RelExpr = std::variant<RelationalExpr::LessThan*, RelationalExpr::GreaterThan*, RelationalExpr::LessThanEqual*, RelationalExpr::GreaterThanEqual*>;

    namespace EqualityExpr {
        struct Equal {
            Expr *lhs, *rhs;
        };
        struct NotEqual {
            Expr *lhs, *rhs;
        };
    }

    using EqlExpr = std::variant<EqualityExpr::Equal*, EqualityExpr::NotEqual*>;

    // Runs a function, as in "area(3, 4)"
    struct Call
    {
        Token name;
        std::vector<Expr*> inputs;
    };

    struct TermParen
    {
        Expr* expr;
    };

    using Term = std::variant<IntLiteral*, FloatLiteral*, BoolLiteral*, Identifier*, TermParen*, Call*>;

    struct Expr
    {
        std::variant<Term*, BinExpr*, EqlExpr*, RelExpr*> expr;
        Token::Info position; // of the operator if there is one, or else of where it starts
    };

    struct Scope;
    namespace Statement {
        struct If;
        struct While;
        struct For;
        struct Function;

        struct Return
        {
            Expr* returnExpr;
        };

        // Creates a variable
        struct Variable
        {
            Token identifier;
            Expr* expr = nullptr;
            bool can_change = false; // true for mut, and false for def
            std::optional<Token> type; // the name of the type, if it is written out
        };

        struct Assign
        {
            Token identifier;
            Expr* assignExpr;
        };
    }
    struct Stmt
    {
        std::variant<Statement::Return*, Statement::Variable*, Scope*, Statement::If*, Statement::Assign*, Statement::While*, Statement::For*, Statement::Function*, Call*> stmt;
        size_t line = 0; // where it starts in the source
    };

    struct Scope
    {
        std::vector<Stmt*> statements;
    };

    namespace Statement {
        struct ElseIf;
        struct Else;
    }
    using IfPredicate = std::variant<Statement::ElseIf*, Statement::Else*>;

    namespace Statement {
        struct ElseIf
        {
            Expr* expr;
            Scope* scope;
            std::optional<IfPredicate*> pred;
            size_t line = 0; // where its "if" is in the source
        };

        struct If
        {
            Expr* expr;
            Scope* scope;
            std::optional<IfPredicate*> pred;
        };

        struct Else
        {
            Scope* scope;
        };

        struct While {
            Expr* expr;
            Scope* scope;
        };

        // Counts up from one end to the other, as in "for (0 <= i < 10) { }"
        struct For
        {
            Expr* start = nullptr;
            bool includes_start = false;
            Token counter;
            bool includes_end = false;
            Expr* end = nullptr;
            Scope* scope = nullptr;
        };

        // Creates a function, as in "fn area(width: int, height: int) -> int { }"
        struct Function
        {
            struct Input
            {
                Token name;
                Token type;
            };

            Token name;
            std::vector<Input> inputs;
            std::optional<Token> result; // the name of its type, if there is one
            Scope* scope = nullptr;
        };
    }


    struct Program
    {
        std::vector<Stmt*> statements;
    };
}
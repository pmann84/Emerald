#include <Tokeniser.hpp>

#include <gtest/gtest.h>

#include <iterator>

TEST(TokeniserTests, TestSingleReturnStatement)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "return 60;";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Check number of tokens
    ASSERT_EQ(tokens.size(), 3);

    // Check token kinds
    EXPECT_EQ(tokens[0].kind(), Token::Kind::Return);
    EXPECT_EQ(tokens[1].kind(), Token::Kind::IntLit);
    EXPECT_EQ(tokens[2].kind(), Token::Kind::SemiColon);

    // Check token contents
    EXPECT_EQ(tokens[1].value(), "60");
}

TEST(TokeniserTests, TestCommentOnItsOwnLine)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "# this is a comment";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Comments don't produce tokens
    EXPECT_TRUE(tokens.empty());
    EXPECT_FALSE(handler.hasErrored());
}

TEST(TokeniserTests, TestCommentOnLine)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "def x = 10; # this is a comment";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Check number of tokens
    ASSERT_EQ(tokens.size(), 5);

    // Check token kinds
    EXPECT_EQ(tokens[0].kind(), Token::Kind::Def);
    EXPECT_EQ(tokens[1].kind(), Token::Kind::Identifier);
    EXPECT_EQ(tokens[2].kind(), Token::Kind::Equals);
    EXPECT_EQ(tokens[3].kind(), Token::Kind::IntLit);
    EXPECT_EQ(tokens[4].kind(), Token::Kind::SemiColon);

    // Check token contents
    EXPECT_EQ(tokens[1].value(), "x");
    EXPECT_EQ(tokens[3].value(), "10");
}

TEST(TokeniserTests, TestTokenInfoOnDefStatementIsCorrect)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "def x = 10;";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Check number of tokens
    ASSERT_EQ(tokens.size(), 5);

    // Check token info
    EXPECT_EQ(tokens[0].info().value().File, testFilename);
    EXPECT_EQ(tokens[0].info().value().Line, 1);
    EXPECT_EQ(tokens[0].info().value().Pos, 1);

    EXPECT_EQ(tokens[1].info().value().File, testFilename);
    EXPECT_EQ(tokens[1].info().value().Line, 1);
    EXPECT_EQ(tokens[1].info().value().Pos, 5);

    EXPECT_EQ(tokens[2].info().value().File, testFilename);
    EXPECT_EQ(tokens[2].info().value().Line, 1);
    EXPECT_EQ(tokens[2].info().value().Pos, 7);

    EXPECT_EQ(tokens[3].info().value().File, testFilename);
    EXPECT_EQ(tokens[3].info().value().Line, 1);
    EXPECT_EQ(tokens[3].info().value().Pos, 9);

    EXPECT_EQ(tokens[4].info().value().File, testFilename);
    EXPECT_EQ(tokens[4].info().value().Line, 1);
    EXPECT_EQ(tokens[4].info().value().Pos, 11);
}

TEST(TokeniserTests, TestTokenInfoOnReturnStatementIsCorrect)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "return 10;";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Check number of tokens
    ASSERT_EQ(tokens.size(), 3);

    // Check token info
    EXPECT_EQ(tokens[0].info().value().File, testFilename);
    EXPECT_EQ(tokens[0].info().value().Line, 1);
    EXPECT_EQ(tokens[0].info().value().Pos, 1);

    EXPECT_EQ(tokens[1].info().value().File, testFilename);
    EXPECT_EQ(tokens[1].info().value().Line, 1);
    EXPECT_EQ(tokens[1].info().value().Pos, 8);

    EXPECT_EQ(tokens[2].info().value().File, testFilename);
    EXPECT_EQ(tokens[2].info().value().Line, 1);
    EXPECT_EQ(tokens[2].info().value().Pos, 10);
}

TEST(TokeniserTests, TestTokenInfoOnReturnStatementWithCommentIsCorrect)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "return 10; # A comment";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Check number of tokens
    ASSERT_EQ(tokens.size(), 3);

    // Check token info
    EXPECT_EQ(tokens[0].info().value().File, testFilename);
    EXPECT_EQ(tokens[0].info().value().Line, 1);
    EXPECT_EQ(tokens[0].info().value().Pos, 1);

    EXPECT_EQ(tokens[1].info().value().File, testFilename);
    EXPECT_EQ(tokens[1].info().value().Line, 1);
    EXPECT_EQ(tokens[1].info().value().Pos, 8);

    EXPECT_EQ(tokens[2].info().value().File, testFilename);
    EXPECT_EQ(tokens[2].info().value().Line, 1);
    EXPECT_EQ(tokens[2].info().value().Pos, 10);
}

TEST(TokeniserTests, TestTokenInfoOnMultilineStatementWithCommentIsCorrect)
{
    std::string testFilename = "test.emd";
    ErrorHandler handler;
    const std::string source = "def x = 10;\nreturn 10; # A comment";
    Tokeniser tokeniser(source, testFilename, handler);

    const auto tokens = tokeniser.tokenise();
    // Check number of tokens
    ASSERT_EQ(tokens.size(), 8);

    // Check token info
    EXPECT_EQ(tokens[0].info().value().File, testFilename);
    EXPECT_EQ(tokens[0].info().value().Line, 1);
    EXPECT_EQ(tokens[0].info().value().Pos, 1);

    EXPECT_EQ(tokens[1].info().value().File, testFilename);
    EXPECT_EQ(tokens[1].info().value().Line, 1);
    EXPECT_EQ(tokens[1].info().value().Pos, 5);

    EXPECT_EQ(tokens[2].info().value().File, testFilename);
    EXPECT_EQ(tokens[2].info().value().Line, 1);
    EXPECT_EQ(tokens[2].info().value().Pos, 7);

    EXPECT_EQ(tokens[3].info().value().File, testFilename);
    EXPECT_EQ(tokens[3].info().value().Line, 1);
    EXPECT_EQ(tokens[3].info().value().Pos, 9);

    EXPECT_EQ(tokens[4].info().value().File, testFilename);
    EXPECT_EQ(tokens[4].info().value().Line, 1);
    EXPECT_EQ(tokens[4].info().value().Pos, 11);

    EXPECT_EQ(tokens[5].info().value().File, testFilename);
    EXPECT_EQ(tokens[5].info().value().Line, 2);
    EXPECT_EQ(tokens[5].info().value().Pos, 1);

    EXPECT_EQ(tokens[6].info().value().File, testFilename);
    EXPECT_EQ(tokens[6].info().value().Line, 2);
    EXPECT_EQ(tokens[6].info().value().Pos, 8);

    EXPECT_EQ(tokens[7].info().value().File, testFilename);
    EXPECT_EQ(tokens[7].info().value().Line, 2);
    EXPECT_EQ(tokens[7].info().value().Pos, 10);
}

TEST(TokeniserTests, TestIdentifiersCanContainUnderscoresAndDigits)
{
    ErrorHandler handler;
    Tokeniser tokeniser("my_name2 _x", "test.emd", handler);

    const auto tokens = tokeniser.tokenise();
    ASSERT_EQ(tokens.size(), 2);
    EXPECT_EQ(tokens[0].value(), "my_name2");
    EXPECT_EQ(tokens[1].value(), "_x");
    EXPECT_FALSE(handler.hasErrored());
}

TEST(TokeniserTests, TestUnknownCharactersAreReportedOnceEach)
{
    ErrorHandler handler;
    Tokeniser tokeniser("1 @ \xC2\xA3 2", "test.emd", handler); // the second one is a pound sign in UTF-8

    const auto tokens = tokeniser.tokenise();
    EXPECT_EQ(tokens.size(), 2);
    EXPECT_EQ(std::distance(handler.begin(), handler.end()), 2);
}

TEST(TokeniserTests, TestMultiLineCommentCanContainItsOwnSymbols)
{
    ErrorHandler handler;
    Tokeniser tokeniser("#* a * b # c **#5", "test.emd", handler);

    const auto tokens = tokeniser.tokenise();
    ASSERT_EQ(tokens.size(), 1);
    EXPECT_EQ(tokens[0].value(), "5");
    EXPECT_FALSE(handler.hasErrored());
}

TEST(TokeniserTests, TestPositionIsCorrectAfterWindowsLineEndings)
{
    ErrorHandler handler;
    Tokeniser tokeniser("# comment\r\n#* two\r\nlines *#\r\nx", "test.emd", handler);

    const auto tokens = tokeniser.tokenise();
    ASSERT_EQ(tokens.size(), 1);
    EXPECT_EQ(tokens[0].info().value().Line, 4);
    EXPECT_EQ(tokens[0].info().value().Pos, 1);
}

TEST(TokeniserTests, TestTokenisingTwiceGivesTheSameResult)
{
    ErrorHandler handler;
    Tokeniser tokeniser("def x\n= 1;", "test.emd", handler);

    const auto first = tokeniser.tokenise();
    const auto second = tokeniser.tokenise();
    ASSERT_EQ(first.size(), second.size());
    EXPECT_EQ(first.back().info().value().Line, second.back().info().value().Line);
    EXPECT_EQ(first.back().info().value().Pos, second.back().info().value().Pos);
}

TEST(TokeniserTests, TestTwoCharacterOperatorsAreSingleTokens)
{
    ErrorHandler handler;
    Tokeniser tokeniser("== != <= >= < > = !", "test.emd", handler);

    const auto tokens = tokeniser.tokenise();
    ASSERT_EQ(tokens.size(), 8);
    EXPECT_EQ(tokens[0].kind(), Token::Kind::EqualsEquals);
    EXPECT_EQ(tokens[1].kind(), Token::Kind::NotEquals);
    EXPECT_EQ(tokens[2].kind(), Token::Kind::LessThanEquals);
    EXPECT_EQ(tokens[3].kind(), Token::Kind::GreaterThanEquals);
    EXPECT_EQ(tokens[4].kind(), Token::Kind::LessThan);
    EXPECT_EQ(tokens[5].kind(), Token::Kind::GreaterThan);
    EXPECT_EQ(tokens[6].kind(), Token::Kind::Equals);
    EXPECT_EQ(tokens[7].kind(), Token::Kind::Exclamation);
}

TEST(TokeniserTests, TestDecimalsAreOneToken)
{
    ErrorHandler handler;
    Tokeniser tokeniser("1.25 1. true", "test.emd", handler);

    const auto tokens = tokeniser.tokenise();
    ASSERT_EQ(tokens.size(), 4);
    EXPECT_EQ(tokens[0].kind(), Token::Kind::FloatLit);
    EXPECT_EQ(tokens[0].value(), "1.25");
    // Without digits after it, the dot isn't part of the number
    EXPECT_EQ(tokens[1].kind(), Token::Kind::IntLit);
    EXPECT_EQ(tokens[2].kind(), Token::Kind::Dot);
    EXPECT_EQ(tokens[3].kind(), Token::Kind::True);
}

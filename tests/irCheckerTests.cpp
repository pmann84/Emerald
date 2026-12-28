#include <ir/checker.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;

namespace
{
    // A main function with one slot, two values, and the blocks given
    ir::program program_with(std::vector<ir::block> blocks)
    {
        return { .functions = { {
            .name = "main",
            .result = ir::type::integer,
            .slots = { { .name = "x", .kind = ir::type::integer } },
            .values = { ir::type::integer, ir::type::integer },
            .blocks = std::move(blocks)
        } } };
    }

    constexpr ir::value_id v1{ 0 };
    constexpr ir::value_id v2{ 1 };
    constexpr ir::slot_id x{ 0 };
    const ir::terminator leave_with_zero = ir::leave{ int64_t{ 0 } };
}

TEST(IrCheckerTests, TestCorrectProgramHasNoProblems)
{
    const auto program = program_with({
        { "start", { { ir::store{ x, int64_t{ 1 } } }, { ir::load{ v1, x } } }, ir::branch{ v1, { 1 }, { 1 } } },
        { "done", { { ir::load{ v2, x } } }, ir::leave{ v2 } }
    });
    EXPECT_THAT(ir::check(program), IsEmpty());
}

TEST(IrCheckerTests, TestFunctionNeedsABlock)
{
    EXPECT_THAT(ir::check(program_with({})), ElementsAre(HasSubstr("has no blocks")));
}

TEST(IrCheckerTests, TestBlockNeedsAnEnd)
{
    EXPECT_THAT(ir::check(program_with({ { "start", {}, {} } })), ElementsAre(HasSubstr("there is no end")));
}

TEST(IrCheckerTests, TestValueMustBeSetBeforeItIsUsed)
{
    const auto program = program_with({
        { "start", { { ir::binary{ v2, ir::operation::add, v1, int64_t{ 1 } } }, { ir::load{ v1, x } } }, leave_with_zero }
    });
    EXPECT_THAT(ir::check(program), ElementsAre(HasSubstr("uses %1 before it is set")));
}

TEST(IrCheckerTests, TestValueCannotUseItself)
{
    const auto program = program_with({
        { "start", { { ir::binary{ v1, ir::operation::add, v1, int64_t{ 1 } } } }, leave_with_zero }
    });
    EXPECT_THAT(ir::check(program), ElementsAre(HasSubstr("uses %1 before it is set")));
}

TEST(IrCheckerTests, TestValueCannotBeSetTwice)
{
    const auto program = program_with({
        { "start", { { ir::load{ v1, x } }, { ir::load{ v1, x } } }, leave_with_zero }
    });
    EXPECT_THAT(ir::check(program), ElementsAre(HasSubstr("sets %1 twice")));
}

TEST(IrCheckerTests, TestValueStaysInItsBlock)
{
    const auto program = program_with({
        { "start", { { ir::load{ v1, x } } }, ir::jump{ { 1 } } },
        { "done", {}, ir::leave{ v1 } }
    });
    EXPECT_THAT(ir::check(program), ElementsAre(HasSubstr("in block done uses %1, which was set in another block")));
}

TEST(IrCheckerTests, TestBlocksAreNamedAsTheyArePrinted)
{
    const auto program = program_with({
        { "then", {}, ir::jump{ { 1 } } },
        { "then", {}, ir::leave{ v1 } }
    });
    EXPECT_THAT(ir::check(program), ElementsAre(HasSubstr("in block then.2 uses %1")));
}

TEST(IrCheckerTests, TestEverythingMentionedMustExist)
{
    const auto program = program_with({
        { "start", { { ir::store{ { 5 }, int64_t{ 1 } } }, { ir::load{ { 6 }, x } } }, ir::branch{ ir::value_id{ 7 }, { 8 }, { 0 } } }
    });
    EXPECT_THAT(ir::check(program), ElementsAre(
        HasSubstr("uses a slot that doesn't exist"),
        HasSubstr("sets a value that doesn't exist"),
        HasSubstr("uses a value that doesn't exist"),
        HasSubstr("goes to a block that doesn't exist")));
}

namespace
{
    // The problems in a main function that has a float slot, a bool slot and an int slot, and values of the same types
    std::vector<std::string> problems_with_types(std::vector<ir::step> steps, ir::terminator end = leave_with_zero)
    {
        const std::vector types = { ir::type::floating, ir::type::boolean, ir::type::integer };
        return ir::check({ .functions = { {
            .name = "main",
            .result = ir::type::integer,
            .slots = { { "f", types[0] }, { "b", types[1] }, { "i", types[2] } },
            .values = types,
            .blocks = { { "start", std::move(steps), std::move(end) } }
        } } });
    }

    constexpr ir::value_id float_value{ 0 };
    constexpr ir::value_id bool_value{ 1 };
    constexpr ir::value_id int_value{ 2 };
    constexpr ir::slot_id float_slot{ 0 };
}

TEST(IrCheckerTests, TestCorrectTypesHaveNoProblems)
{
    EXPECT_THAT(problems_with_types({
        { ir::binary{ float_value, ir::operation::add, 1.5, 2.5 } },
        { ir::store{ float_slot, float_value } },
        { ir::binary{ bool_value, ir::operation::less, float_value, 1.0 } },
        { ir::convert{ int_value, bool_value } }
    }, ir::leave{ int_value }), IsEmpty());
}

TEST(IrCheckerTests, TestSlotsOnlyHoldTheirType)
{
    EXPECT_THAT(problems_with_types({ { ir::store{ float_slot, int64_t{ 1 } } } }),
                ElementsAre(HasSubstr("stores the wrong type")));
    EXPECT_THAT(problems_with_types({ { ir::load{ int_value, float_slot } } }),
                ElementsAre(HasSubstr("sets %3 to the wrong type")));
}

TEST(IrCheckerTests, TestOneMistakeIsReportedOnce)
{
    // The values are still set, even though what they are set from is missing
    EXPECT_THAT(problems_with_types({ { ir::load{ int_value, { 5 } } } }, ir::leave{ int_value }),
                ElementsAre(HasSubstr("uses a slot that doesn't exist")));
    EXPECT_THAT(problems_with_types({ { ir::binary{ int_value, ir::operation::add, ir::value_id{ 9 }, int64_t{ 1 } } } },
                                    ir::leave{ int_value }),
                ElementsAre(HasSubstr("uses a value that doesn't exist")));
}

TEST(IrCheckerTests, TestOperationsNeedMatchingTypes)
{
    EXPECT_THAT(problems_with_types({ { ir::binary{ float_value, ir::operation::add, 1.5, int64_t{ 1 } } } }),
                ElementsAre(HasSubstr("uses the wrong types together")));
    EXPECT_THAT(problems_with_types({ { ir::binary{ bool_value, ir::operation::add, true, true } } }),
                testing::Contains(HasSubstr("uses the wrong types together")));
    EXPECT_THAT(problems_with_types({ { ir::binary{ int_value, ir::operation::less, int64_t{ 1 }, int64_t{ 2 } } } }),
                ElementsAre(HasSubstr("sets %3 to the wrong type")));
}

TEST(IrCheckerTests, TestOtherStepsNeedTheRightType)
{
    EXPECT_THAT(problems_with_types({ { ir::convert{ int_value, 1.5 } } }),
                ElementsAre(HasSubstr("converts the wrong type")));
    EXPECT_THAT(problems_with_types({}, ir::branch{ 1.5, { 0 }, { 0 } }),
                ElementsAre(HasSubstr("branches on the wrong type")));
    EXPECT_THAT(problems_with_types({}, ir::leave{ true }), ElementsAre(HasSubstr("returns the wrong type")));
}

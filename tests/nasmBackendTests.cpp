#include <ir/checker.hpp>
#include <nasm_backend.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using testing::HasSubstr;
using testing::IsEmpty;

namespace
{
    constexpr ir::value_id v1{ 0 };
    constexpr ir::value_id v2{ 1 };
    constexpr ir::slot_id x{ 0 };

    // Sets v1 to x, then uses it in a step and again at the end of the block
    ir::program program_using_v1_twice(ir::terminator end)
    {
        return { .functions = { {
            .name = "main",
            .result = ir::type::integer,
            .slots = { { .name = "x", .kind = ir::type::integer } },
            .values = { ir::type::integer, ir::type::integer },
            .blocks = {
                { "start", {
                    { ir::store{ x, int64_t{ 7 } } },
                    { ir::load{ v1, x } },
                    { ir::binary{ v2, ir::operation::add, v1, int64_t{ 1 } } }
                }, end },
                { "done", {}, ir::leave{ int64_t{ 0 } } }
            }
        } } };
    }

    ir::program program_with_slots(size_t count)
    {
        std::vector<ir::slot> slots;
        slots.reserve(count);
        for (size_t i = 0; i < count; ++i)
        {
            slots.push_back({ .name = "x", .kind = ir::type::integer, .place = i });
        }
        return { .functions = { {
            .name = "main",
            .result = ir::type::integer,
            .slots = std::move(slots),
            .values = {},
            .blocks = { { "start", {}, ir::leave{ int64_t{ 0 } } } }
        } } };
    }
}

TEST(NasmBackendTests, TestValueReturnedAfterAnotherUseIsKept)
{
    const auto program = program_using_v1_twice(ir::leave{ v1 });
    ASSERT_THAT(ir::check(program), IsEmpty());

    const auto assembly = generate_nasm(program, target::linux_x64, "test.emd");
    EXPECT_THAT(assembly, HasSubstr("mov qword [rbp - 24], rax\n\tmov rax, qword [rbp - 16]\n\tmov rdi, rax"));
}

TEST(NasmBackendTests, TestValueBranchedOnAfterAnotherUseIsKept)
{
    const auto program = program_using_v1_twice(ir::branch{ v1, { 1 }, { 1 } });
    ASSERT_THAT(ir::check(program), IsEmpty());

    const auto assembly = generate_nasm(program, target::linux_x64, "test.emd");
    EXPECT_THAT(assembly, HasSubstr("mov qword [rbp - 24], rax\n\tmov rax, qword [rbp - 16]\n\tcmp rax, 0"));
}

TEST(NasmBackendTests, TestWindowsStackIsTouchedToItsEnd)
{
    const auto assembly = generate_nasm(program_with_slots(1024), target::windows_x64, "test.emd");
    EXPECT_THAT(assembly, HasSubstr("mov qword [rbp - 4096], 0\n\tmov qword [rbp - 8192], 0\n\tsub rsp, 8192"));
}

TEST(NasmBackendTests, TestLinuxStackIsTouchedOnEveryPage)
{
    const auto assembly = generate_nasm(program_with_slots(1024), target::linux_x64, "test.emd");
    EXPECT_THAT(assembly, HasSubstr("mov qword [rbp - 4096], 0\n\tsub rsp, 8192"));
}

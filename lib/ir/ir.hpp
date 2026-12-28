#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// The middle layer: a program as lists of small typed steps, between the syntax tree and the assembly.
// docs/middle-layer/README.md explains it with an example.
namespace ir
{
    enum class type
    {
        integer, // 64-bit and signed
        floating, // 64-bit
        boolean
    };

    // These name things in a function by their position in its lists
    struct slot_id { size_t index; };
    struct value_id { size_t index; };
    struct block_id { size_t index; };

    // Names a function by its position in the program
    struct function_id { size_t index; };

    // Something a step can read: a number, true or false, or the result of an earlier step
    using operand = std::variant<int64_t, double, bool, value_id>;

    enum class operation
    {
        add,
        subtract,
        multiply,
        divide,
        equal,
        not_equal,
        less,
        less_equal,
        greater,
        greater_equal
    };

    // Reads a slot
    struct load
    {
        value_id result;
        slot_id from;
    };

    // Writes to a slot
    struct store
    {
        slot_id to;
        operand from;
    };

    // Works out a new value from two others of the same type. Comparisons give a boolean
    struct binary
    {
        value_id result;
        operation op;
        operand lhs;
        operand rhs;
    };

    // Turns a boolean into an integer, which is 1 for true and 0 for false
    struct convert
    {
        value_id result;
        operand from;
    };

    // Runs another function with these inputs. The result is nothing if there isn't one, or if it isn't needed
    struct call
    {
        std::optional<value_id> result;
        function_id to;
        std::vector<operand> inputs;
    };

    using instruction = std::variant<load, store, binary, convert, call>;

    // An instruction, and the line of the source it came from, or 0 if it didn't come from one
    struct step
    {
        instruction what;
        size_t line = 0;
    };

    // Goes to another block
    struct jump
    {
        block_id to;
    };

    // Goes to one block if the condition is true or an integer other than 0, and to the other if not
    struct branch
    {
        operand condition;
        block_id if_true;
        block_id if_false;
    };

    // Leaves the function, with its result if it has one. Leaving main ends the program
    struct leave
    {
        std::optional<operand> result;
    };

    using terminator = std::variant<jump, branch, leave>;

    // Steps that always run together, from first to last. The last thing a block does is its end
    struct block
    {
        std::string label;
        std::vector<step> steps;
        std::optional<terminator> end;
        size_t end_line = 0; // the line of the source that the end came from, or 0
    };

    // Somewhere to keep a variable, or anything else that has to last longer than a block, which can be written to many times
    struct slot
    {
        std::string name;
        type kind;
        // Slots that are never needed at the same time can have the same place, so that they share memory.
        // Inputs don't need one
        size_t place = 0;
    };

    struct function
    {
        std::string name;
        std::optional<type> result; // nothing if it doesn't give one
        size_t inputs = 0; // the first slots are the inputs, which the caller fills in
        std::vector<slot> slots;
        std::vector<type> values; // the type of each value
        std::vector<block> blocks; // starts at the first one
        size_t line = 0; // the line of the source that it is declared on, or 0 for main
    };

    struct program
    {
        std::vector<function> functions; // main is the first one
    };

    // Whether an operation compares two values, instead of doing arithmetic
    bool is_comparison(operation op);

    // The type of something that a step in the function reads. If it is a value, it has to exist
    type type_of(const function& function, const operand& operand);
}

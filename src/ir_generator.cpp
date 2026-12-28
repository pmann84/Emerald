#include "ir_generator.hpp"

#include "overloaded.hpp"

#include <ir/printer.hpp>

#include <algorithm>
#include <iterator>
#include <utility>

namespace {
    // How an operation is written in Emerald
    std::string symbol(ir::operation op)
    {
        switch (op)
        {
            case ir::operation::add: return "+";
            case ir::operation::subtract: return "-";
            case ir::operation::multiply: return "*";
            case ir::operation::divide: return "/";
            case ir::operation::equal: return "==";
            case ir::operation::not_equal: return "!=";
            case ir::operation::less: return "<";
            case ir::operation::less_equal: return "<=";
            case ir::operation::greater: return ">";
            case ir::operation::greater_equal: return ">=";
        }
        return "?";
    }

    // The type with "a" or "an" in front of it
    std::string a_type(ir::type type)
    {
        return (type == ir::type::integer ? "an " : "a ") + ir::type_name(type);
    }

    // A whole number written in the program is an easy one to turn into a float
    std::string float_hint(const ir::operand& operand)
    {
        const auto* number = std::get_if<int64_t>(&operand);
        return number == nullptr ? "" : " Write " + std::to_string(*number) + ".0 to make it a float.";
    }
}

ir_generator::ir_generator(ErrorHandler& error_handler) : m_error_handler(error_handler)
{
}

ir::program ir_generator::generate(const Node::Program& program)
{
    std::vector<const Node::Statement::Function*> declarations;
    m_functions = { { .name = "main", .inputs = {}, .result = ir::type::integer } };
    m_function_ids.clear();
    m_main_variables.clear();
    for (const auto* statement : program.statements)
    {
        if (const auto* function = std::get_if<Node::Statement::Function*>(&statement->stmt))
        {
            declarations.push_back(*function);
            add_signature(**function);
        }
        else if (const auto* variable = std::get_if<Node::Statement::Variable*>(&statement->stmt))
        {
            m_main_variables.insert((*variable)->identifier.value().value());
        }
    }

    ir::program result;
    result.functions.push_back(generate_function(program.statements, nullptr, 0));
    for (const auto* declaration : declarations)
    {
        result.functions.push_back(generate_function(declaration->scope->statements, declaration, result.functions.size()));
    }
    return result;
}

void ir_generator::add_signature(const Node::Statement::Function& function)
{
    const std::string name = function.name.value().value();
    if (name == "main")
    {
        // Someone used to other languages would expect it to run by itself
        m_error_handler << make_error(function.name, "A program starts at its first statement, so it doesn't have a main function.");
    }
    const auto [existing, is_new] = m_function_ids.emplace(name, m_functions.size());
    if (!is_new)
    {
        m_error_handler << make_error(function.name, "There is already a function called ", name, ".");
        // Calls may be meant for either of them, so don't report those too
        m_functions[existing->second].is_repeated = true;
    }

    signature added{ .name = name, .inputs = {}, .result = {} };
    for (const auto& input : function.inputs)
    {
        added.inputs.push_back({ .name = input.name.value().value(), .type = find_type(input.type) });
    }
    if (function.result.has_value())
    {
        added.result = find_type(function.result.value());
        added.result_is_mistake = !added.result.has_value();
    }
    m_functions.push_back(std::move(added));
}

ir::function ir_generator::generate_function(const std::vector<Node::Stmt*>& statements,
                                             const Node::Statement::Function* declaration, size_t id)
{
    const auto& declared = m_functions[id];
    m_current = id;
    m_function = { .name = declared.name, .result = declared.result, .inputs = declared.inputs.size(), .slots = {}, .values = {}, .blocks = {},
                   .line = declaration == nullptr ? 0 : declaration->name.info()->Line };
    m_block_order.clear();
    m_variables.clear();
    m_scope_start = 0;
    m_line = 0;

    for (size_t i = 0; i < declared.inputs.size(); ++i)
    {
        const auto& input = declared.inputs[i];
        const auto slot = create_slot(input.name, input.type.value_or(ir::type::integer));
        const auto existing = std::find_if(m_variables.begin(), m_variables.end(), [&input](const variable& other) { return other.name == input.name; });
        if (existing != m_variables.end())
        {
            m_error_handler << make_error(declaration->inputs[i].name, "Identifier ", input.name, " already used.");
            existing->type.reset();
            continue;
        }
        m_variables.push_back({ .name = input.name, .slot = slot, .fixed_because = "it is an input. Copy it into a mut variable first", .type = input.type });
    }
    m_next_place = 0; // the caller makes room for the inputs

    continue_in(create_block("start"));
    for (const auto* statement : statements)
    {
        generate_statement(*statement);
    }

    const auto last = m_block;
    // Main exits with 0 if it doesn't return. Other functions that need a result get an error below
    const auto result = declared.result.has_value() ? std::optional<ir::operand>(int64_t{0}) : std::nullopt;
    end_block_after_statements(ir::leave{ result });
    const auto reachable = find_reachable_blocks();
    if (declaration != nullptr && declared.result.has_value() && reachable[last.index])
    {
        m_error_handler << make_error(declaration->name, declared.name, " can end without returning ", a_type(declared.result.value()), ".");
    }
    remove_unreachable_blocks(reachable);
    return std::move(m_function);
}

void ir_generator::generate_statement(const Node::Stmt& statement)
{
    m_line = statement.line;
    std::visit(overloaded{
        [this](const Node::Statement::Return* node) { generate_return(*node); },
        [this](const Node::Statement::Variable* node) { generate_variable(*node); },
        [this](const Node::Statement::Assign* node) { generate_assign(*node); },
        [this](const Node::Statement::If* node) { generate_if(*node); },
        [this](const Node::Statement::While* node) { generate_while(*node); },
        [this](const Node::Statement::For* node) { generate_for(*node); },
        [](const Node::Statement::Function*) {}, // each one is generated by itself
        [this](const Node::Call* node) { generate_call(*node, false); },
        [this](const Node::Scope* node) { generate_scope(*node); }
    }, statement.stmt);
}

void ir_generator::generate_variable(const Node::Statement::Variable& statement)
{
    const std::string name = statement.identifier.value().value();
    const auto existing = std::find_if(
        m_variables.begin() + static_cast<std::ptrdiff_t>(m_scope_start), m_variables.end(),
        [&name](const variable& other) { return other.name == name; });
    if (existing != m_variables.end())
    {
        m_error_handler << make_error(statement.identifier, "Identifier ", name, " already used.");
        // Later uses of the variable may be fine once this is fixed, so don't report those too
        if (statement.can_change)
        {
            existing->fixed_because = nullptr;
        }
        existing->type.reset();
        return;
    }

    // The variable only exists after its expression, so "def x = x;" uses an outer x
    const auto initial = generate_expr(*statement.expr);
    auto type = initial.type;
    if (statement.type.has_value())
    {
        type = find_type(statement.type.value());
        check_fits(name, type, initial, *statement.expr);
    }
    const auto slot = create_slot(name, type.value_or(ir::type::integer));
    const char* fixed_because = statement.can_change ? nullptr : "it was made with def. Use mut instead if it should change";
    m_variables.push_back({ .name = name, .slot = slot, .fixed_because = fixed_because, .type = type });
    add(ir::store{ .to = slot, .from = initial.operand });
}

void ir_generator::generate_assign(const Node::Statement::Assign& statement)
{
    const std::string name = statement.identifier.value().value();
    const variable* found = find_variable(name);
    if (found == nullptr)
    {
        report_undeclared(statement.identifier, true);
        return;
    }
    if (found->fixed_because != nullptr)
    {
        m_error_handler << make_error(statement.identifier, "Can't change ", name, ", because ", found->fixed_because, ".");
        return;
    }
    const auto value = generate_expr(*statement.assignExpr);
    check_fits(name, found->type, value, *statement.assignExpr);
    add(ir::store{ .to = found->slot, .from = value.operand });
}

void ir_generator::generate_if(const Node::Statement::If& statement)
{
    const auto done = create_block("done");
    generate_choice(*statement.expr, *statement.scope, statement.pred, done);
    continue_in(done);
}

void ir_generator::generate_choice(const Node::Expr& condition, const Node::Scope& scope,
                                   const std::optional<Node::IfPredicate*>& otherwise, ir::block_id done)
{
    const auto then_block = create_block("then");
    const auto else_block = otherwise.has_value() ? create_block("else") : done;
    end_block(ir::branch{ .condition = generate_condition(condition), .if_true = then_block, .if_false = else_block });

    continue_in(then_block);
    generate_scope(scope);
    end_block_after_statements(ir::jump{ done });

    if (otherwise.has_value())
    {
        continue_in(else_block);
        std::visit(overloaded{
            [this, done](const Node::Statement::ElseIf* node) {
                m_line = node->line;
                generate_choice(*node->expr, *node->scope, node->pred, done);
            },
            [this, done](const Node::Statement::Else* node) {
                generate_scope(*node->scope);
                end_block_after_statements(ir::jump{ done });
            }
        }, *otherwise.value());
    }
}

void ir_generator::generate_while(const Node::Statement::While& statement)
{
    const auto loop = create_block("loop");
    const auto body = create_block("body");
    const auto done = create_block("done");
    const auto line = m_line;
    end_block(ir::jump{ loop });

    // The condition is inside the loop, because it has to be worked out again every time round
    continue_in(loop);
    end_block(ir::branch{ .condition = generate_condition(*statement.expr), .if_true = body, .if_false = done });

    continue_in(body);
    generate_scope(*statement.scope);
    m_line = line; // a debugger shows the condition again after the last statement inside
    end_block(ir::jump{ loop });

    continue_in(done);
}

void ir_generator::generate_for(const Node::Statement::For& statement)
{
    const auto line = m_line;
    // Both ends are worked out once, before the counter exists
    const auto start = generate_loop_end(*statement.start);
    const auto end = generate_loop_end(*statement.end);

    const std::string name = statement.counter.value().value();
    const auto outer_place = m_next_place;
    const auto counter = create_slot(name, ir::type::integer);
    add(ir::store{ .to = counter, .from = start });

    // A value only lasts for one block, so the end has to be kept in a slot of its own unless it's a plain number
    std::optional<ir::slot_id> end_slot;
    if (std::holds_alternative<ir::value_id>(end))
    {
        end_slot = create_slot(name + ".end", ir::type::integer);
        add(ir::store{ .to = end_slot.value(), .from = end });
    }
    // Compares the counter with the end, and goes to one of two blocks
    const auto compare = [&](ir::operation op, ir::block_id if_true, ir::block_id if_false) {
        const auto current = create_value(ir::type::integer);
        add(ir::load{ .result = current, .from = counter });
        auto limit = end;
        if (end_slot.has_value())
        {
            const auto loaded = create_value(ir::type::integer);
            add(ir::load{ .result = loaded, .from = end_slot.value() });
            limit = loaded;
        }
        const auto result = create_value(ir::type::boolean);
        add(ir::binary{ .result = result, .op = op, .lhs = current, .rhs = limit });
        end_block(ir::branch{ .condition = result, .if_true = if_true, .if_false = if_false });
    };

    const auto loop = create_block("loop");
    const auto body = create_block("body");
    const auto done = create_block("done");
    if (!statement.includes_start)
    {
        // Adding 1 to the largest int would wrap round, so check that there is anything to count first
        const auto first = create_block("first");
        compare(ir::operation::less, first, done);
        continue_in(first);
        add_one(counter);
    }
    end_block(ir::jump{ loop });

    continue_in(loop);
    compare(statement.includes_end ? ir::operation::less_equal : ir::operation::less, body, done);

    continue_in(body);
    const auto outer_start = std::exchange(m_scope_start, m_variables.size());
    m_variables.push_back({ .name = name, .slot = counter, .fixed_because = "the for loop counts with it", .type = ir::type::integer });
    generate_scope(*statement.scope);
    m_variables.resize(m_scope_start);
    m_scope_start = outer_start;

    m_line = line; // a debugger shows the loop's own line again after the last statement inside
    if (statement.includes_end)
    {
        // The end may be the largest int, so stop there instead of counting past it
        const auto next = create_block("next");
        compare(ir::operation::less, next, done);
        continue_in(next);
        add_one(counter);
        end_block(ir::jump{ body });
    }
    else
    {
        add_one(counter);
        end_block(ir::jump{ loop });
    }

    continue_in(done);
    m_next_place = outer_place;
}

ir::operand ir_generator::generate_loop_end(const Node::Expr& expr)
{
    const auto result = generate_expr(expr);
    if (result.type.has_value() && result.type != ir::type::integer)
    {
        m_error_handler << make_error(expr.position, "A for loop counts with ints, so this can't be " + a_type(result.type.value()) + ".");
    }
    return result.operand;
}

void ir_generator::add_one(ir::slot_id slot)
{
    const auto before = create_value(ir::type::integer);
    add(ir::load{ .result = before, .from = slot });
    const auto after = create_value(ir::type::integer);
    add(ir::binary{ .result = after, .op = ir::operation::add, .lhs = before, .rhs = int64_t{1} });
    add(ir::store{ .to = slot, .from = after });
}

void ir_generator::generate_scope(const Node::Scope& scope)
{
    const auto outer_start = std::exchange(m_scope_start, m_variables.size());
    const auto outer_place = m_next_place;
    for (const auto* statement : scope.statements)
    {
        generate_statement(*statement);
    }
    m_variables.resize(m_scope_start);
    m_scope_start = outer_start;
    m_next_place = outer_place;
}

ir_generator::typed_operand ir_generator::generate_expr(const Node::Expr& expr)
{
    using ir::operation;
    return std::visit(overloaded{
        [this](const Node::Term* node) { return generate_term(*node); },
        [this, &expr](const Node::BinExpr* node) {
            return std::visit(overloaded{
                [this, &expr](const Node::BinaryExpr::Add* op) { return generate_operation(operation::add, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::BinaryExpr::Minus* op) { return generate_operation(operation::subtract, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::BinaryExpr::Multiply* op) { return generate_operation(operation::multiply, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::BinaryExpr::Divide* op) { return generate_operation(operation::divide, expr, *op->lhs, *op->rhs); }
            }, *node);
        },
        [this, &expr](const Node::RelExpr* node) {
            return std::visit(overloaded{
                [this, &expr](const Node::RelationalExpr::LessThan* op) { return generate_operation(operation::less, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::RelationalExpr::GreaterThan* op) { return generate_operation(operation::greater, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::RelationalExpr::LessThanEqual* op) { return generate_operation(operation::less_equal, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::RelationalExpr::GreaterThanEqual* op) { return generate_operation(operation::greater_equal, expr, *op->lhs, *op->rhs); }
            }, *node);
        },
        [this, &expr](const Node::EqlExpr* node) {
            return std::visit(overloaded{
                [this, &expr](const Node::EqualityExpr::Equal* op) { return generate_operation(operation::equal, expr, *op->lhs, *op->rhs); },
                [this, &expr](const Node::EqualityExpr::NotEqual* op) { return generate_operation(operation::not_equal, expr, *op->lhs, *op->rhs); }
            }, *node);
        }
    }, expr.expr);
}

ir_generator::typed_operand ir_generator::generate_term(const Node::Term& term)
{
    return std::visit(overloaded{
        [](const Node::IntLiteral* node) -> typed_operand {
            return { .operand = node->value, .type = ir::type::integer };
        },
        [](const Node::FloatLiteral* node) -> typed_operand {
            return { .operand = node->value, .type = ir::type::floating };
        },
        [](const Node::BoolLiteral* node) -> typed_operand {
            return { .operand = node->value, .type = ir::type::boolean };
        },
        [this](const Node::Identifier* node) -> typed_operand {
            const std::string name = node->identifier.value().value();
            const variable* found = find_variable(name);
            if (found == nullptr)
            {
                report_undeclared(node->identifier, false);
                return mistake;
            }
            const auto result = create_value(found->type.value_or(ir::type::integer));
            add(ir::load{ .result = result, .from = found->slot });
            return { .operand = result, .type = found->type };
        },
        [this](const Node::TermParen* node) { return generate_expr(*node->expr); },
        [this](const Node::Call* node) { return generate_call(*node, true); }
    }, term);
}

ir_generator::typed_operand ir_generator::generate_call(const Node::Call& call, bool needs_result)
{
    const std::string name = call.name.value().value();
    std::vector<typed_operand> inputs;
    std::transform(call.inputs.begin(), call.inputs.end(), std::back_inserter(inputs), [this](const Node::Expr* input) { return generate_expr(*input); });

    const auto id = m_function_ids.find(name);
    if (id == m_function_ids.end())
    {
        m_error_handler << make_error(call.name, "Unknown function ", name, ".");
        return mistake;
    }
    const auto* found = &m_functions[id->second];
    if (found->is_repeated)
    {
        return mistake;
    }
    if (inputs.size() != found->inputs.size())
    {
        m_error_handler << make_error(call.name, name, " takes ", found->inputs.size(), found->inputs.size() == 1 ? " input" : " inputs",
                                      ", but this gives it ", inputs.size(), ".");
    }
    else
    {
        for (size_t i = 0; i < inputs.size(); ++i)
        {
            check_fits(found->inputs[i].name, found->inputs[i].type, inputs[i], *call.inputs[i]);
        }
    }
    if (!found->result.has_value())
    {
        if (needs_result && !found->result_is_mistake)
        {
            m_error_handler << make_error(call.name, name, " doesn't give a result to use here.");
        }
        if (needs_result)
        {
            return mistake;
        }
    }

    std::vector<ir::operand> operands;
    std::transform(inputs.begin(), inputs.end(), std::back_inserter(operands), [](const typed_operand& input) { return input.operand; });
    const auto result = needs_result ? std::optional(create_value(found->result.value())) : std::nullopt;
    add(ir::call{ .result = result, .to = { id->second }, .inputs = std::move(operands) });
    return result.has_value() ? typed_operand{ .operand = result.value(), .type = found->result } : mistake;
}

ir_generator::typed_operand ir_generator::generate_operation(ir::operation op, const Node::Expr& expr,
                                                             const Node::Expr& lhs, const Node::Expr& rhs)
{
    const auto left = generate_expr(lhs);
    const auto right = generate_expr(rhs);
    const auto type = check_operation(op, expr, left, right);
    if (!type.has_value())
    {
        return mistake;
    }
    const auto result = create_value(type.value());
    add(ir::binary{ .result = result, .op = op, .lhs = left.operand, .rhs = right.operand });
    return { .operand = result, .type = type };
}

std::optional<ir::type> ir_generator::check_operation(ir::operation op, const Node::Expr& expr,
                                                      const typed_operand& left, const typed_operand& right)
{
    if (!left.type.has_value() || !right.type.has_value())
    {
        return {};
    }
    if (left.type != right.type)
    {
        std::string hint;
        if (left.type == ir::type::floating || right.type == ir::type::floating)
        {
            hint = float_hint(left.type == ir::type::floating ? right.operand : left.operand);
        }
        m_error_handler << make_error(expr.position, "Can't use " + symbol(op) + " with " + a_type(left.type.value())
            + " and " + a_type(right.type.value()) + "." + hint);
        return {};
    }
    const bool works_on_bools = op == ir::operation::equal || op == ir::operation::not_equal;
    if (left.type == ir::type::boolean && !works_on_bools)
    {
        m_error_handler << make_error(expr.position, "Can't use " + symbol(op) + " with bools.");
        return {};
    }
    return ir::is_comparison(op) ? ir::type::boolean : left.type;
}

ir::operand ir_generator::generate_condition(const Node::Expr& expr)
{
    const auto condition = generate_expr(expr);
    if (condition.type == ir::type::floating)
    {
        m_error_handler << make_error(expr.position, "A condition can't be a float. Compare it with something instead.");
    }
    return condition.operand;
}

void ir_generator::generate_return(const Node::Statement::Return& statement)
{
    const auto& expr = *statement.returnExpr;
    if (m_current == 0)
    {
        end_block(ir::leave{ generate_result(expr) });
    }
    else
    {
        const auto& function = m_functions[m_current];
        const auto result = generate_expr(expr);
        if (function.result.has_value() && result.type.has_value() && result.type != function.result)
        {
            const std::string hint = function.result == ir::type::floating ? float_hint(result.operand) : "";
            m_error_handler << make_error(expr.position, function.name + " returns " + a_type(function.result.value())
                + ", so it can't return " + a_type(result.type.value()) + "." + hint);
        }
        if (!function.result.has_value() && !function.result_is_mistake)
        {
            m_error_handler << make_error(expr.position, function.name + " can't return anything, because it has no -> and type after its inputs.");
        }
        end_block(ir::leave{ result.operand });
    }
    // Anything after a return can't run, but may still have mistakes to report
    continue_in(create_block("unreachable"));
}

ir::operand ir_generator::generate_result(const Node::Expr& expr)
{
    const auto result = generate_expr(expr);
    if (result.type == ir::type::floating)
    {
        m_error_handler << make_error(expr.position, "A program can't return a float, because its exit code is a whole number.");
    }
    if (result.type == ir::type::boolean)
    {
        const auto exit_code = create_value(ir::type::integer);
        add(ir::convert{ .result = exit_code, .from = result.operand });
        return exit_code;
    }
    return result.operand;
}

std::optional<ir::type> ir_generator::find_type(const Token& name)
{
    const std::string wanted = name.value().value();
    for (const auto type : { ir::type::integer, ir::type::floating, ir::type::boolean })
    {
        if (ir::type_name(type) == wanted)
        {
            return type;
        }
    }
    m_error_handler << make_error(name, "Unknown type ", wanted, ". The types are int, float and bool.");
    return {};
}

void ir_generator::check_fits(const std::string& name, std::optional<ir::type> type, const typed_operand& value,
                              const Node::Expr& expr)
{
    if (type.has_value() && value.type.has_value() && type != value.type)
    {
        const std::string hint = type == ir::type::floating ? float_hint(value.operand) : "";
        m_error_handler << make_error(expr.position, "Can't put " + a_type(value.type.value()) + " in " + name
            + ", which is " + a_type(type.value()) + "." + hint);
    }
}

const ir_generator::variable* ir_generator::find_variable(const std::string& name) const
{
    // Search from the newest variable so that inner scopes hide outer ones
    const auto found = std::find_if(
        m_variables.rbegin(), m_variables.rend(),
        [&name](const variable& existing) { return existing.name == name; });
    return found == m_variables.rend() ? nullptr : &*found;
}

void ir_generator::report_undeclared(const Token& name, bool is_change)
{
    const std::string text = name.value().value();
    if (m_current != 0 && m_main_variables.contains(text))
    {
        m_error_handler << make_error(name, "Can't ", is_change ? "change " : "use ", text, " here, because it is outside the function.",
                                      is_change ? "" : " Give it to the function as an input.");
        return;
    }
    if (m_function_ids.contains(text))
    {
        m_error_handler << make_error(name, text, " is a function, so it ", is_change ? "can't be changed." : "needs brackets after it to call it.");
        return;
    }
    m_error_handler << make_error(name, "Undeclared variable ", text, ".");
}

ir::slot_id ir_generator::create_slot(const std::string& name, ir::type type)
{
    m_function.slots.push_back({ .name = name, .kind = type, .place = m_next_place++ });
    return { m_function.slots.size() - 1 };
}

void ir_generator::add(ir::instruction instruction)
{
    m_function.blocks[m_block.index].steps.push_back({ .what = std::move(instruction), .line = m_line });
}

void ir_generator::end_block(ir::terminator end)
{
    auto& block = m_function.blocks[m_block.index];
    block.end = std::move(end);
    block.end_line = m_line;
}

void ir_generator::end_block_after_statements(ir::terminator end)
{
    end_block(std::move(end));
    // This counts as part of the last statement, so that a debugger doesn't stop again. A block with no
    // steps is only passed through, so it has no line to show
    auto& block = m_function.blocks[m_block.index];
    block.end_line = block.steps.empty() ? 0 : block.steps.back().line;
}

ir::block_id ir_generator::create_block(const std::string& label)
{
    m_function.blocks.push_back({ .label = label, .steps = {}, .end = {}, .end_line = 0 });
    return { m_function.blocks.size() - 1 };
}

void ir_generator::continue_in(ir::block_id block)
{
    m_block = block;
    m_block_order.push_back(block);
}

ir::value_id ir_generator::create_value(ir::type type)
{
    m_function.values.push_back(type);
    return { m_function.values.size() - 1 };
}

std::vector<bool> ir_generator::find_reachable_blocks() const
{
    std::vector<bool> reachable(m_function.blocks.size(), false);
    std::vector<ir::block_id> to_visit{ m_block_order.front() };
    while (!to_visit.empty())
    {
        const auto current = to_visit.back();
        to_visit.pop_back();
        if (reachable[current.index])
        {
            continue;
        }
        reachable[current.index] = true;
        std::visit(overloaded{
            [&](const ir::jump& end) { to_visit.push_back(end.to); },
            [&](const ir::branch& end) { to_visit.insert(to_visit.end(), { end.if_true, end.if_false }); },
            [](const ir::leave&) {}
        }, m_function.blocks[current.index].end.value());
    }
    return reachable;
}

void ir_generator::remove_unreachable_blocks(const std::vector<bool>& reachable)
{
    // Moving the blocks into the order they were written in also makes them easier to read
    std::vector<ir::block> kept;
    std::vector<ir::block_id> new_ids(m_function.blocks.size(), ir::block_id{0});
    for (const auto block : m_block_order)
    {
        if (reachable[block.index])
        {
            new_ids[block.index] = { kept.size() };
            kept.push_back(std::move(m_function.blocks[block.index]));
        }
    }
    for (auto& block : kept)
    {
        std::visit(overloaded{
            [&](ir::jump& end) { end.to = new_ids[end.to.index]; },
            [&](ir::branch& end) {
                end.if_true = new_ids[end.if_true.index];
                end.if_false = new_ids[end.if_false.index];
            },
            [](ir::leave&) {}
        }, block.end.value());
    }
    m_function.blocks = std::move(kept);
}

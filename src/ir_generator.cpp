#include "ir_generator.hpp"

#include "overloaded.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

ir_generator::ir_generator(ErrorHandler& error_handler) : m_error_handler(error_handler)
{
}

ir::program ir_generator::generate(const Node::Program& program)
{
    m_function = { .name = "main", .result = ir::type::integer, .slots = {}, .values = {}, .blocks = {} };
    m_block_order.clear();
    m_variables.clear();
    m_scope_start = 0;
    m_line = 0;

    continue_in(create_block("start"));
    for (const auto* statement : program.statements)
    {
        generate_statement(*statement);
    }
    // A program that doesn't return still has to exit
    end_block_after_statements(ir::leave{ int64_t{0} });

    remove_unreachable_blocks();
    return { .functions = { std::move(m_function) } };
}

void ir_generator::generate_statement(const Node::Stmt& statement)
{
    m_line = statement.line;
    std::visit(overloaded{
        [this](const Node::Statement::Return* node) {
            end_block(ir::leave{ generate_expr(*node->returnExpr) });
            // Anything after a return can't run, but may still have mistakes to report
            continue_in(create_block("unreachable"));
        },
        [this](const Node::Statement::Variable* node) { generate_variable(*node); },
        [this](const Node::Statement::Assign* node) { generate_assign(*node); },
        [this](const Node::Statement::If* node) { generate_if(*node); },
        [this](const Node::Statement::While* node) { generate_while(*node); },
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
        // Changing the variable later may be fine once this is fixed, so don't report that too
        existing->can_change = existing->can_change || statement.can_change;
        return;
    }

    // The variable only exists after its expression, so "def x = x;" uses an outer x
    const auto initial = generate_expr(*statement.expr);
    const ir::slot_id slot{ m_function.slots.size() };
    m_function.slots.push_back({ .name = name, .kind = ir::type::integer });
    m_variables.push_back({ .name = name, .slot = slot, .can_change = statement.can_change });
    add(ir::store{ .to = slot, .from = initial });
}

void ir_generator::generate_assign(const Node::Statement::Assign& statement)
{
    const std::string name = statement.identifier.value().value();
    const variable* found = find_variable(name);
    if (found == nullptr)
    {
        m_error_handler << make_error(statement.identifier, "Undeclared variable ", name, ".");
        return;
    }
    if (!found->can_change)
    {
        m_error_handler << make_error(statement.identifier, "Can't change ", name, ", because it was made with def. Use mut instead if it should change.");
        return;
    }
    const auto slot = found->slot;
    add(ir::store{ .to = slot, .from = generate_expr(*statement.assignExpr) });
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
    end_block(ir::branch{ .condition = generate_expr(condition), .if_true = then_block, .if_false = else_block });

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
    end_block(ir::branch{ .condition = generate_expr(*statement.expr), .if_true = body, .if_false = done });

    continue_in(body);
    generate_scope(*statement.scope);
    m_line = line; // a debugger shows the condition again after the last statement inside
    end_block(ir::jump{ loop });

    continue_in(done);
}

void ir_generator::generate_scope(const Node::Scope& scope)
{
    const auto outer_start = std::exchange(m_scope_start, m_variables.size());
    for (const auto* statement : scope.statements)
    {
        generate_statement(*statement);
    }
    m_variables.resize(m_scope_start);
    m_scope_start = outer_start;
}

ir::operand ir_generator::generate_expr(const Node::Expr& expr)
{
    using ir::operation;
    return std::visit(overloaded{
        [this](const Node::Term* node) { return generate_term(*node); },
        [this](const Node::BinExpr* node) {
            return std::visit(overloaded{
                [this](const Node::BinaryExpr::Add* op) { return generate_operation(operation::add, *op->lhs, *op->rhs); },
                [this](const Node::BinaryExpr::Minus* op) { return generate_operation(operation::subtract, *op->lhs, *op->rhs); },
                [this](const Node::BinaryExpr::Multiply* op) { return generate_operation(operation::multiply, *op->lhs, *op->rhs); },
                [this](const Node::BinaryExpr::Divide* op) { return generate_operation(operation::divide, *op->lhs, *op->rhs); }
            }, *node);
        },
        [this](const Node::RelExpr* node) {
            return std::visit(overloaded{
                [this](const Node::RelationalExpr::LessThan* op) { return generate_operation(operation::less, *op->lhs, *op->rhs); },
                [this](const Node::RelationalExpr::GreaterThan* op) { return generate_operation(operation::greater, *op->lhs, *op->rhs); },
                [this](const Node::RelationalExpr::LessThanEqual* op) { return generate_operation(operation::less_equal, *op->lhs, *op->rhs); },
                [this](const Node::RelationalExpr::GreaterThanEqual* op) { return generate_operation(operation::greater_equal, *op->lhs, *op->rhs); }
            }, *node);
        },
        [this](const Node::EqlExpr* node) {
            return std::visit(overloaded{
                [this](const Node::EqualityExpr::Equal* op) { return generate_operation(operation::equal, *op->lhs, *op->rhs); },
                [this](const Node::EqualityExpr::NotEqual* op) { return generate_operation(operation::not_equal, *op->lhs, *op->rhs); }
            }, *node);
        }
    }, expr.expr);
}

ir::operand ir_generator::generate_term(const Node::Term& term)
{
    return std::visit(overloaded{
        [](const Node::IntLiteral* node) -> ir::operand {
            // The parser has already checked that the number fits
            const std::string digits = node->intLit.value().value();
            int64_t number = 0;
            std::from_chars(digits.data(), digits.data() + digits.size(), number);
            return number;
        },
        [this](const Node::Identifier* node) -> ir::operand {
            const std::string name = node->identifier.value().value();
            const variable* found = find_variable(name);
            if (found == nullptr)
            {
                m_error_handler << make_error(node->identifier, "Undeclared variable ", name, ".");
                return int64_t{0};
            }
            const auto result = create_value();
            add(ir::load{ .result = result, .from = found->slot });
            return result;
        },
        [this](const Node::TermParen* node) -> ir::operand { return generate_expr(*node->expr); }
    }, term);
}

ir::operand ir_generator::generate_operation(ir::operation op, const Node::Expr& lhs, const Node::Expr& rhs)
{
    const auto left = generate_expr(lhs);
    const auto right = generate_expr(rhs);
    const auto result = create_value();
    add(ir::binary{ .result = result, .op = op, .lhs = left, .rhs = right });
    return result;
}

const ir_generator::variable* ir_generator::find_variable(const std::string& name) const
{
    // Search from the newest variable so that inner scopes hide outer ones
    const auto found = std::find_if(
        m_variables.rbegin(), m_variables.rend(),
        [&name](const variable& existing) { return existing.name == name; });
    return found == m_variables.rend() ? nullptr : &*found;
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

ir::value_id ir_generator::create_value()
{
    m_function.values.push_back(ir::type::integer);
    return { m_function.values.size() - 1 };
}

void ir_generator::remove_unreachable_blocks()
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

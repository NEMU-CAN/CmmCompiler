#include "ir_visitor.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>

namespace cmm::ir {

Value* IRVisitor::convert(Value* v, Type* target, const ASTNode& node) {
    auto* source = v->get_type();
    if (source == target) return v;
    if (target != i32_ && target != f32_) error(node, "expected " + target->print());
    if (auto* n = dynamic_cast<ConstantInt*>(v)) {
        if (target == f32_) return ConstantFloat::get(static_cast<float>(n->get_value()), &module_);
        return ConstantInt::get(n->get_value(), &module_);
    }
    if (auto* f = dynamic_cast<ConstantFloat*>(v)) {
        double n = std::trunc(static_cast<double>(f->get_value()));
        if (!(n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max()))
            error(node, "constant outside int range");
        return ConstantInt::get(static_cast<int>(n), &module_);
    }
    if (source == module_.get_int1_type()) {
        v = builder_.create_zext(v, i32_);
        if (target == i32_) return v;
        source = i32_;
    }
    if (source == i32_ && target == f32_) return builder_.create_cast(Instruction::sitofp, v, target);
    if (source == f32_ && target == i32_) return builder_.create_cast(Instruction::fptosi, v, target);
    error(node, "cannot convert " + source->print() + " to " + target->print());
}

Value* IRVisitor::truth(Value* v, const ASTNode& node, bool negate) {
    if (auto* n = dynamic_cast<ConstantInt*>(v)) return ConstantInt::get((n->get_value() != 0) != negate, &module_);
    if (auto* f = dynamic_cast<ConstantFloat*>(v)) return ConstantInt::get((f->get_value() != 0) != negate, &module_);
    if (v->get_type() == module_.get_int1_type() && !negate) return v;
    if (v->get_type() != i32_ && v->get_type() != f32_) error(node, "expected a number");
    return CmpInst::create_cmp(negate ? CmpInst::EQ : CmpInst::NE, v, zero(v->get_type()),
                               builder_.get_insert_block(), &module_);
}

Constant* IRVisitor::fold(const ASTNode& op, Constant* left, Constant* right) {
    char sign = op.getText()[0];
    if (left->get_type() == f32_) {
        float a = static_cast<ConstantFloat*>(left)->get_value();
        float b = static_cast<ConstantFloat*>(right)->get_value();
        switch (sign) {
            case '+': return ConstantFloat::get(a + b, &module_);
            case '-': return ConstantFloat::get(a - b, &module_);
            case '*': return ConstantFloat::get(a * b, &module_);
            default:  return ConstantFloat::get(a / b, &module_);
        }
    }
    long long a = static_cast<ConstantInt*>(left)->get_value();
    long long b = static_cast<ConstantInt*>(right)->get_value();
    if ((sign == '/' || sign == '%') && b == 0) error(op, "division by zero in constant expression");
    long long result;
    switch (sign) {
        case '+': result = a + b; break;
        case '-': result = a - b; break;
        case '*': result = a * b; break;
        case '/': result = a / b; break;
        default:  result = a % b; break;
    }
    if (result < std::numeric_limits<int>::min() || result > std::numeric_limits<int>::max())
        error(op, "constant outside int range");
    return ConstantInt::get(static_cast<int>(result), &module_);
}

Value* IRVisitor::binary(const ASTNode& op, Value* left, Value* right, bool constant) {
    const auto sign = op.getText();
    const bool floating = left->get_type() == f32_ || right->get_type() == f32_;
    auto* ty = floating ? f32_ : i32_;
    left = convert(left, ty, op);
    right = convert(right, ty, op);
    if (sign == "%" && floating) error(op, "'%' requires integer operands");
    if (constant) return fold(op, static_cast<Constant*>(left), static_cast<Constant*>(right));

    Instruction::OpID code;
    if (sign == "+") code = floating ? Instruction::fadd : Instruction::add;
    else if (sign == "-") code = floating ? Instruction::fsub : Instruction::sub;
    else if (sign == "*") code = floating ? Instruction::fmul : Instruction::mul;
    else if (sign == "/") code = floating ? Instruction::fdiv : Instruction::sdiv;
    else if (sign == "%") code = Instruction::mod;
    else {
        static const std::map<std::string, CmpInst::CmpOp> comparisons = {
            {"==", CmpInst::EQ}, {"!=", CmpInst::NE}, {"<", CmpInst::LT},
            {"<=", CmpInst::LE}, {">", CmpInst::GT}, {">=", CmpInst::GE}
        };
        return CmpInst::create_cmp(comparisons.at(sign), left, right, builder_.get_insert_block(), &module_);
    }
    return builder_.create_binary(code, left, right);
}

Value* IRVisitor::visitExpr(const ASTNode& node, bool constant) {
    const auto& first = node.child(0);
    if (node.type == "number") {
        if (first.type == "floatConst") {
            float n = std::strtof(first.text.c_str(), nullptr);
            if (!std::isfinite(n)) error(first, "literal outside float range");
            return ConstantFloat::get(n, &module_);
        }
        int n;
        if (std::from_chars(first.text.data(), first.text.data() + first.text.size(), n).ec != std::errc{})
            error(first, "literal outside int range");
        return ConstantInt::get(n, &module_);
    }
    if (node.type == "lVal") {
        auto* v = lookup(first);
        if (dynamic_cast<Constant*>(v)) return v;
        if (constant) error(first, "'" + first.text + "' is not a constant");
        if (!v->get_type()->is_pointer_type()) error(first, "'" + first.text + "' is not a variable");
        return builder_.create_load(v);
    }
    if (first.type == "Ident") {
        if (constant) error(first, "function call in constant expression");
        return visitCall(node);
    }
    if (first.type == "(") return visitExpr(node.child(1), constant);
    if (node.children.size() == 1) return visitExpr(first, constant);
    if (first.type == "unaryOp") {
        auto* v = visitExpr(node.child(1), constant);
        if (first.getText() == "!") return convert(truth(v, first, true), i32_, first);
        if (v->get_type() != f32_) v = convert(v, i32_, first);
        if (first.getText() == "+") return v;
        // -0.0 - x 在 x 为 +0.0 时也保留一元负号。
        if (v->get_type() == f32_) return binary(first, ConstantFloat::get(-0.0f, &module_), v, constant);
        return binary(first, zero(i32_), v, constant);
    }
    auto* left = visitExpr(first, constant);
    auto* right = visitExpr(node.child(2), constant);
    return binary(node.child(1), left, right, constant);
}

}  // namespace cmm::ir

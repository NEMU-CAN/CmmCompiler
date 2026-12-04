#include "ir_visitor.h"

#include <stdexcept>

namespace cmm::ir {

void IRVisitor::error(const ASTNode& node, const std::string& message) {
    throw std::runtime_error("Line " + std::to_string(node.line) + ", Col " +
                             std::to_string(node.col) + ": " + message);
}

Value*& IRVisitor::declare(const ASTNode& id) {
    auto [it, inserted] = scopes_.back().emplace(id.text, nullptr);
    if (!inserted) error(id, "redefinition of '" + id.text + "'");
    return it->second;
}

Value* IRVisitor::lookup(const ASTNode& id) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(id.text);
        if (found != it->end()) {
            if (!found->second) error(id, "self-reference in initializer of '" + id.text + "'");
            return found->second;
        }
    }
    error(id, "undeclared name '" + id.text + "'");
}

Type* IRVisitor::type(const ASTNode& node) const {
    const auto& name = node.child(0).text;
    if (name == "int") return i32_;
    if (name == "float") return f32_;
    return void_;
}

std::string IRVisitor::run(const ASTNode& unit) {
    auto builtin = [&](const char* name, Type* result, std::vector<Type*> args) {
        scopes_.front()[name] = Function::create(FunctionType::get(result, args), name, &module_);
    };
    auto* intPtr = module_.get_int32_ptr_type();
    builtin("getint", i32_, {});
    builtin("getch", i32_, {});
    builtin("getfloat", f32_, {});
    builtin("getarray", i32_, {intPtr});
    builtin("putint", void_, {i32_});
    builtin("putch", void_, {i32_});
    builtin("putfloat", void_, {f32_});
    builtin("putarray", void_, {i32_, intPtr});
    builtin("starttime", void_, {});
    builtin("stoptime", void_, {});

    // 先登记签名，使函数体可以调用后面定义的函数。
    for (const auto& top : unit.children) {
        if (top->type != "funcDef") continue;
        const auto& id = top->child(1);
        auto& slot = declare(id);
        std::vector<Type*> params;
        if (auto* list = top->findChild("funcFParams")) {
            for (auto* p : list->findChildren("funcFParam")) params.push_back(type(p->child(0)));
        }
        slot = Function::create(FunctionType::get(type(top->child(0)), params), id.text, &module_);
    }
    for (const auto& top : unit.children) {
        if (top->type == "funcDef") visitFunction(*top);
        else visitDecl(top->child(0));
    }
    return module_.print();
}

Constant* IRVisitor::zero(Type* ty) {
    if (ty == f32_) return ConstantFloat::get(0.0f, &module_);
    return ConstantInt::get(0, &module_);
}

void IRVisitor::visitDecl(const ASTNode& decl) {
    const bool isConst = decl.type == "constDecl";
    const bool global = scopes_.size() == 1;
    auto* ty = type(*decl.findChild("bType"));
    for (auto* def : decl.findChildren(isConst ? "constDef" : "varDef")) {
        const auto& id = def->child(0);
        auto& slot = declare(id);
        auto* init = def->findChild(isConst ? "constInitVal" : "initVal");
        if (global || isConst) {
            auto* val = init ? convert(visitExpr(*init, true), ty, *init) : zero(ty);
            auto* constant = static_cast<Constant*>(val);
            slot = constant;
            if (global) {
                auto* address = GlobalVariable::create(id.text, &module_, ty, isConst, constant);
                if (!isConst) slot = address;
            }
        } else {
            slot = builder_.create_alloca(ty);
            if (init) builder_.create_store(convert(visitExpr(*init), ty, *init), slot);
        }
    }
}

void IRVisitor::visitFunction(const ASTNode& fn) {
    function_ = static_cast<Function*>(lookup(fn.child(1)));
    builder_.set_insert_point(BasicBlock::create(&module_, "entry", function_));
    scopes_.emplace_back();
    if (auto* list = fn.findChild("funcFParams")) {
        auto arg = function_->arg_begin();
        for (auto* param : list->findChildren("funcFParam")) {
            auto& slot = declare(param->child(1));
            slot = builder_.create_alloca((*arg)->get_type());
            builder_.create_store(*arg++, slot);
        }
    }
    visitBlock(*fn.findChild("block"));  // 形参和函数体最外层属于同一作用域。
    if (!builder_.get_insert_block()->get_terminator()) {
        if (function_->get_return_type() == void_) builder_.create_void_ret();
        else builder_.create_ret(zero(i32_));
    }
    scopes_.pop_back();
}

void IRVisitor::visitBlock(const ASTNode& block) {
    for (auto* item : block.findChildren("blockItem")) {
        // return 后的代码不再执行，但仍要检查其中的名字和类型。
        if (builder_.get_insert_block()->get_terminator()) builder_.set_insert_point(newBlock());
        const auto& node = item->child(0);
        if (node.type == "decl") visitDecl(node.child(0));
        else visitStmt(node);
    }
}

void IRVisitor::visitStmt(const ASTNode& stmt) {
    const auto& first = stmt.child(0);
    if (first.type == "if") {
        visitIf(stmt);
    } else if (first.type == "block") {
        scopes_.emplace_back();
        visitBlock(first);
        scopes_.pop_back();
    } else if (first.type == "return") {
        auto* exp = stmt.findChild("exp");
        auto* result = function_->get_return_type();
        if (result == void_) {
            if (exp) error(first, "void function cannot return a value");
            builder_.create_void_ret();
        } else {
            if (!exp) error(first, "int function must return a value");
            builder_.create_ret(convert(visitExpr(*exp), result, *exp));
        }
    } else if (first.type == "lVal") {
        auto* addr = lookup(first.child(0));
        if (!addr->get_type()->is_pointer_type()) error(first, "cannot assign to '" + first.getText() + "'");
        auto* val = convert(visitExpr(stmt.child(2)), addr->get_type()->get_pointer_element_type(), first);
        builder_.create_store(val, addr);
    } else if (first.type == "exp") {
        visitExpr(first);
    }
}

Value* IRVisitor::visitCall(const ASTNode& node) {
    const auto& id = node.child(0);
    auto* callee = dynamic_cast<Function*>(lookup(id));
    if (!callee) error(id, "'" + id.text + "' is not a function");
    std::vector<const ASTNode*> params;
    if (auto* list = node.findChild("funcRParams")) params = list->findChildren("funcRParam");
    if (params.size() != callee->get_num_of_args()) error(id, "wrong number of arguments to '" + id.text + "'");
    std::vector<Value*> args;
    for (size_t i = 0; i < params.size(); ++i) {
        args.push_back(convert(visitExpr(*params[i]), callee->get_function_type()->get_param_type(i), *params[i]));
    }
    return builder_.create_call(callee, args);
}

}  // namespace cmm::ir

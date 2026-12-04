#pragma once

#include "AST.h"
#include "Module.h"
#include "IRbuilder.h"
#include <unordered_map>

namespace cmm::ir {

class IRVisitor {
public:
    std::string run(const ASTNode& unit);

private:
    Module module_{"C--"};
    IRBuilder builder_{nullptr, &module_};
    Type* i32_ = module_.get_int32_type();
    Type* f32_ = module_.get_float_type();
    Type* void_ = module_.get_void_type();
    Function* function_ = nullptr;
    std::vector<std::unordered_map<std::string, Value*>> scopes_{1};

    [[noreturn]] static void error(const ASTNode& node, const std::string& message);
    Value*& declare(const ASTNode& id);
    Value* lookup(const ASTNode& id) const;
    Type* type(const ASTNode& node) const;
    void visitDecl(const ASTNode& decl);
    void visitFunction(const ASTNode& fn);
    void visitBlock(const ASTNode& block);
    void visitStmt(const ASTNode& stmt);
    Value* visitExpr(const ASTNode& node, bool constant = false);
    Value* visitCall(const ASTNode& node);
    Value* convert(Value* value, Type* target, const ASTNode& node);
    Value* binary(const ASTNode& op, Value* left, Value* right, bool constant);
    Constant* fold(const ASTNode& op, Constant* left, Constant* right);
    Constant* zero(Type* type);
    Value* truth(Value* value, const ASTNode& node, bool negate = false);

    BasicBlock* newBlock();
    void branch(const ASTNode& cond, BasicBlock* yes, BasicBlock* no);
    void visitIf(const ASTNode& stmt);
};

}  // namespace cmm::ir

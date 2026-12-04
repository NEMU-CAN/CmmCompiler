#include "ir_visitor.h"

namespace cmm::ir {

BasicBlock* IRVisitor::newBlock() {
    return BasicBlock::create(&module_, "", function_);
}

void IRVisitor::branch(const ASTNode& cond, BasicBlock* yes, BasicBlock* no) {
    const auto& first = cond.child(0);
    if (cond.children.size() == 1 && !first.isTerminal()) {
        branch(first, yes, no);
    } else if (first.type == "(") {
        branch(cond.child(1), yes, no);
    } else if (first.type == "unaryOp" && first.getText() == "!") {
        branch(cond.child(1), no, yes);
    } else if (cond.type == "lOrExp" || cond.type == "lAndExp") {
        auto* rhs = newBlock();
        if (cond.type == "lAndExp") branch(first, rhs, no);
        else branch(first, yes, rhs);
        builder_.set_insert_point(rhs);
        branch(cond.child(2), yes, no);
    } else {
        builder_.create_cond_br(truth(visitExpr(cond), cond), yes, no);
    }
}

void IRVisitor::visitIf(const ASTNode& stmt) {
    auto* yes = newBlock();
    auto* no = newBlock();
    branch(stmt.child(2), yes, no);
    builder_.set_insert_point(yes);
    visitStmt(stmt.child(4));
    auto* thenEnd = builder_.get_insert_block();

    if (stmt.children.size() == 5) {  // 没有 else，假出口就是后继块。
        if (!thenEnd->get_terminator()) builder_.create_br(no);
        builder_.set_insert_point(no);
        return;
    }
    builder_.set_insert_point(no);
    visitStmt(stmt.child(6));
    auto* elseEnd = builder_.get_insert_block();
    if (thenEnd->get_terminator() && elseEnd->get_terminator()) return;

    auto* end = newBlock();
    if (!elseEnd->get_terminator()) builder_.create_br(end);
    if (!thenEnd->get_terminator()) {
        builder_.set_insert_point(thenEnd);
        builder_.create_br(end);
    }
    builder_.set_insert_point(end);
}

}  // namespace cmm::ir

#include "ir_visitor.h"

namespace cmm::ir {

BasicBlock* IRVisitor::newBlock() {
    return BasicBlock::create(&module_, "", function_);
}

void IRVisitor::branch(const ASTNode& cond, BasicBlock* yes, BasicBlock* no) {
    if (cond.type == "cond" || cond.type == "lOrExp" || cond.type == "lAndExp") {
        if (cond.children.size() == 1) {
            branch(cond.child(0), yes, no);
        } else {
            auto* rhs = newBlock();
            if (cond.type == "lAndExp") branch(cond.child(0), rhs, no);
            else branch(cond.child(0), yes, rhs);
            builder_.set_insert_point(rhs);
            branch(cond.child(2), yes, no);
        }
        return;
    }
    builder_.create_cond_br(truth(visitExpr(cond), cond), yes, no);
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

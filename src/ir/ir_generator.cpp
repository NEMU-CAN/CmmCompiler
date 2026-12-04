#include "IRGenerator.h"
#include "ir_visitor.h"
#include <stdexcept>

namespace cmm {

IRResult IRGenerator::generate(const ASTNode* root) {
    if (!root || root->type != "Program" || !root->findChild("compUnit")) {
        return {false, {}, {"expected a Program syntax tree"}};
    }
    try {
        ir::IRVisitor visitor;
        return {true, visitor.run(*root->findChild("compUnit")), {}};
    } catch (const std::runtime_error& err) {
        return {false, {}, {err.what()}};
    }
}

bool IRGenerator::emitToStream(const ASTNode* root, std::ostream& os, std::vector<std::string>* errorsOut) {
    IRResult res = generate(root);
    if (errorsOut) {
        *errorsOut = res.errors;
    }
    if (!res.success) {
        return false;
    }
    os << res.irText;
    return true;
}

}  // namespace cmm

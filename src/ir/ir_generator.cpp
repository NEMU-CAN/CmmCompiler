#include "IRGenerator.h"
#include "ir_visitor.h"
#include <stdexcept>

namespace cmm {

IRResult IRGenerator::generate(const ASTNode& program) {
    try {
        ir::IRVisitor visitor;
        return {true, visitor.run(program.child(0)), {}};
    } catch (const std::runtime_error& err) {
        return {false, {}, err.what()};
    }
}

}  // namespace cmm

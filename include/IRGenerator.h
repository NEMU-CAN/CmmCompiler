#pragma once

#include "AST.h"

#include <string>

namespace cmm {

struct IRResult {
    bool success = false;
    std::string irText;                // 生成的人类可读 LLVM IR (.ll)
    std::string error;                 // 第一个语义错误，含行列号
};

class IRGenerator {
public:
    // 遍历 AST 并调用 third_party/compiler_ir 生成 .ll 中间代码
    IRResult generate(const ASTNode& program);
};

}  // namespace cmm

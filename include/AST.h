#pragma once

#include "Token.h"

#include <ostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace cmm {

// 归约生成的树保留标点，列表元素按源码顺序存放。
struct ASTNode {
    std::string type;       // 文法符号名（非终结符或归一化终结符）
    std::string text;       // 终结符归一化文本（非终结符留空）
    int line = 0;           // 源码行号（1-based，用于语义报错定位）
    int col = 0;            // 源码列号（1-based）
    bool terminal = false;  // 显式区分终结符与空非终结符
    std::vector<std::unique_ptr<ASTNode>> children;

    ASTNode(std::string nodeType, std::string nodeText = "", int ln = 0, int cl = 0, bool isTerm = false)
        : type(std::move(nodeType)),
          text(std::move(nodeText)),
          line(ln),
          col(cl),
          terminal(isTerm) {}

    static std::unique_ptr<ASTNode> makeNode(std::string nodeType) {
        return std::make_unique<ASTNode>(std::move(nodeType));
    }

    static std::unique_ptr<ASTNode> makeTerminal(const Token& tok) {
        return std::make_unique<ASTNode>(tok.symbol, tok.normalizedText(), tok.line, tok.col, true);
    }

    bool isTerminal() const { return terminal; }

    const ASTNode& child(std::size_t index) const { return *children[index]; }

    // 兼容任务书伪代码中的 ctx->getText()
    std::string getText() const {
        if (terminal) return text;
        std::string merged;
        for (const auto& ch : children) merged += ch->getText();
        return merged;
    }

    void addChild(std::unique_ptr<ASTNode> child) {
        if (line == 0) {
            line = child->line;
            col = child->col;
        }
        children.push_back(std::move(child));
    }

    const ASTNode* findChild(const std::string& childType) const {
        for (const auto& ch : children) {
            if (ch->type == childType) return ch.get();
        }
        return nullptr;
    }

    std::vector<const ASTNode*> findChildren(const std::string& childType) const {
        std::vector<const ASTNode*> result;
        for (const auto& ch : children) {
            if (ch->type == childType) result.push_back(ch.get());
        }
        return result;
    }

    bool hasChild(const std::string& childType) const {
        return findChild(childType) != nullptr;
    }

    // 调试打印整棵 AST
    void dump(std::ostream& os, int indent = 0) const {
        for (int i = 0; i < indent; ++i) os << "  ";
        os << type;
        if (!text.empty()) os << " (" << text << ")";
        if (line > 0) os << " [L" << line << ":" << col << "]";
        os << "\n";
        for (const auto& ch : children) ch->dump(os, indent + 1);
    }
};

}  // namespace cmm

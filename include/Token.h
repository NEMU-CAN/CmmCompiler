#pragma once

#include <string>

namespace cmm {

enum class TokenCategory {
    KW,     // 关键字（大小写不敏感）
    OP,     // 运算符
    SE,     // 界符
    IDN,    // 标识符
    INT,    // 整数字面量
    FLOAT,  // 浮点数字面量
    END,    // 输入结束符 EOF（供语法分析器查 SLR 表使用）
    ERROR   // 词法错误（不进入正常语法流，仅记录与输出）
};

inline std::string categoryToString(TokenCategory cat) {
    switch (cat) {
        case TokenCategory::KW:    return "KW";
        case TokenCategory::OP:    return "OP";
        case TokenCategory::SE:    return "SE";
        case TokenCategory::IDN:   return "IDN";
        case TokenCategory::INT:   return "INT";
        case TokenCategory::FLOAT: return "FLOAT";
        case TokenCategory::END:   return "EOF";
        case TokenCategory::ERROR: return "ERROR";
    }
    return "UNKNOWN";
}

// 成员 1 -> 成员 2 的核心数据契约
struct Token {
    std::string lexeme;     // 源码原始词素，如 "VoID"、"MaIn"、"3.14"、"_X1"
    std::string symbol;     // 查 SLR 表用的终结符名；main 按 Ident 查表
    TokenCategory category = TokenCategory::ERROR;
    std::string attr;       // 输出属性：KW/OP/SE 为编号字符串（如 "1"），IDN/INT/FLOAT 为原文，ERROR 为 "line,col"
    int line = 1;           // 1-based 行号
    int col = 1;            // 1-based 列号

    std::string normalizedText() const {
        if (category != TokenCategory::KW) return lexeme;
        return symbol == "Ident" ? "main" : symbol;
    }

    // 移进时保留关键字原文；标识符和数值显示终结符名。
    std::string stackDisplay() const {
        if (symbol == "Ident" || symbol == "IntConst" || symbol == "floatConst") {
            return symbol;
        }
        return lexeme;
    }

    // 按大作业规定格式格式化单行输出：[词素]\t<[种别],[内容]>
    std::string formatLine() const {
        return lexeme + "\t<" + categoryToString(category) + "," + attr + ">";
    }
};

// 词法阶段收集的标识符符号表项
struct LexSymbolEntry {
    int id = 0;
    std::string name;
    int firstLine = 1;
    int firstCol = 1;
    int count = 0;
};

}  // namespace cmm

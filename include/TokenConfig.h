#pragma once

#include <string>
#include <unordered_map>

namespace cmm {

inline const std::unordered_map<std::string, int> keywords = {
    {"int", 1}, {"void", 2}, {"return", 3}, {"const", 4},
    {"main", 5}, {"float", 6}, {"if", 7}, {"else", 8}
};

// 任务书未给单目 ! 编号，取界符之后的第一个空号。
inline int symbolCode(const std::string& symbol) {
    static const std::unordered_map<std::string, int> codes = {
        {"+", 6}, {"-", 7}, {"*", 8}, {"/", 9}, {"%", 10}, {"=", 11},
        {">", 12}, {"<", 13}, {"==", 14}, {"<=", 15}, {">=", 16}, {"!=", 17},
        {"&&", 18}, {"||", 19}, {"(", 20}, {")", 21}, {"{", 22}, {"}", 23},
        {";", 24}, {",", 25}, {"!", 26}
    };
#if defined(CMM_USE_LAB3_CODES) && CMM_USE_LAB3_CODES
    return codes.at(symbol) + 3;
#else
    return codes.at(symbol);
#endif
}

}  // namespace cmm

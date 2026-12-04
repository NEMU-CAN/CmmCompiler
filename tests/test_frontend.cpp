#include "Lexer.h"
#include "Parser.h"

#include <cassert>
#include <iostream>
#include <sstream>

int main() {
    cmm::Lexer lexer;
    auto lex = lexer.tokenize("VoID MaIn() {\r\n@ InT _X1 = !0; FLOAT Pi = 3.14; }");
    assert(lex.errors.size() == 1 && lex.rawTokens[5].formatLine() == "@\t<ERROR,2,1>");
    assert(lex.parserTokens.back().symbol == "EOF");
    assert(lex.symbols.size() == 2 && lex.symbols[0].name == "_X1" && lex.symbols[1].name == "Pi");
    assert(lex.symbols[0].firstLine == 2 && lex.symbols[0].firstCol == 7);

    cmm::Parser parser;
    std::ostringstream trace, rules;
    auto parsed = parser.parse(lex.parserTokens, &trace, &rules);
    assert(parsed.success && parsed.root->type == "Program");
    const auto& fn = parsed.root->child(0).child(0);
    assert(fn.type == "funcDef" && fn.child(0).type == "funcType" && fn.child(0).getText() == "void");
    assert(fn.child(1).type == "Ident" && fn.child(1).text == "main");
    assert(fn.findChild("block")->findChildren("blockItem").size() == 2);
    assert(trace.str().find("\tVoID#VoID\tmove\n") != std::string::npos);
    assert(trace.str().find("\tProgram#EOF\taccept\n") != std::string::npos);
    assert(rules.str().find("\tprimaryExp -> number\n") != std::string::npos);

    auto nested = parser.parse(lexer.tokenize(
        "int f(int x, float y){if(x) if(y) return f(x,y); else return (x);}"
    ).parserTokens);
    assert(nested.success);
    const auto& f = nested.root->child(0).child(0);
    assert(f.findChild("funcFParams")->findChildren("funcFParam").size() == 2);
    const auto* outer = f.findChild("block")->findChild("blockItem")->findChild("stmt");
    assert(!outer->hasChild("else") && outer->findChild("stmt")->hasChild("else"));

    auto empty = parser.parse(lexer.tokenize("").parserTokens);
    assert(empty.success && empty.root->child(0).children.empty() && !empty.root->child(0).isTerminal());
    std::cout << "Lexer and parser checks passed\n";
}

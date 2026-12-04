# 模块接口与分工

| 成员 | 分工 | 主要文件 |
| --- | --- | --- |
| 张兆丰（组长，成员 1） | 自动机、词法符号表、公共接口、命令行与构建 | `src/lexer/`、`include/`、`src/main.cpp` |
| 徐靖祎（成员 2） | 文法、FIRST/FOLLOW、SLR 表、归约与建树 | `src/parser/`、`docs/slr_table.txt` |
| 殷懿芯（成员 3） | 作用域、声明、函数、算术与课程中端调用 | `src/ir/ir_basic.cpp`、`src/ir/ir_expr.cpp` |
| 于士博（成员 4） | 分支、短路、浮点处理与 IR 验证 | `src/ir/ir_ctrl.cpp`、`src/ir/ir_expr.cpp`、`tests/` |

## 词法 → 语法

`Lexer::tokenize` 返回 `LexResult`。`rawTokens` 用于输出，含错误记号；`parserTokens` 不含错误记号，末尾有一个 `EOF`。`symbols` 按首次出现顺序记录普通标识符，`errors` 保存非法字符的位置。扫描不改变源词素：`VoID` 输出为 `VoID\t<KW,2>`，查表用 `void`；`MaIn` 输出为关键字，查表用 `Ident`，树中拼写为 `main`。其余标识符保留大小写。

## 语法 → 语法树

`Parser::parse(tokens, traceOut, rulesOut)` 返回 `ParseResult`。成功时 `root` 持有 `Program`，失败时给出出错记号的行、列及该状态的期望符号。两个可选输出流分别记录三列分析动作和实际归约。后者列出附录规则号、BNF 编号和产生式；`--dump-slr` 可查每个 `rN` 的含义。

每个 `ASTNode` 保存文法符号名、行列号和有序的子节点；叶子还保存词素。`getText()` 连接子树的词素，`findChild` 和 `findChildren` 只查直接孩子。空的非终结符不是叶子记号。常用结构如下：

| 节点 | 子节点（按源码顺序） |
| --- | --- |
| `Program`、`compUnit` | 前者只有 `compUnit`；后者含零或多个 `decl`、`funcDef`，不含 `EOF` |
| `varDecl`、`constDecl` | 类型、定义列表和标点；常量声明在类型前有 `const` |
| `funcDef` | `funcType Ident ( [funcFParams] ) block`；无参时省略列表 |
| `block` | `{`、零或多个 `blockItem`、`}` |
| `stmt` | 赋值、表达式或空语句、块、`if` 或 `return`，看第一个子节点即可区分 |
| `primaryExp` | `( exp )`、`lVal` 或 `number`；括号内不能是 `cond` |
| 二元表达式 | 单孩子，或 `左子树 运算符 右子树`；运算层级见附录 1 |

`topItems`、`blockItems` 等展开 EBNF 的辅助节点不会出现在最终树中。形参、实参列表保留逗号，用 `findChildren("funcFParam")` 等接口取列表元素。

## 语法树 → LLVM IR

`IRGenerator::generate(const ASTNode& program)` 接受成功解析的根节点，返回 `IRResult`。成功时 `irText` 是 `Module::print()` 的结果；失败时 `error` 是首个语义错误，不输出半个模块。表达式访问返回中端 `Value*`；声明登记 `Value*`，条件访问接收真假 `BasicBlock*`。编译和测试命令见 [README](README.md)，库接口及其改动见[中端说明](third_party/compiler_ir/README.md)。

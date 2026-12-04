# 2026 秋季编译原理大作业：C-- 编译器前端开发报告（全组合稿）

> 本报告由小组成员 1～4 共同完成并汇总，严格按照《2026 秋季编译原理大作业》任务书要求编写。全项目使用 **C++17** 纯手写核心算法，**未使用 Lex/Flex、Yacc/Bison 或 ANTLR 等自动生成工具**，严格采用任务书附录 1 给出的 C-- 文法。

---

## 一、项目概述与团队分工

### 1.1 整体编译架构

本编译器前端采用清晰的三段式流水线设计，输入单文件 C-- 源码（`.sy`），可按命令行参数分阶段输出规定格式的词法单词序列、SLR 语法归约序列、抽象语法树（AST）以及人类可读的 LLVM IR（`.ll`）：

```text
C-- 源代码 (.sy)
   │
   ▼  [阶段 1：词法分析器]  Lexer::tokenize()        (src/lexer/)
LexResult { rawTokens, parserTokens, symbols, errors }
   │
   ▼  [阶段 2：SLR 语法分析器]  Parser::parse()      (src/parser/)
ParseResult { success, ASTNode* root, errors } + 归约序列 + SLR 表
   │
   ▼  [阶段 3：中间代码生成器]  IRGenerator::generate() (src/ir/)
IRResult { success, LLVM IR (.ll), errors }
```

### 1.2 小组分工与模块归属

| 成员 | 姓名 | GitHub 账号 | 负责模块与目录 | 核心交付物 |
| :--- | :--- | :--- | :--- | :--- |
| **成员 1** | **张兆丰** | `NEMU-CAN` | `include/`、`src/lexer/`、`src/main.cpp`、构建脚本、`tests/verify_lexer.py`、`tests/test_contracts.cpp` | 项目架构与共享接口契约、手写 NFA→DFA→最小化 DFA 词法分析器、符号表、自动化测试与跨模块联调修复（PR #4） |
| **成员 2** | **徐靖祎** | `Nonnnnnnne` | `src/parser/`（`grammar.cpp`、`slr.h`、`slr.cpp`、`parser.cpp`） | 附录 1 纯 BNF 展开（80 条）、FIRST/FOLLOW 计算、132 状态 LR(0) 项目集族、SLR(1) 分析表生成、归约输出与 AST 建树（PR #3） |
| **成员 3** | **殷懿芯** | `NoviaMiller` | `src/ir/ir_basic.cpp`、`src/ir/ir_visitor.h`、`tests/member3_ir_smoke.cpp` | 多层作用域符号表、SysY 运行时声明、变量/常量/函数与传参、赋值、`return`、单目与基础四则运算 Visitor（PR #1） |
| **成员 4** | **于士博** | `hxyyy777` | `src/ir/ir_ctrl.cpp`、`src/ir/ir_basic.cpp`（浮点修复）、`tests/member4_ir_smoke.cpp`、`tests/verify_ir_ctrl.py` | `if`/`if-else` 基本块与剪枝、比较运算、`&&`/`\|\|` 短路求值、浮点四则与精确常量格式化及 `llvm-as` 校验（PR #2、PR #5） |

---

## 二、词法分析器设计与实现（成员 1）

### 2.1 词法规则与核心算法

词法分析器核心位于 `src/lexer/automata.h`、`src/lexer/automata.cpp` 和 `src/lexer/lexer.cpp`，采用 pImpl 模式将自动机对象分配在堆上（避免 Windows 默认 1 MB 栈空间溢出），每次初始化均实时执行完整的三阶段自动机构造，扫描阶段仅驱动最小化 DFA。

#### 1. 基础词法规则集（共 25 条正则规则，覆盖附录 1 全部 32 个终结符）

| 类别 | 正则表达式 | 说明 |
| :--- | :--- | :--- |
| 空白符（忽略） | `[ \t\r\n\v\f]+` | 自动跳过，同步更新行列号 |
| 标识符 / 关键字 | `[a-zA-Z_][a-zA-Z0-9_]*` | 匹配完成后按 ASCII 小写查关键字哈希表（不区分大小写） |
| 浮点数 | `[0-9]+\.[0-9]+` | 严格遵循附录 1 规则 36 |
| 整数 | `[0-9]+` | 遵循附录 1 规则 34 |
| 运算符（15 条） | `+` `-` `*` `/` `%` `=` `>` `<` `==` `<=` `>=` `!=` `&&` `\|\|` `!` | 完整覆盖任务 1 与附录 1 单目 `!` |
| 界符（6 条） | `(` `)` `{` `}` `;` `,` | 6 个界符 |

#### 2. 阶段一：手写正则解析与 Thompson NFA 构造（`buildNFA`）

采用递归下降正则解析器（`parseUnion → parseConcat → parseRepeat → parseAtom`）支持并（`|`）、连接、闭包（`*`/`+`/`?`）、括号与字符类（`[a-z]` 等范围与转义）：
- 为每条规则构造独立 Thompson NFA 片段 `(start, end)`，在终点标记 `accept = r`；
- 通过总起始状态的 ε-转移链并联全部 25 条规则，最终生成 **103 个 NFA 状态**（起始状态为 `0`）。

#### 3. 阶段二：子集构造法 NFA → DFA 确定化（`determinize`）

使用 1024 位位图 `StateSet`（16 个 `uint64_t`）表示 NFA 状态集合，通过 ε-闭包和工作队列展开全部可达子集：

```text
算法 determinize(NFA):
  startSet ← epsilonClosure({ NFA.start })
  DFA.start ← internSubset(startSet)              // 多接受态冲突时取最小规则号
  for i = 0 to DFA.count - 1:
    for c ∈ ASCII(0..127):
      moved ← { s.out[0] | s ∈ DFA.subsets[i], s.is_chars 且 s.chars[c] == 1 }
      nextSet ← epsilonClosure(moved)
      DFA.transitions[i][c] ← internSubset(nextSet)  // 空集映射为显式死状态 dead
```

确定化结果：**31 个 DFA 状态**（起始状态 `0`，死状态 `1`）。

#### 4. 阶段三：带规则标签的分区细化 DFA 最小化（`minimizeDFA`）

由于词法分析器必须区分不同单词种别，初始划分按 `accept[s]` 严格分组（死状态、非接受过渡态、25 类接受态各自独立），随后迭代检查任意两状态在全部 128 个 ASCII 字符下的转移目标是否同属当前等价类，直到划分不再细化：
- 最小化结果：**NFA 103 状态 → DFA 31 状态 → 最小化 DFA 30 状态**（25 个接受态 + 1 个起始态 + 1 个死状态 + 3 个必经中间态 `&`/`|`/`小数点`，已达理论最小状态数）。

#### 5. 阶段四：最长匹配扫描、符号表与错误恢复（`Lexer::tokenize`）

- **最长匹配（Maximal Munch）**：持续沿最小化 DFA 推进直到撞上死状态 `dead`，回退至最后经过的接受态 `lastEnd`（确保 `!=` 优先于 `!`、`3.14` 优先于 `3`、`const1` 优先于 `const`）。
- **关键字与符号表**：匹配 `IDN` 后转小写查 `TokenCodeTable::keywords()`；命中则记为 `KW`（其中 `main`/`MaIn` 词法输出 `<KW,5>`，但语法 `symbol` 归一化为 `"Ident"` 以对齐附录 1 规则 11）；未命中则记为 `IDN` 并写入词法符号表 `LexResult::symbols`（记录 `ID`、`Name`、`FirstLine`、`FirstCol`、`Count`）。
- **错误恢复**：未命中任何接受态时输出 `[字符]\t<ERROR,行,列>` 至 `rawTokens` 并前进 1 字节继续扫描，同时交给语法分析器的 `parserTokens` 自动剔除非法字符并追加唯一 `EOF` 记号。

### 2.2 词法输出格式说明

严格按任务书格式输出：
```text
[待测代码中的单词符号]\t<[单词符号种别],[单词符号内容]>
```
- **种别码配置（`include/TokenConfig.h`）**：默认严格遵循大作业任务书原表（KW `1..8`、OP `6..19`、SE `20..25`，补充的单目 `!` 暂编 `26`，示例：`int\t<KW,1>`、`=\t<OP,11>`、`;\t<SE,24>`、`3.14\t<FLOAT,3.14>`）；支持编译宏 `-DCMM_USE_LAB3_CODES=1` 一键切换为平时实验 3 连续编号表。
- **符号表输出（`--symbols`）**：按 `ID\tName\tFirstLine\tFirstCol\tCount` 格式打印所有用户标识符。
- **自动机导出（`--dump-automata <json>`）**：导出 NFA、DFA 与最小化 DFA 完整状态转移表。

---

## 三、SLR 语法分析器设计与实现（成员 2）

### 3.1 文法纯 BNF 展开与冲突处理

语法分析器核心位于 `src/parser/slr.h`、`src/parser/grammar.cpp`、`src/parser/slr.cpp`、`src/parser/parser.cpp`。首先将附录 1 中含 `*`、`?` 的 EBNF 展开为 **80 条纯 BNF 产生式**（增广起始产生式 `0: Program' -> Program`，共 38 个非终结符、32 个终结符），并针对附录 1 中的两处 SLR(1) 冲突作如下规范消解：

1. **悬空 `else`（移进/归约冲突）**：在状态 `I129` 面临 `else` 时，产生式 `stmt -> if ( cond ) stmt` 的归约与 `else` 移进冲突，按标准最近匹配规则采用**移进优先**，并记录到 `[Resolved conflicts]`。
2. **`'int'` 后接 `Ident`（归约/归约冲突）**：附录 1 中 `varDecl -> bType ...`（`bType -> int`）与 `funcDef -> funcType Ident '(' ...`（`funcType -> int`）的 `FOLLOW` 均含 `Ident`。实现中令 `funcDef` 共享 `bType`（`funcDef -> bType Ident '(' optFParams ')' block | void Ident '(' optFParams ')' block`），归约 `funcDef` 时校验若返回类型为 `float` 则报语法错，并在 AST 中将其子节点 0 统一归一化为 `funcType`。
3. **括号内条件表达式支持**：为支持 `if (!(a != b))` 与 `if ((x >= y && ...) || ...)`，令 `primaryExp -> '(' lOrExp ')'`；若括号内不含比较/逻辑运算符则还原为 `exp`，若含比较/逻辑运算符则包装为 `cond` 并禁止出现在 `exp`/`constExp` 上下文中。

### 3.2 FIRST / FOLLOW、LR(0) 项目集族与 SLR(1) 表构造算法

1. **FIRST 与 FOLLOW 计算（`SlrTable::computeSets`）**：不动点迭代求解全部 38 个非终结符的 `FIRST` 与 `FOLLOW` 集合（`FOLLOW(Program') = { EOF }`）。
2. **LR(0) 项目集规范族构造（`SlrTable::buildStates`）**：以项目 `(rule, dot)` 集合表示状态，从 `closure({(0, 0)})` 出发，按符号分组计算转移核并求闭包去重，共构造出 **132 个 LR(0) 项目集（`I0`～`I131`）**。
3. **SLR(1) 预测分析表构造（`SlrTable::buildTable`）**：
   - 对转移 `I_i --a--> I_j`（`a` 为终结符），填 `ACTION[i][a] = Shift(j)`；
   - 对转移 `I_i --A--> I_j`（`A` 为非终结符），填 `GOTO[i][A] = j`；
   - 对归约项目 `(rule, |rhs|)`：若 `rule == 0` 填 `ACTION[i][EOF] = Accept`；否则对每个 `a ∈ FOLLOW(lhs)` 填 `ACTION[i][a] = Reduce(rule)`。
   - 最终生成 **981 条 ACTION 表项**与 **236 条 GOTO 表项**，除 `I129` 的 `else` 移进优先外零未决冲突。

### 3.3 创建的 SLR 分析表核心摘要（完整 2343 行全表见附件 `docs/slr_table.txt`）

> 完整 SLR 分析表（含全部 80 条产生式、38 个非终结符 FIRST/FOLLOW 集合、132 个 LR(0) 项目集、981 条 ACTION 表项与 236 条 GOTO 表项）已由程序实时导出并保存在仓库 **[docs/slr_table.txt](./slr_table.txt)** 中（可通过 `./build/cmmc.exe --parse --dump-slr docs/slr_table.txt <file.sy>` 随时复现）。

#### 核心非终结符 FIRST / FOLLOW 集合节选

| 非终结符 | FIRST 集合 | FOLLOW 集合 |
| :--- | :--- | :--- |
| `Program` | `EOF, const, float, int, void` | `EOF` |
| `compUnit` | `EOF, const, float, int, void` | `EOF` |
| `decl` | `const, float, int` | `!, (, +, -, ;, EOF, Ident, IntConst, const, float, floatConst, if, int, return, void, {, }` |
| `bType` | `float, int` | `Ident` |
| `varDecl` | `float, int` | 同 `decl` |
| `varDef` | `Ident` | `,, ;` |
| `funcDef` | `float, int, void` | `EOF, const, float, int, void` |
| `block` | `{` | 同 `decl` 并含 `else` |
| `stmt` | `!, (, +, -, ;, Ident, IntConst, floatConst, if, return, {` | `!, (, +, -, ;, Ident, IntConst, const, else, float, floatConst, if, int, return, {, }` |
| `exp` | `!, (, +, -, Ident, IntConst, floatConst` | `), ,, ;` |
| `cond` | `!, (, +, -, Ident, IntConst, floatConst` | `)` |
| `lVal` | `Ident` | `!=, %, &&, ), *, +, ,, -, /, ;, <, <=, =, ==, >, >=, \|\|` |
| `addExp` | `!, (, +, -, Ident, IntConst, floatConst` | `!=, &&, ), +, ,, -, ;, <, <=, ==, >, >=, \|\|` |
| `lOrExp` | `!, (, +, -, Ident, IntConst, floatConst` | `), \|\|` |

#### SLR 分析表结构统计

| 统计项 | 数值 |
| :--- | :--- |
| 增广纯 BNF 产生式数 | 80 条（编号 `0`～`79`） |
| LR(0) 项目集状态数 | 132 个（`I0`～`I131`） |
| ACTION 表有效表项数 | 981 条（`sN` 移进、`rN` 归约、`acc` 接受） |
| GOTO 表有效表项数 | 236 条 |
| 消解的 SLR(1) 冲突 | 1 处（`I129 on else: shift`） |

### 3.4 语法分析输出格式与错误报告

严格遵循任务书规定格式：
```text
[序号]\t[栈顶符号]#[面临输入符号]\t[move|reduction|accept|error]
```
- `move` 行打印 `tok.stackDisplay() + "#" + tok.lexeme`（如 `int#int`、`Ident#main`、`VoID#VoID`）；
- `reduction` 行打印归约后的左部非终结符名 `#` 当前面临的归一化终结符名（如 `bType#Ident`、`varDecl#int`）；
- `accept` 行打印 `Program#EOF\taccept`；
- 遇到非法语法时打印 `error` 行，并输出精确到 `行:列` 的报错信息及当前状态合法的期望终结符列表（例如 `14:9: unexpected '>'; expected ')', '+', ',', '-', ';'`）。

---

## 四、抽象语法树存储遍历与中间代码生成（成员 3 & 成员 4）

### 4.1 抽象语法树（AST）存储结构与遍历算法伪代码

#### 1. 通用多叉树存储结构（`include/AST.h`）

采用基于 `std::unique_ptr` 的通用多叉语法树 `ASTNode`，贴合任务书的 `ctx->children[i]` 与 `ctx->getText()` 访问模式，成员 2 在 SLR 归约时同步自底向上构造（自动展平 `topItems`、`varDefList`、`blockItems` 等 EBNF 辅助列表节点）：

```text
数据结构 ASTNode:
  type     : String                  // 文法符号名（附录 1 的 33 个非终结符或归一化终结符）
  text     : String                  // 终结符归一化文本（关键字转小写，标识符保原样）
  line,col : Integer                 // 源码 1-based 行列号（语义报错定位用）
  terminal : Boolean                 // 显式区分终结符与空非终结符
  children : List<UniquePtr<ASTNode>>// 按产生式顺序保存的子节点列表

  函数 getText():
    if terminal 或 text 非空: return text
    return 依次拼接所有 child.getText()

  函数 findChild(targetType) / findChildren(targetType):
    按 type 线性检索首个或全部匹配子节点
```

#### 2. 语法树递归遍历与中间代码生成伪代码（Visitor 模式）

```text
算法 IRVisitor.run(root):
  清空错误列表、作用域栈 scopes、函数签名表 functions 与 IR 输出缓冲区
  发射 SysY 运行时库声明 (@getint, @getch, @getfloat, @putint, @putch, @putfloat, @putstr)
  scopes.push(全局作用域)，预注册全部运行时函数
  visitProgram(root)
  return IRResult(errors.empty(), irText, errors)

过程 visitCompUnit(ctx):
  // 第一遍：预扫描全部 funcDef 签名注册到 functions 表（支持函数前向调用与重复定义检查）
  for each child in ctx.children where child.type == "funcDef":
    收集返回类型与形参类型表，注册函数签名
  // 第二遍：按顺序发射全局声明与函数定义
  for each child in ctx.children:
    if child.type == "decl":    visitDecl(child)
    if child.type == "funcDef": visitFuncDef(child)

过程 visitFuncDef(ctx):
  发射 "define <retType> @<name>(<params>) {\nentry:\n"
  scopes.push(函数参数作用域)
  for each param in ctx.funcFParams:
    addr ← newTemp()
    emit(addr + " = alloca " + llvmType(param.type))
    emit("store " + param.arg + " -> " + addr)
    declareSymbol(param.name, addr)
  visitBlock(ctx.block)
  if not terminated: emit 默认 ret 指令 (ret void 或 ret i32 0)
  emit("}")
  scopes.pop()

过程 visitBlock(ctx):
  scopes.push(块级作用域)
  for each item in ctx.findChildren("blockItem"):
    if terminated: break                       // 跳过 return 后的不可达死代码
    if item 含 decl: visitDecl(item.decl)
    else:            visitStmt(item.stmt)
  scopes.pop()

过程 visitStmt(ctx):
  switch ctx 的语句类型:
    case "if":     visitIfStmt(ctx)            // 转发至成员 4 控制流模块
    case "return": 若带 exp 则 visitExp(exp) 并发射 ret；置 terminated ← true
    case 赋值语句:  查 scopes 检查已声明且非常量 -> visitExp(exp) -> store 到符号地址
    case "block":  visitBlock(ctx.block)
    case 表达式:    visitExp(ctx.exp)

过程 visitIfStmt(ctx):                         // 成员 4 实现
  visitCond(ctx.cond)
  condBool ← toBool(lastValue, lastType)
  分配唯一标签 thenLabel, elseLabel, endLabel
  emit("br i1 " + condBool + ", label %" + thenLabel + ", label %" + (hasElse ? elseLabel : endLabel))
  // then 分支
  emitLabel(thenLabel); terminated ← false; visitStmt(ctx.thenBranch)
  thenTerm ← terminated; if not thenTerm: emit("br label %" + endLabel)
  // else 分支（可选）
  elseTerm ← false
  if hasElse:
    emitLabel(elseLabel); terminated ← false; visitStmt(ctx.elseBranch)
    elseTerm ← terminated; if not elseTerm: emit("br label %" + endLabel)
  // 双分支均 return 时裁剪不可达合并块
  if thenTerm and elseTerm: terminated ← true; return
  emitLabel(endLabel); terminated ← false

过程 visitLAndExp(ctx) / visitLOrExp(ctx):     // 成员 4 短路求值
  // 以 && 为例：在栈上分配结果槽 %slot = alloca i1，预存 false
  visitLAndExp(lhs); lhsBool ← toBool(lastValue, lastType)
  slot ← newTemp(); emit(slot + " = alloca i1"); emit("store i1 false, i1* " + slot)
  emit("br i1 " + lhsBool + ", label %rhs, label %end")
  emitLabel(rhs): visitEqExp(rhs); emit("store i1 " + rhsBool + ", i1* " + slot); emit("br label %end")
  emitLabel(end): out ← newTemp(); emit(out + " = load i1, i1* " + slot); lastValue ← out; lastType ← "bool"
```

### 4.2 中端核心设计思想

1. **多层作用域符号表（成员 3，`src/ir/ir_basic.cpp`）**：使用 `std::vector<std::unordered_map<std::string, Symbol>>` 栈式管理全局、函数参数、函数体与嵌套块作用域，从内向外查找支持变量遮蔽，同层查重检测重复定义、未声明变量、常量赋值与实参数量不匹配。
2. **变量、常量与表达式求值（成员 3 & 成员 4）**：
   - 全局变量发射 `@name = global ...`，全局常量发射 `@name = constant ...` 并执行编译期整数常量折叠；局部变量统一采用 `alloca` / `store` / `load`；
   - 四则运算按操作数类型自动选择整数指令（`add`/`sub`/`mul`/`sdiv`/`srem`）或浮点指令（`fadd`/`fsub`/`fmul`/`fdiv`），`int`/`float` 混合运算时调用 `convertValue()` 自动插入 `sitofp`；
   - 浮点常量通过 `std::strtof` + `%.17g` 并确保带小数点/指数格式化（如 `3.14` → `3.1400001049041748`、`2.0` → `2.0`），满足 LLVM `llvm-as` 精确浮点表示校验；
   - 单目 `!` 复用 `toBool()` + `xor i1 ..., true` + `zext i1 ... to i32`，单目 `-` 兼容 `sub i32 0, ...` 与 `fsub float 0.000000e+00, ...`；`visitPrimaryExp` 同时支持 `exp`、`cond`（括号条件）、`lVal` 与 `number`。
3. **控制流与短路求值（成员 4，`src/ir/ir_ctrl.cpp`）**：
   - 关系与相等比较统一输出 `i1`（`icmp slt/sgt/sle/sge/eq/ne` 或 `fcmp olt/ogt/ole/oge/oeq/one`）；
   - `&&` 与 `||` 采用“栈槽 `alloca i1` + 条件跳转”实现标准短路求值，无需维护复杂的 `phi` 前驱基本块映射；
   - `if`/`if-else` 正确区分无 `else` 必生成 `if.end` 合并块、以及有 `else` 且双分支均 `return` 时剪除空合并块，保证生成的 LLVM IR 合法。
4. **关于课程中端库 `compiler_ir` 的说明**：由于任务书提供的 Gitee 仓库链接（`https://gitee.com/happy-traveller/compiler_ir`）访问返回 `HTTP 404`，团队在保持统一公共接口 `IRGenerator::generate(const ASTNode*)` 不变的前提下，自研了等价的文本 LLVM IR 发射器，端到端输出完全符合 LLVM IR 语言规范的 `.ll` 文件并通过 `llvm-as` 校验。

---

## 五、全项目编译与运行步骤

### 5.1 编译步骤

- **环境要求**：支持 C++17 的编译器（已验证 Windows TDM-GCC `g++ 9.2.0` 与 Linux/macOS GCC/Clang，编译参数 `-std=c++17 -O2 -Wall -Wextra`，**全仓零警告零错误**）。
- **Windows 编译**：
  ```bat
  build.bat
  ```
  *(可选：加 `-DCMM_USE_LAB3_CODES=1` 切换为平时实验 3 编号表)*
- **Linux / macOS / WSL 编译**：
  ```bash
  make
  ```
- **CMake 编译**：
  ```bash
  cmake -B build && cmake --build build
  ```

### 5.2 分阶段运行与一键验证命令

```bash
# 1. 仅执行词法分析（输出规定格式单词序列与符号表，并导出自动机 JSON）
./build/cmmc.exe --lex --symbols --dump-automata build/automata.json tests/custom/unary_not.sy

# 2. 执行词法 + SLR 语法分析（输出规定格式归约序列，并导出完整 SLR 分析表）
./build/cmmc.exe --parse --dump-slr docs/slr_table.txt tests/parser_lab4/example.sy

# 3. 打印抽象语法树（AST）
./build/cmmc.exe --ast tests/parser_lab4/test1.sy

# 4. 执行全流程端到端编译，输出 LLVM IR (.ll)
./build/cmmc.exe --ir tests/custom/all_features.sy -o build/all_features.ll

# 5. 运行跨平台自动化回归与契约测试
python tests/verify_lexer.py
python tests/verify_ir_ctrl.py
```

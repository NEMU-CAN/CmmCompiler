# SLR 语法分析（徐靖祎）

`grammar.cpp` 将附录 1 的重复项、可选项展开为 BNF。变量声明和函数开头直接写类型终结符：读到 `int f` 后，`(` 表示函数，`=`、`,`、`;` 表示变量。`float` 可以声明变量和形参，但不能声明函数返回类型，不需要在建树后再判断。

`slr.cpp` 迭代求 FIRST、FOLLOW，用 closure 和 GOTO 建立 LR(0) 项目集。完成项只在产生式左部的 FOLLOW 上填归约。遇到悬空 `else` 选择移进，让它和最近的 `if` 配对。`parser.cpp` 在移进时建立叶子，在归约时按原顺序连接子树。分析栈底为状态 0；词法器给出的一个 EOF 同时作规则 2 的终结符和末尾查表符号，不放入树。

```sh
make
./build/cmmc --parse --dump-slr build/slr.txt tests/parser_lab4/example.sy
./build/cmmc --rules tests/parser_lab4/example.sy
./build/cmmc --ast tests/parser_lab4/example.sy
cmp build/slr.txt docs/slr_table.txt
```

`--parse` 打印“步骤号、栈顶#输入、动作”三列，以制表符分隔；`--rules` 只打印实际归约，依次是附录 1 规则号、展开后的 BNF 编号、产生式。BNF 编号对应 `slr.txt` 的 `[Productions]`。`sN` 表示移进到状态 N，`rN` 表示按产生式 N 归约，`acc` 表示接受。

附录 1 第 21 条是 `'(' exp ')'`，不是 `'(' cond ')'`。`if ((a + b) > c)` 合法，`if ((a > b))` 不合法。因此 Lab 4 的 `test2.sy` 在 **8:12** 首次遇到不能移进的 `>=`，不需等到第 14 行。Lab 4 的 `.ref` 来自另一份文法和 Bison，不是本项目归约轨迹的标准答案。

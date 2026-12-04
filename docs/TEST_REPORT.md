---
title: C-- 编译器前端测试报告
subtitle: 2026 秋季编译原理大作业 · 第 9 组（组长：张兆丰）
date: 2026 年 12 月 4 日
lang: zh-CN
---

# 一、任务书示例：词法输出

测试环境为 WSL 2、Ubuntu 24.04、G++ 13.3.0、Python 3.12.3 和 LLVM 20.1.2。使用 Make 和 CMake 分别从空构建目录编译，两份程序均通过本报告的源程序测试。Windows 另用 MinGW-w64 G++ 16.2.0 运行 `build.bat`；`test1.sy` 在第 172 步接受，Windows 生成的综合用例 `.ll` 在 WSL 用 LLVM 汇编执行，返回 10。

任务书给出的 `int a = 10;` 片段在 `tests/parser_lab4/example.sy` 中补成完整程序。用默认编号执行：

```sh
./build/cmmc --lex tests/parser_lab4/example.sy
```

![图 1　小组原图：example.sy 的 18 个记号。已与本次输出核对，等号为 OP,11，分号为 SE,24。](screenshots/01_lex_example.png)

每行词素后为一个制表符和二元属性，不打印文件尾。`main` 在词法阶段是 `<KW,5>`，到语法阶段才按 `Ident` 查表。

# 二、词法：错误位置与符号表

实验三的 `test1.sy`、`test2.sy`、`test3.sy` 分别输出 50、129、149 行，包括 0、4、6 个错误记号。默认编号用来验收大作业；另编一份实验三编号的程序后，三份词法输出分别用 `cmp` 与原 `.ref` 比较，均一致。

![图 2　小组原图：test3.sy 的词法节选。关键字不区分大小写；第一个非法字符 @ 在 1:28，图中编号为大作业默认值。](screenshots/03_lex_test3_error.png)

![图 3　本次运行：test1.sy 的开头、test2.sy 的全部四个错误、unary_not.sy 的标识符表。a 首次位于 2:9，共出现三次。](screenshots/07_lex_symbols.png)

`--lex` 列出错误后继续扫描；`--parse --strict-lex` 和默认的 `--ir` 则在词法错误处停止，不把删去非法字符后的程序当成合法输入。

# 三、语法：归约与错误判别

`--parse` 的每行依次是步骤号、栈顶符号与当前输入、动作。`--rules` 依次列出附录 1 规则号、BNF 编号和实际归约的产生式。示例在第 58 步接受，使用 39 次归约；最后一条是 `Program → compUnit`。

![图 4　本次运行：example.sy 的前五步、最后四步及所用产生式的末四条。](screenshots/08_parse_example.png)

![图 5　本次运行：test1.sy 接受，test2.sy 和 test3.sy 分别在 8:12、9:12 的 >= 处出错。](screenshots/09_parse_errors.png)

实验四后两个输入的内层括号包含比较表达式。附录 1 第 21 条只允许 `( exp )`，其中 `exp → addExp`。因此报告语法错误是预期结果。去掉内层括号可以写 `if (a >= b && c)`；算术括号如 `if ((a + b) >= c)` 不受影响。`--parse` 示范模式先提示非法字符，再输出到首个语法错误；实验四 Bison 的动作标签和大作业 SLR 轨迹不要求逐行相同。

# 四、中间代码：组装与执行

正例从 `.sy` 生成 `.ll`，交给 `llvm-as` 组装，再用 `lli` 执行并比较 `main` 的返回值。结果不是靠搜索指令名判断的。在项目根目录运行 `make test` 可复查接口、语法表、正例和反例。

| 输入（位于 `tests/`） | 检查点 | 返回值 |
|:---|:---|---:|
| `parser_lab4/example`、`parser_lab4/test1`、`lexer_lab3/test1`（`.sy`） | 全局赋值、局部算术、比较和分支 | 均为 0 |
| `custom/all_features.sy` | 声明、常量、形参与调用、复合算术、混合数值类型和条件 | 10 |
| `custom/unary_not.sy` | 单目 `!`、不等与浮点字面量 | 0 |
| `custom/constants.sy` | 常量相互引用、全局初值、浮点常量折叠 | 6 |
| `custom/conversions.sy` | 赋值、实参与返回值按目标类型转换 | 5 |
| `custom/short_circuit.sy` | 有副作用的 `next()` 只实际调用两次 | 2 |
| `custom/branches.sy` | 悬空 `else`、内层遮蔽、链式比较、单目 `+` | 12 |

![图 6　本次运行：课程中端生成综合用例的 IR；LLVM 执行后返回 10，短路用例返回 2。](screenshots/10_ir_run.png)

**反例。** `tests/verify.py` 中的 15 个非法程序均以非零状态退出，且未输出 IR。覆盖非法字符、语法上下文、浮点取余、重名、常量赋值、实参数量、`void` 用作数值及 `return` 的类型；`return 0; x=1;` 中未声明的 `x` 也被检查。无 LLVM 工具时测试脚本返回失败，不将未执行的用例算作通过。

**来源。** 规范及示例见课程组《2026 秋季编译原理大作业》第三部分；实验三、四输入及参考文件来自同课程配套资料。图 1、2 为小组原图，图 3–6 为本次终端实测。中端、LLVM 及生成工具的使用说明见[开发报告第五节](DEVELOPMENT_REPORT.md)。

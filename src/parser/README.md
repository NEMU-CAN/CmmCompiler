# SLR 语法分析

在项目根目录运行：

```sh
make
./build/cmmc --parse --dump-slr build/slr.txt tests/parser_lab4/test1.sy
./build/cmmc --ast tests/parser_lab4/test1.sy
python3 tests/verify_lexer.py
```

`slr.txt` 中的 `sN` 表示移进到状态 N，`rN` 表示用第 N 条产生式归约，`acc` 表示接受。分析时用同一个 EOF 完成移进和最后的查表，移进 EOF 不打印，也不保留在 AST 中。

归约行记录归约后的栈顶符号和当前输入符号。Lab 4 的 `.ref` 记录的是 Bison 样例的标签和输出顺序，不能与这里的 SLR 过程逐行对照。Lab 4 的 `test2.sy` 在第 14 行写了 `x = x > y;`，本分析器按 `exp -> addExp` 将它报为语法错误。

附录 1 第 21 条规定普通括号只包含 `exp`。例如 `if ((a + b) > c)` 合法，`if ((a > b))` 不合法。条件中 `&&` 比 `||` 先结合。

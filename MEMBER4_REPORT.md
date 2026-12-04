# 成员 4：条件、基本块与浮点运算（于士博）

`src/ir/ir_ctrl.cpp` 给条件传入真、假两个基本块。对于 `A && B`，只有 A 为真才进入 B；`A || B` 相反。条件中的 `!` 交换出口。`if-else` 两支都以 `return` 结束时无需建立汇合块。浮点比较按操作数类型选择 `fcmp`，数值用作条件时与同类型的零比较。

`tests/custom/short_circuit.sy` 用有副作用的函数记录实际求值次数，返回 2；`branches.sy` 检查嵌套分支、悬空 `else` 和链式比较，返回 12。二者经 `llvm-as` 汇编并由 `lli` 执行，见[测试报告](docs/TEST_REPORT.md)。课程课件和中端的引用见[开发报告](docs/DEVELOPMENT_REPORT.md)。

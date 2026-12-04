# 成员 3：名字、函数与算术表达式（殷懿芯）

`src/ir/ir_basic.cpp` 用按块嵌套的符号表区分常量、变量地址和函数。先登记函数签名，再访问函数体。形参与函数体的最外层声明共用一层；内层块可以遮蔽外层名字。形参和局部变量通过课程中端的 `alloca`、`store`、`load` 读写，全局对象用 `GlobalVariable::create` 建立。

`src/ir/ir_expr.cpp` 按子树返回 `Value*`。全局初值和常量声明在编译期计算，普通表达式在当前基本块生成指令；赋值、实参和返回值转成声明的类型。`constants.sy` 返回 6，`conversions.sy` 返回 5；用例均从 `.sy` 开始，见[测试报告](docs/TEST_REPORT.md)。课程库来源见[中端说明](third_party/compiler_ir/README.md)。

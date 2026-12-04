# 课程中端 compiler_ir

这里保留课程中端的 `include/`、`src/` 和原始 `LICENSE`（EPL-1.0）。任务书附录 2.2 的地址是 <https://gitee.com/happy-traveller/compiler_ir>。原地址无法匿名下载，源码取自保留原提交历史的[归档](https://gitee.com/FengJay/compiler_ir/tree/aca90a725de79efa6e0be0759c38d7161d6d4909)：`happy-traveller`，`aca90a725de79efa6e0be0759c38d7161d6d4909`，2023-05-15。没有引入其他小组的前端或作业答案。

## 本项目的调整

补齐了 `float` 常量、浮点四则运算、比较和标量类型转换。浮点常量按 LLVM LangRef 的十六进制格式精确输出。前端的语义检查和控制流遍历在 `src/ir/`，不在本库内。

# C-- 编译器前端

天津大学 2026 秋季编译原理大作业，第 9 组。程序读入单个 `.sy` 文件，用手写有限自动机分词，用 SLR 方法归约建树，再调用课程的 C++ 中端生成 LLVM IR。编译本项目只需要 C++17；运行验证还需要 Python 3、`llvm-as` 和 `lli`。

```sh
make
./build/cmmc --lex --symbols tests/custom/unary_not.sy
./build/cmmc --parse --dump-slr build/slr.txt tests/parser_lab4/example.sy
./build/cmmc --rules tests/parser_lab4/example.sy
./build/cmmc --ast tests/parser_lab4/example.sy
./build/cmmc --ir tests/custom/all_features.sy -o build/all.ll
llvm-as build/all.ll -o build/all.bc
lli build/all.bc
echo $?   # 10，即 main 的返回值
make test
```

Windows：把 MinGW-w64 的 `bin` 加入 `PATH`，运行 `build.bat`，用 `build\cmmc.exe` 执行同样的选项。CMake：`cmake -S . -B build/cmake`，再执行 `cmake --build build/cmake`。

`--lex` 保留错误记号和位置；`--parse` 可跳过非法字符演示归约，`--strict-lex` 要求先通过词法检查。默认模式 `--ir` 只在词法、语法、语义全部成功后输出 IR。默认编号按大作业任务书；用 `make BUILD=build/lab3 CPPFLAGS=-DCMM_USE_LAB3_CODES=1` 可另编一份词法实验编号的程序。实验四的 Bison 轨迹不作为大作业语法的参考输出。

## 提交材料

- 开发报告：[PDF](docs/2026秋季编译原理大作业_开发报告.pdf) · [Word](docs/2026秋季编译原理大作业_开发报告.docx) · [Markdown](docs/DEVELOPMENT_REPORT.md)；[完整 SLR 附表](docs/slr_table.txt)。
- 测试报告：[PDF](docs/2026秋季编译原理大作业_测试报告.pdf) · [Word](docs/2026秋季编译原理大作业_测试报告.docx) · [Markdown](docs/TEST_REPORT.md)。
- [课堂展示 PPT](docs/2026秋季编译原理大作业_展示.pptx)、[小组分工与接口](INTERFACE.md)、[中端来源及修改说明](third_party/compiler_ir/README.md)。

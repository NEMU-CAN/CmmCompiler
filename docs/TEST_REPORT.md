# 2026 秋季编译原理大作业：C-- 编译器前端测试报告

> 本测试报告汇总了编译器前端在官方给定测试用例与扩展综合测试用例上的完整实测结果，覆盖**词法分析器、SLR 语法分析器、抽象语法树与端到端 LLVM IR 生成**全流程。所有输出均由当前 `main` 分支编译得到的 `build/cmmc.exe` 实时运行生成。

---

## 一、自动化回归测试总览

运行环境：Windows 10/11 + TDM-GCC `g++ 9.2.0`（`-std=c++17 -O2 -Wall -Wextra`，**0 警告 0 错误**）+ LLVM 18.1.3 `llvm-as`（成员 4 校验）。

| 测试脚本 / 套件 | 测试内容 | 结果 |
| :--- | :--- | :--- |
| `build.bat` | 全仓 C++17 严格告警编译 | **PASS（0 警告 0 错误）** |
| `python tests/verify_lexer.py` | 默认任务书原表 + 自动机统计（NFA 103 → DFA 31 → MinDFA 30）+ `--strict-lex` + Lab 3 `test1~3.sy` 逐字节比对 + C++ 接口契约单测（含 `!(a != b)` 与 `f * 2.0 + b` 端到端 IR 断言） | **全部 PASS** |
| `tests/member3_ir_smoke.cpp` | 带参函数定义、函数调用、局部 `alloca`/`store`/`load`、`return` | **PASS（exit 0）** |
| `tests/member4_ir_smoke.cpp` & `verify_ir_ctrl.py` | `if/else`、无 `else`、嵌套 `if`、`&&`/`\|\|` 短路、`int`/`float` 混合比较 + `llvm-as` 校验 | **PASS（exit 0，IR 合法）** |
| `tests/custom/all_features.sy` | 任务书全部 11 项语言特性端到端 `--lex` → `--parse` → `--ir` | **PASS（exit 0）** |

---

## 二、词法分析器测试结果（规定格式：`[词素]\t<[种别],[内容]>`）

### 2.1 用例 1：`tests/parser_lab4/example.sy`（默认大作业原表）

**输入源码**：
```c
int a = 10;
int main() {
    a = 10;
    return 0;
}
```

**运行命令**：`./build/cmmc.exe --lex tests/parser_lab4/example.sy`

**实际输出（共 18 行）**：
```text
int	<KW,1>
a	<IDN,a>
=	<OP,11>
10	<INT,10>
;	<SE,24>
int	<KW,1>
main	<KW,5>
(	<SE,20>
)	<SE,21>
{	<SE,22>
a	<IDN,a>
=	<OP,11>
10	<INT,10>
;	<SE,24>
return	<KW,3>
0	<INT,0>
;	<SE,24>
}	<SE,23>
```
![example.sy 词法输出](./screenshots/01_lex_example.png)

### 2.2 用例 2：`tests/custom/unary_not.sy`（含单目 `!`、双目 `!=`/`&&`、浮点数与符号表）

**运行命令**：`./build/cmmc.exe --lex --symbols tests/custom/unary_not.sy`

**实际输出（节选及完整符号表）**：
```text
int	<KW,1>
main	<KW,5>
(	<SE,20>
)	<SE,21>
{	<SE,22>
int	<KW,1>
a	<IDN,a>
=	<OP,11>
!	<OP,26>
0	<INT,0>
;	<SE,24>
int	<KW,1>
b	<IDN,b>
=	<OP,11>
3	<INT,3>
;	<SE,24>
float	<KW,6>
pi	<IDN,pi>
=	<OP,11>
3.14	<FLOAT,3.14>
;	<SE,24>
if	<KW,7>
(	<SE,20>
!	<OP,26>
(	<SE,20>
a	<IDN,a>
!=	<OP,17>
b	<IDN,b>
)	<SE,21>
&&	<OP,18>
!	<OP,26>
a	<IDN,a>
)	<SE,21>
{	<SE,22>
return	<KW,3>
1	<INT,1>
;	<SE,24>
}	<SE,23>
return	<KW,3>
0	<INT,0>
;	<SE,24>
}	<SE,23>

=== Symbol Table ===
ID	Name	FirstLine	FirstCol	Count
1	a	2	9	3
2	b	3	9	2
3	pi	4	11	1
```
![unary_not.sy 词法输出与符号表](./screenshots/02_lex_unary_symbols.png)

### 2.3 用例 3：官方 `test1.sy` / `test2.sy` / `test3.sy` 逐字节比对（`-DCMM_USE_LAB3_CODES=1`）

- `tests/lexer_lab3/test1.sy`：50 行输出与 `test1.ref` **100% 一致**。
- `tests/lexer_lab3/test2.sy`：129 行输出与 `test2.ref` **100% 一致**（正确报出 `^`、`&`、`:`、`?` 的 `<ERROR,行,列>` 并恢复扫描）。
- `tests/lexer_lab3/test3.sy`：149 行输出与 `test3.ref` **100% 一致**（正确识别 `VoID`/`MaIn`/`CoNsT`/`InT`/`FLOAT` 大小写混写关键字，并报出 6 处非法字符错误）。

![test3.sy 大小写混写与词法错误恢复](./screenshots/03_lex_test3_error.png)

---

## 三、SLR 语法分析器测试结果（规定格式：`[序号]\t[栈顶符号]#[面临输入符号]\t[执行动作]`）

### 3.1 用例 1：`tests/parser_lab4/example.sy`（共 60 步，接受 `accept`）

**运行命令**：`./build/cmmc.exe --parse tests/parser_lab4/example.sy`

**实际归约序列输出（前 25 步 + 末尾 10 步）**：
```text
1	topItems#int	reduction
2	int#int	move
3	bType#Ident	reduction
4	Ident#a	move
5	=#=	move
6	IntConst#10	move
7	number#;	reduction
8	primaryExp#;	reduction
9	unaryExp#;	reduction
10	mulExp#;	reduction
11	addExp#;	reduction
12	exp#;	reduction
13	initVal#;	reduction
14	varDef#;	reduction
15	varDefList#;	reduction
16	;#;	move
17	varDecl#int	reduction
18	decl#int	reduction
19	topItems#int	reduction
20	int#int	move
21	bType#Ident	reduction
22	Ident#main	move
23	(#(	move
24	optFParams#)	reduction
25	)#)	move
...
51	stmt#}	reduction
52	blockItem#}	reduction
53	blockItems#}	reduction
54	}#}	move
55	block#EOF	reduction
56	funcDef#EOF	reduction
57	topItems#EOF	reduction
58	compUnit#EOF	reduction
59	Program#EOF	reduction
60	Program#EOF	accept
```
![example.sy SLR 归约序列](./screenshots/04_parse_example.png)

### 3.2 用例 2：`tests/parser_lab4/test1.sy`（含 `if-else` 与四则运算）

- **运行命令**：`./build/cmmc.exe --parse tests/parser_lab4/test1.sy`
- **结果**：共 **175 步**完成移进与归约，末尾输出 `175\tProgram#EOF\taccept`，退出码 `0`。

![test1.sy SLR 归约与 test2.sy 语法报错](./screenshots/05_parse_test1_and_error.png)

### 3.3 语法错误检测测试

| 测试输入 | 预期行为 | 实际报错输出 |
| :--- | :--- | :--- |
| `float f() {}` | 拒绝 `float` 函数返回类型 | `1:1: invalid function return type 'float'; expected 'int' or 'void'` |
| `return (1 < 2);` | 拒绝将比较表达式用于算术 `exp` | `2:13: unexpected '<'; expected an arithmetic expression` |
| `tests/parser_lab4/test2.sy`（含 `x = x > y;`） | 按附录 1 `exp -> addExp` 报语法错误 | `14:9: unexpected '>'; expected ')', '+', ',', '-', ';'` |

---

## 四、端到端 LLVM IR 生成测试结果（覆盖全部 11 项语言特性）

### 4.1 综合用例：`tests/custom/all_features.sy`

该用例一次性覆盖大作业任务 2 规定的**全部 11 项语言特性**（变量声明、变量初始化、`const` 常量、赋值、带参函数定义与调用、二元四则、单目 `-`/`!`、复合括号运算、大小比较、双目逻辑 `&&`/`||` 短路、`if-else` 及 `int`/`float` 混合运算）：

```c
const int G = 5;
int g_uninit;

int add(int a, int b) {
    return a + b;
}

int main() {
    int a;
    int b = 3;
    float f = 1.5;
    float r = f * 2.0 + b;
    a = (add(b, G) + (-3)) * 2;
    if ((a >= 10 && !0) || (r > 3.5 && a != b)) {
        return a;
    } else {
        return 0;
    }
}
```

**运行命令**：`./build/cmmc.exe --ir tests/custom/all_features.sy`

**实际生成的 LLVM IR（节选核心段，共 86 行，退出码 `0`）**：
```llvm
; generated by CmmCompiler
declare i32 @getint()
declare i32 @getch()
declare float @getfloat()
declare void @putint(i32)
declare void @putch(i32)
declare void @putfloat(float)
declare void @putstr(i8*)

@G = constant i32 5
@g_uninit = global i32 0
define i32 @add(i32 %arg0, i32 %arg1) {
entry:
  %t0 = alloca i32
  store i32 %arg0, i32* %t0
  %t1 = alloca i32
  store i32 %arg1, i32* %t1
  %t2 = load i32, i32* %t0
  %t3 = load i32, i32* %t1
  %t4 = add i32 %t2, %t3
  ret i32 %t4
}

define i32 @main() {
entry:
  %t5 = alloca i32
  %t6 = alloca i32
  store i32 3, i32* %t6
  %t7 = alloca float
  store float 1.5, float* %t7
  %t8 = alloca float
  %t9 = load float, float* %t7
  %t10 = fmul float %t9, 2.0
  %t11 = load i32, i32* %t6
  %t13 = sitofp i32 %t11 to float
  %t12 = fadd float %t10, %t13
  store float %t12, float* %t8
  %t14 = load i32, i32* %t6
  %t15 = call i32 @add(i32 %t14, i32 5)
  %t16 = sub i32 0, 3
  %t17 = add i32 %t15, %t16
  %t18 = mul i32 %t17, 2
  store i32 %t18, i32* %t5
  %t19 = load i32, i32* %t5
  %t20 = icmp sge i32 %t19, 10
  %t21 = alloca i1
  store i1 false, i1* %t21
  br i1 %t20, label %land.rhs.22, label %land.end.23
land.rhs.22:
  %t24 = icmp ne i32 0, 0
  %t25 = xor i1 %t24, true
  %t26 = zext i1 %t25 to i32
  %t27 = icmp ne i32 %t26, 0
  store i1 %t27, i1* %t21
  br label %land.end.23
land.end.23:
  %t28 = load i1, i1* %t21
  %t29 = alloca i1
  store i1 true, i1* %t29
  br i1 %t28, label %lor.end.31, label %lor.rhs.30
lor.rhs.30:
  %t32 = load float, float* %t8
  %t33 = fcmp ogt float %t32, 3.5
  %t34 = alloca i1
  store i1 false, i1* %t34
  br i1 %t33, label %land.rhs.35, label %land.end.36
land.rhs.35:
  %t37 = load i32, i32* %t5
  %t38 = load i32, i32* %t6
  %t39 = icmp ne i32 %t37, %t38
  store i1 %t39, i1* %t34
  br label %land.end.36
land.end.36:
  %t40 = load i1, i1* %t34
  store i1 %t40, i1* %t29
  br label %lor.end.31
lor.end.31:
  %t41 = load i1, i1* %t29
  br i1 %t41, label %if.then.42, label %if.else.43
if.then.42:
  %t45 = load i32, i32* %t5
  ret i32 %t45
if.else.43:
  ret i32 0
}
```
![all_features.sy 端到端 LLVM IR 与 verify_lexer.py 全 PASS](./screenshots/06_ir_all_features_and_verify.png)

### 4.2 官方 `tests/parser_lab4/test1.sy` 端到端 IR

- **运行命令**：`./build/cmmc.exe --ir tests/parser_lab4/test1.sy`
- **验证要点**：正确生成 `alloca`/`store`/`load`/`add`/`sub`/`mul`/`sdiv`/`srem`/`icmp eq`/`br` 以及 `if.then` / `if.else` 双分支 `return` 并自动裁剪不可达合并块，退出码 `0`。

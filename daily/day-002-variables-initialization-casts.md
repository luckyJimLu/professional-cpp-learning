# Day 02 · 变量、统一初始化与安全类型转换

> **一句话结论**：变量、统一初始化与安全类型转换。

## 核心概念与代码

### 先用白话建立概念

- **初始化**：对象创建时获得初始值。
- **窄化**：转换可能丢失信息。

### 跟着本课实验走一遍

1. 读取 `ToByte` 的输入整数。
2. 先检查下界 0 和上界 255。
3. 合法时转换，非法时返回空的 `optional`。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

局部标量必须初始化。花括号初始化会拒绝多种窄化转换，例如 `int count{3.5};` 编译失败。`auto` 推导变量类型，不等于动态类型；`auto value = 3.5` 是 double。`static_cast` 明确转换意图，但不会替你验证范围或协议语义。边界数据必须先检查再转换，尤其是负数转无符号数、宽整数转窄整数。

```mermaid
flowchart TD
    A["外部整数 raw"] --> B{"0 ≤ raw ≤ 255？"}
    B -->|否| C["返回 nullopt"]
    B -->|是| D["static_cast 到 uint8_t"]
    D --> E["返回有效字节"]
```

## C vs Modern C++

C 风格 `(unsigned char)raw` 容易隐藏截断；现代 C++ 用返回 `std::optional<std::uint8_t>` 的边界函数，把失败和有效字节区别开。

在 C++ 中，建议始终使用 C++ 风格的五种类型转换来替代容易出错的旧式 C 风格转换。以下是每种类型转换在典型场景下的具体代码与用法说明：

**1. `static_cast()`：语言直接支持的合法显式转换**
`static_cast()` 遵循 C++ 类型规则，用于执行基础类型转换、`void*` 指针还原以及继承体系中的转换。

- **基础类型转换（如浮点转整型、整型转浮点避免整数除法）：**

```c++
float myFloat { 3.14f };
int i3 { static_cast<int>(myFloat) }; // 截断小数部分，结果为 3

int i { 3 }, j { 4 };
double result { static_cast<double>(i) / j }; // 将 i 转为 double 以执行浮点数除法
```

- **`void*` 恢复为具体类型指针：**
  任何指针都可以隐式转换为 `void*`，而将 `void*` 还原回原本的具体指针类型只需使用 `static_cast()`。

```c++
class X {};
X x;
X* xp { &x };
void* p { xp };              // 隐式转换为 void*，无需显式转换
xp = static_cast<X*>(p);     // 使用 static_cast 从 void* 还原为 X*
```

- **继承体系中的向上/向下转换：**
  向上转换（Upcasting）可以隐式完成，而向下转换（Downcasting）可以使用 `static_cast()` 显式完成（适用于指针和引用，但不对直属对象本身生效）。注意它**不执行运行时类型检查**，若基类指针实际并未指向派生类对象，转换后访问会导致内存越界等严重后果。

```c++

class Base { public: virtual ~Base() = default; };
class Derived : public Base { public: virtual ~Derived() = default; };

Base* b { nullptr };
Derived* d { new Derived {} };
b = d;                             // 向上转换无需显式转换
d = static_cast<Derived*>(b);      // 向下转换需使用显式转换

Derived derived;
Base& br { derived };
Derived& dr { static_cast<Derived&>(br) }; // 引用的向下转换
```

**2. `const_cast()`：添加或移除变量的 `const` 属性**
`const_cast()` 是五种转换中唯一允许移除 `const` 属性的转换。若只需添加 `const` 属性，更推荐使用 `<utility>` 中的 `std::as_const()` 辅助函数。

- **场景一：兼容未标记 `const` 的第三方库函数**
  当你确定某个接收非 `const` 参数的第三方函数内部绝不会修改传入的数据时，可用它移除 `const` 属性以通过编译：

```c++
void thirdPartyLibraryFunction(char* str);

void f(const char* str) {
    thirdPartyLibraryFunction(const_cast<char*>(str));
}
```

- **场景二：Scott Meyers 的 `const_cast` 模式（避免重载函数的代码重复）**
  在类中同时提供 `const` 和非 `const` 版本的成员函数（如 `getCellAt()`）时，可以让非 `const` 版本调用 `const` 版本，从而复用校验与读取逻辑：

```c++
const SpreadsheetCell& Spreadsheet::getCellAt(size_t x, size_t y) const {
    verifyCoordinate(x, y);
    return m_cells[x][y];
}

SpreadsheetCell& Spreadsheet::getCellAt(size_t x, size_t y) {
    // 先用 as_const 将 *this 转为 const 引用以调用上面的 const 重载，再用 const_cast 移除返回值的 const
    return const_cast<SpreadsheetCell&>(std::as_const(*this).getCellAt(x, y));
}
```

**3. `reinterpret_cast()`：无类型检查的底层重解释**
`reinterpret_cast()` 比 `static_cast()` 更底层且更危险，它不执行任何类型检查，允许在不相关的指针类型、不相关的引用类型之间强转，或将指针转换为足够大的整型（如将 64 位指针转为 32 位整型会导致编译错误）。

```c++
class X {};
class Y {};

int main() {
    X x;
    Y y;
    X* xp { &x };
    Y* yp { &y };

    // 将不相关类的指针 Y* 强转为 X*（此时用 static_cast 会编译报错）
    xp = reinterpret_cast<X*>(yp);

    // 将不相关类的引用强转
    X& xr { x };
    Y& yr { reinterpret_cast<Y&>(x) };
}
```

**4. `dynamic_cast()`：多态继承体系下的运行时安全转换**
`dynamic_cast()` 利用存储在虚函数表（vtable）中的运行时类型信息（RTTI）对继承体系内的转换进行安全检查。因此，被转换的类**必须至少拥有一个虚函数**，否则会导致编译错误。

- **指针的安全向下转换（失败返回 `nullptr`）：**

```c++
class Base { public: virtual ~Base() = default; };
class Derived : public Base { public: virtual ~Derived() = default; };

void lessPresumptuous(Base* base) {
    Derived* myDerived { dynamic_cast<Derived*>(base) };
    if (myDerived != nullptr) {
        // 转换成功，安全访问 Derived 的成员函数
    }
}
```

- **引用的安全向下转换（失败抛出 `std::bad_cast` 异常）：**
  因为不存在“空引用”，当对引用转换失败时会直接抛出异常：

```c++
Base base;
Base& br { base }; // br 实际引用的是基类对象而非派生类对象
try {
    Derived& dr { dynamic_cast<Derived&>(br) };
} catch (const std::bad_cast&) {
    println("Bad cast!");
}
```

**5. `std::bit_cast()`（C++20）：按位拷贝转换**
`std::bit_cast()` 定义在 `<bit>` 头文件中，是唯一属于标准库而非语言内置关键字的转换。它会创建一个目标类型的新对象，并将源对象的底层位（bits）直接拷贝过去，常用于平凡可拷贝类型的二进制 I/O 解析。它要求源类型和目标类型**大小完全相同**，且均为可平凡拷贝（Trivially Copyable）类型。

```C++
#include <bit>

float asFloat { 1.23f };
// 将 float 的底层位模式原样拷贝到一个新的 unsigned int 对象中
auto asUint { std::bit_cast<unsigned int>(asFloat) };

if (std::bit_cast<float>(asUint) == asFloat) {
    println("Roundtrip success.");
}
```

## 常见坑

以为 static_cast 会自动检查范围；先把 -1 转换为无符号数再做检查；误以为花括号阻止窄化就能保证运行时数值安全。

## Embedded 边界与规范

变量声明时初始化；边界转换必须检查上下界；内部计算尽量保持同一类型，最后再转换成协议类型。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-002/main.cpp`](../examples/day-002/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 列出 -1、0、255、256 四种输入，对照已有断言判断成功或失败；再增加 127，预期成功且数值不变。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实现整数到字节的受检转换。覆盖 -1、0、255、256，确认失败值不会写入设备。

完整源码：[main.cpp](../examples/day-002/main.cpp)。

```cpp
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
std::optional<std::uint8_t> ToByte(int raw) {
  if (raw < 0 || raw > std::numeric_limits<std::uint8_t>::max()) {
    return std::nullopt;
  }
  return static_cast<std::uint8_t>(raw);
}
int main() {
  assert(!ToByte(-1));
  assert(ToByte(0).value() == 0);
  assert(ToByte(255).value() == 255);
  assert(!ToByte(256));
  std::cout << "255 accepted; out-of-range rejected\n";
}
```

在仓库根目录运行：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-002/main.cpp -o /tmp/day-002
/tmp/day-002
```

预期输出：`255 accepted; out-of-range rejected`。实验中的断言用于验证用例，不代替生产代码的错误处理。请勿使用 `-DNDEBUG` 运行这些自测。

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 写了 `static_cast` 就能省略范围检查吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

不能；转换只表达转换意图，不替你证明值在目标类型范围内。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

static_cast 到 uint8_t 前应检查什么？auto port = 80 的类型是什么？

<details>
<summary>参考答案（先独立回答）</summary>

检查 0 到 uint8_t 的最大值范围；80 是 int 字面量，因此 port 为 int。

</details>

### 对照现有资料库

- [实验环境与工具链边界](<../docs/lab-environments.md>)。
- [类型、借用与错误处理规范](<../guidelines/embedded-cpp-guideline-notes.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

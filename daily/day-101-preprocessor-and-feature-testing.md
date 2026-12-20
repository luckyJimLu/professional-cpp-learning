# Day 101 · Preprocessor Macros & Feature Testing：告别危险宏，拥抱现代探测

> **一句话结论**：彻底认清 `#define` 常量与带参宏函数的副作用风险，用 `constexpr`/`inline`/模板替代它们，并掌握 `__has_include` 与 `<version>` 特性测试宏的合法用法。

## 核心概念与代码

| 需求 | 旧式宏写法（禁止） | 现代 C++ 替代 |
| --- | --- | --- |
| 常量 | `#define BAUD 115200` | `inline constexpr unsigned kBaudRate = 115200U;` |
| 简单函数 | `#define MAX_VAL(a,b) ((a)>(b)?(a):(b))` | `template <typename T> constexpr T MaxValue(T a, T b)` |
| 枚举/状态 | `#define STATE_OK 0` | `enum class State : std::uint8_t { Ok = 0U };` |
| 探测头文件/特性 | 猜编译器版本号宏 | `__has_include(<optional>)`、`#if defined(__cpp_constexpr)` |

```cpp
#include <version>

#if __has_include(<optional>)
#include <optional>
constexpr bool kHasOptionalHeader = true;
#else
constexpr bool kHasOptionalHeader = false;
#endif

template <typename T>
[[nodiscard]] constexpr T MaxValue(T a, T b) noexcept {
    return a > b ? a : b;
}
```

**阅读检查**：如果调用 `#define MAX_VAL(a,b) ((a)>(b)?(a):(b))` 并传入 `MAX_VAL(++x, 4)`，`x` 会被自增几次？换成 `MaxValue(++x, 4)` 呢？

> **边界小注**：**Compile-time Capability Detection**：跨平台适配层把 `__has_include` 和 `__cpp_*` 条件编译集中收口在一个适配头文件（如 `platform_compat.hpp`）里，不要把 `#ifdef` 散落到业务代码各处。

## C vs Modern C++

```cpp
// C 风格：无类型、无作用域、多次求值、调试器看不到符号
#define SQUARE(x) ((x) * (x))
int bad = SQUARE(++n); // 展开为 ((++n) * (++n)) -> UB！
```

```cpp
// Modern C++：严格求值一次、保留类型检查与调试符号、支持编译期求值
template <typename T>
[[nodiscard]] constexpr T Square(T value) noexcept {
    return value * value;
}
int ok = Square(++n); // n 只自增一次
```

## 常见坑

1. **带参宏函数多次求值副作用**：`SQUARE(++n)`、`MAX_VAL(ReadAdc(), threshold)` 导致重复读取硬件寄存器或 UB。
2. **短名宏污染整个工程**：`#define min` / `#define OK` 破坏标准库与强类型枚举。
3. **满地散落 `#ifdef` 分支**：导致未激活分支长期无人编译，一换平台就大面积报错。

## Embedded 边界与规范

- **警惕芯片 SDK 宏污染**：很多 C 风格 MCU SDK 会定义如 `#define min(a,b)`、`#define OK 0`、`#define ERROR -1` 等短名宏，直接撞毁 `std::min` 或 `enum class Status { Ok, Error }`。引入边界建议统一使用 PascalCase/带前缀枚举并在隔离的 HAL `.cpp` 文件中消化 SDK 宏。
- **特性宏适配旧交叉编译器**：当同一份协议库同时在 host C++23 GCC 和旧版板端 C++17 工具链构建时，用 `__has_include` / `__cpp_lib_*` 做有记录的降级，比手写编译器版本号范围清晰可靠。

### 编码规范

- **MUST**：禁止用 `#define` 定义普通数值常量、字符串常量与类函数宏。
- **SHOULD**：平台条件编译与 `__has_include` / `__cpp_*` 探测集中收口到适配层头文件。
- **SHOULD**：在 C++ 头文件中尽量不 `#include` 宏密集的 C 供应商 SDK，将其隔离在 HAL `.cpp` 实现文件内部。

## 可编译 Lab

### 主 Lab

源码：[examples/day-101/main.cpp](../examples/day-101/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-101/main.cpp -o day101
./day101
```

### Exercise 01

源码：[examples/day-101/exercise-01.cpp](../examples/day-101/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-101/exercise-01.cpp -o day101-ex01
./day101-ex01
```

**练习任务**：验证 `Square(++n)` 中 `n` 仅递增一次，并整理你所在项目里最值得替换成 `constexpr` 的 3 个 `#define`。

## 自测与设计题

1. 为什么带参宏即使给每个参数都加了括号 `((x) * (x))` 依然是不安全的？
2. `__has_include` 与标准特性测试宏解决的是什么不能由 `constexpr` 替代的问题？

**设计题**：设计一个跨 C++17 嵌入式工具链与 C++23 Host 端的兼容头文件草图，说明如何用 `__has_include` / `__cpp_*` 集中隔离差异，并防止 C SDK 宏泄露到上层业务。

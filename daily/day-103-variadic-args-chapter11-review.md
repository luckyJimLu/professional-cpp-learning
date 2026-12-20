# Day 103 · Replacing C Variadic Arguments & Chapter 11 Review：类型安全变参与章末评审

> **一句话结论**：淘汰不安全的 `<cstdarg>`（`va_list` / `...`），掌握 `std::initializer_list<T>` 与可变参数模板/折叠表达式两种类型安全替代方案，并完成 **Chapter 11 全章收束评审**。

## 核心概念与代码

C 风格变参（`...` + `va_start`/`va_arg`/`va_end`）完全绕过编译期类型与数量检查：

- 少传参数或传错类型 -> 栈越界读取垃圾内存（UB）；
- 传入非平凡 C++ 对象（如 `std::string`）-> 严重 UB；
- 现代 C++ 用两类方案全面替代：
  1. **同类型参数**：`std::initializer_list<T>`（携带精确类型与 `.size()`）；
  2. **异构类型参数**：可变参数模板 `template <typename... Args>` + C++17 折叠表达式（编译期展开、零开销、完全类型安全）。

```cpp
#include <initializer_list>
#include <iostream>
#include <string_view>

[[nodiscard]] int Sum(std::initializer_list<int> values) noexcept {
    int total = 0;
    for (const int v : values) {
        total += v;
    }
    return total;
}

template <typename... Args>
void LogValues(std::string_view tag, const Args&... args) {
    std::cout << '[' << tag << "] ";
    ((std::cout << args << ' '), ...);
    std::cout << '\n';
}
```

### Chapter 11 全章收束清单（Day 99–103）

| 课程 | 核心主题 | 关键工程纪律 |
| --- | --- | --- |
| Day 99 | C++20 Modules | 导出最小契约，内部细节收进未导出/私有片段 |
| Day 100 | Linkage / ODR / 前向声明 | `.cpp` 私有辅助用匿名命名空间；指针/引用优先前向声明 |
| Day 101 | 宏与特性探测 | 用 `constexpr`/模板替换 `#define`；预处理仅用于探测 |
| Day 102 | 静态初始化顺序 | 用 `constinit` 或函数内局部 `static` 根治 SIOF |
| Day 103 | 变参安全替换 | 禁用 `va_list`，改用 `initializer_list` / 可变参数模板 |

> **边界小注**：**Compile-time Type Safety**：变参模板将运行期的“猜类型/解析格式”提前到编译期完成，并天然衔接 Chapter 12 模板泛型编程。

## C vs Modern C++

```cpp
// C 风格：无法校验参数个数与类型，极易读越界或破坏对象
int c_sum(int count, ...); // 传错 count=5 但只传 3 个参数 -> UB
```

```cpp
// Modern C++：编译器直接验证每个参数类型和长度，无运行时解析格式串风险
const int total = Sum({3, 7, 11, 21});
LogValues("modem", "AT+CSQ", 20, true, 3.3);
```

## 常见坑

1. **把 `std::string` 直接传给 C 风格 `...`**：非平凡对象不能安全经由 C 变参传递，触发 UB。
2. **格式串与实参类型不匹配**：编译期默认未必能拦截（尤其动态格式串），运行期读错栈帧宽度。
3. **无节制滥用变参模板导致固件膨胀**：每种不同的实参类型组合都会生成一份实例化代码。

## Embedded 边界与规范

- **固件日志安全**：嵌入式日志常沿用 `log_printf(fmt, ...)`，若格式化占位符 `%d` 与参数类型（如 `uint64_t` 或 `std::string_view`）不匹配就会打印乱码甚至触发 HardFault。改用类型安全的变参模板封装或 C++20 `std::format`（编译期检查格式串）能彻底消灭这类事故。
- **代码体积权衡**：在极端紧张的 Flash 环境下，注意不要对大量不同参数组合无节制实例化重量级模板日志函数；可把轻量格式化与底层输出缓冲分离，防止 code bloat。

### 编码规范

- **MUST**：新 C++ 代码禁止使用 `<cstdarg>`（`va_list` / `...`）定义业务或工具接口。
- **SHOULD**：同类型变参优先 `std::initializer_list<T>`（或 `std::span<const T>`）；异构类型变参使用可变参数模板与折叠表达式。
- **SHOULD**：仅在隔离的 C ABI 封装层保留对遗留 `vsnprintf` 等函数的调用。

## 可编译 Lab

### 主 Lab

源码：[examples/day-103/main.cpp](../examples/day-103/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-103/main.cpp -o day103
./day103
```

### Exercise 01

源码：[examples/day-103/exercise-01.cpp](../examples/day-103/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-103/exercise-01.cpp -o day103-ex01
./day103-ex01
```

**练习任务**：使用 C++17 一元右折叠表达式实现 `AllPositive(const Args&... args)`，并验证 `AllPositive(1, 2, 3)` 返回 `true`、`AllPositive(1, -2, 3)` 返回 `false`。

## 自测与设计题

1. 同类型变参和异构类型变参分别应该用什么现代 C++ 机制替代 `va_list`？
2. 为什么说 `((std::cout << args << ' '), ...)` 比 `va_arg` 安全且零额外运行期格式解析成本？

**设计题（Chapter 11 结业）**：为一个需要跨 PC 与 MCU 构建的嵌入式库设计一份头文件与编译卫生检查清单，至少覆盖：模块/头文件边界、ODR 与匿名命名空间、宏与 `constexpr`、静态初始化（`constinit`）以及类型安全日志接口。

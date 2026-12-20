# Day 111 · `stringstream` vs C++23 `spanstream`：内存流与零堆分配解析

> **一句话结论**：传统 `std::istringstream` 会深拷贝输入到内部堆缓冲；零分配实时解析应优先用 C++23 `<spanstream>` 或 `<charconv>`（`from_chars`/`to_chars`）。

## 核心概念与代码

1. **`std::istringstream` 的隐藏成本**：构造时复制整段字符串到自有 `std::string` 堆缓冲中，高频解析小报文时极易成为分配热点。
2. **零堆分配替代**：
   - **C++23 `std::ispanstream` / `std::ospanstream`**：直接借用调用方提供的 `std::span<char>` 连续内存，写满置位失败而非扩容；
   - **C++17 `<charconv>`（`std::from_chars` / `std::to_chars`）**：无 locale、无堆分配、无异常，跨平台兼容性最佳。

```cpp
#include <array>
#include <charconv>
#include <span>
#include <string_view>
#if __has_include(<spanstream>)
#include <spanstream>
#endif

constexpr std::string_view kRaw = "2048 OK";
#if defined(__cpp_lib_spanstream) && __cpp_lib_spanstream >= 202106L
std::ispanstream in{std::span<const char>{kRaw.data(), kRaw.size()}};
#else
int code = 0;
auto res = std::from_chars(kRaw.data(), kRaw.data() + 4, code);
#endif
```

## C vs Modern C++

```cpp
// 旧式 stringstream：每次构造都发生堆拷贝
std::istringstream iss{std::string{kRaw}};

// Modern C++17/23：直接在既有内存或栈数组上完成解析/格式化，零堆分配
std::array<char, 16> buf{};
const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), 9001);
```

## 常见坑

1. **在热路径循环中反复构造 `std::istringstream`**：触发海量小块堆分配与释放抖动。
2. **误以为 `<spanstream>` 会在写满时自动扩容**：它借用固定缓冲，写满直接置位 `failbit`。
3. **跨工具链忽略特性探测**：部分嵌入式工具链尚未实现 `<spanstream>`，需用 `__has_include` 配合 `<charconv>` 回退。

## Embedded 边界与规范

- **零堆解析首选 `<charconv>`**：不受 locale 影响，生成代码极小，直接适用于 `-fno-exceptions -fno-rtti` 的 AT 命令与传感器报文解析。
- **SHOULD**：在实时路径解析/格式化固定缓冲文本时，优先使用 `<spanstream>`（若工具链支持）或 `<charconv>`，避免 `stringstream`。
- **MUST**：使用 `std::to_chars` 时检查 `res.ec == std::errc{}`，严禁越界解引用 `res.ptr`。

## 可编译 Lab

- 主 Lab：[examples/day-111/main.cpp](../examples/day-111/main.cpp)
- 练习：[examples/day-111/exercise-01.cpp](../examples/day-111/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-111/main.cpp -o day111 && ./day111
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-111/exercise-01.cpp -o day111-ex01 && ./day111-ex01
```

**练习任务**：在 `exercise-01.cpp` 中封装 `FormatId(int id, std::span<char> buf)`，并验证当 `buf` 容量不足时返回失败而不溢出。

## 自测与设计题

1. `std::ispanstream` 相比 `std::istringstream` 消除了哪一项关键开销？
2. 为什么 `<charconv>` 通常比 `stringstream` 更适合嵌入式 AT 指令数值解析？
3. **设计题**：为一个最大 64 字节的串口响应解析器设计零堆分配接口，说明如何利用 `std::string_view` + `std::from_chars` 处理格式错误与缓冲截断。

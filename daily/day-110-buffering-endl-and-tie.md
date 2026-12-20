# Day 110 · Buffering, `std::endl` & `tie()`：缓冲刷新代价与流绑定

> **一句话结论**：`std::endl` 等价于 `'\n'` 加强制 `flush()`，在循环中滥用会引发数量级性能退化；常规换行一律用 `'\n'`，交互提示依赖 `std::cin.tie(&std::cout)` 自动同步。

## 核心概念与代码

1. **`'\n'` vs `std::endl`**：输出流自带内存缓冲区用于攒批写入以摊薄系统调用开销。`std::endl` 每次都会强制刷盘/刷新内核缓冲，百万行循环等于百万次系统调用。
2. **流绑定 `tie()`**：默认情况下 `std::cin.tie(&std::cout)` 成立——每次从 `std::cin` 读取前，都会自动触发 `std::cout.flush()`，确保提示词先于等待输入显示。`std::cerr` 默认开启 `unitbuf`（无缓冲立即输出）。

```cpp
#include <iostream>
#include <sstream>

std::ostringstream log;
for (int i = 0; i < 3; ++i) {
    log << "line=" << i << '\n'; // 仅写入缓冲区，不强制 flush
}
log.flush(); // 仅在关键检查点显式刷新

const bool tied = (std::cin.tie() == &std::cout); // 默认为 true
```

## C vs Modern C++

```cpp
// 反例：循环内每行强制 flush，I/O 吞吐量暴跌
for (const auto& line : lines) { out << line << std::endl; }

// 正例：批处理缓冲 + 必要边界单次 flush
for (const auto& line : lines) { out << line << '\n'; }
out.flush();
```

## 常见坑

1. **习惯性给每条日志加 `std::endl`**：在高吞吐日志/文件导出中制造严重性能瓶颈。
2. **批处理程序忘记解除 `tie()`**：频繁读写标准输入输出时每次读都触发无谓的刷新。
3. **崩溃前未刷新普通缓冲输出**：致命故障日志应走无缓冲 `std::cerr` 或显式 `flush()`，防止信息丢在用户态缓冲里。

## Embedded 边界与规范

- **日志缓冲策略**：嵌入式 UART/RTT 日志同样遵循“常规行攒批异步发出、Panic/HardFault 时同步直出刷空”的原则。
- **SHOULD**：所有常规换行统一使用 `'\n'`（或 C++23 `std::println()`），禁止在循环内使用 `std::endl`。
- **SHOULD**：纯批处理读取场景可通过 `std::cin.tie(nullptr)` 解除绑定提升吞吐。

## 可编译 Lab

- 主 Lab：[examples/day-110/main.cpp](../examples/day-110/main.cpp)
- 练习：[examples/day-110/exercise-01.cpp](../examples/day-110/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-110/main.cpp -o day110 && ./day110
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-110/exercise-01.cpp -o day110-ex01 && ./day110-ex01
```

**练习任务**：说明在高频日志文件导入工具里解除 `std::cin.tie(nullptr)` 的收益，以及为何 `std::cerr` 默认 `unitbuf`。

## 自测与设计题

1. `std::endl` 和 `'\n'` 在底层行为上有什么本质差异？
2. 为什么 `std::cout << "Enter: "; std::cin >> x;` 不写 `std::endl` 也能保证提示词先显示？
3. **设计题**：为一个嵌入式设备设计两级日志刷新策略（常规运行日志 vs 断言/Fault 崩溃日志），说明缓冲大小、刷新时机与中断安全边界。

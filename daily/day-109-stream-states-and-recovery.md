# Day 109 · Stream States & Recovery：流状态机与输入错误恢复

> **一句话结论**：提取失败会置位 `failbit` 并把非法字符留在缓冲区；恢复输入必须先 `clear()` 复位状态位，再 `ignore()` 丢弃残留字符，否则会陷入静默失败或死循环。

## 核心概念与代码

C++ 流维护四个状态位：`goodbit`（正常）、`eofbit`（到达末尾）、`failbit`（格式错误/可恢复逻辑失败）、`badbit`（底层严重错误）。布尔上下文 `if (in >> x)` 返回 `!in.fail()`（覆盖 `failbit` 和 `badbit`）。

- 一旦流进入非 `good()` 状态，后续所有读写都会被**静默跳过**；
- 导致失败的非法字符依然残留在缓冲区中，必须同时执行 `clear()` 和 `ignore()`。

```cpp
#include <iostream>
#include <limits>

bool TryReadInt(std::istream& in, int& out) {
    if (in >> out) {
        return true;
    }
    in.clear(); // 1) 复位 failbit
    in.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); // 2) 清空错误行
    return false;
}
```

## C vs Modern C++

```cpp
// C：scanf 返回值容易漏查，残留非法输入同样导致循环卡死
int x = 0;
scanf("%d", &x); // 未检查返回值，也无类型安全

// Modern C++：强类型提取 + 状态机显式恢复
int value = 0;
const bool ok = TryReadInt(input, value);
```

## 常见坑

1. **只写 `clear()` 不写 `ignore()`**：下一次循环立即再次读到同一非法字符，陷入死循环。
2. **用 `>>` 读取含空格整行**：`>>` 遇空白即停；应改用 `std::getline(in, line)`。
3. **`>>` 后紧接 `std::getline` 读到空行**：残留的 `'\n'` 被 `getline` 立刻消费，需先用 `in >> std::ws` 跳过空白。

## Embedded 边界与规范

- **避免在 MCU 上使用重型 `<iostream>`**：标准流带 locale/虚函数表与较大 Flash/RAM 占用；在资源受限的固件中应将流式解析限定在 Host 工具/测试端，板端优先使用 `<charconv>` 或定长状态机解析器。
- **MUST**：每次提取外部输入后检查流状态（`if (in >> x)`），禁止默认假设解析成功。
- **SHOULD**：在 `>>` 与 `std::getline` 混用处显式处理前导换行符（如 `std::ws`）。

## 可编译 Lab

- 主 Lab：[examples/day-109/main.cpp](../examples/day-109/main.cpp)
- 练习：[examples/day-109/exercise-01.cpp](../examples/day-109/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-109/main.cpp -o day109 && ./day109
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-109/exercise-01.cpp -o day109-ex01 && ./day109-ex01
```

**练习任务**：在 `exercise-01.cpp` 中去掉 `std::ws` 观察 `cmd` 变成空字符串的现象，再恢复 `std::ws` 确认行为。

## 自测与设计题

1. `in >> x` 失败后，为什么只调用 `in.clear()` 无法摆脱死循环？
2. `failbit` 和 `badbit` 的语义严重程度有什么区别？
3. **设计题**：为一个串口命令行测试工具设计整行读取 + 整数参数解析函数，说明遇到超长行、非法字母和空行时的状态复位策略。

# Day 85 · Enumerations Inside Classes：把状态域绑定到类型边界

> **一句话结论**：掌握类内强类型枚举（`enum class`）与固定底层类型（如 `: std::uint8_t`）的用法，并在外部原始字节/寄存器进入类型边界时用 `std::optional` 做显式校验。

## 核心概念与代码

传统 C `enum` 有三个隐患：枚举名污染外围作用域、隐式转换成 `int`（容易把两个不相关的状态混传）、底层宽度随编译器实现漂移。

把 `enum class` 放进类内部并固定底层类型，可以同时获得：

1. **命名归属明确**：`Modem::State::Online`、`DmaChannel::Status::Fault` 自带语义上下文。
2. **禁止隐式整型混用**：`Modem::State` 无法误传给期望 `DmaChannel::Status` 或 `int` 的函数。
3. **入口边界集中校验**：外部原始字节（如来自协议帧或硬件寄存器）只能通过 `DecodeState(std::uint8_t)` / `Parse(std::uint8_t)` 进入系统，非法值返回 `std::nullopt`，而不是用 `static_cast<State>(raw)` 制造“非法枚举值”。

```cpp
#include <cstdint>
#include <optional>

class Modem {
public:
    enum class State : std::uint8_t {
        Offline = 0U,
        Registering = 1U,
        Online = 2U
    };

    [[nodiscard]] static std::optional<State> DecodeState(std::uint8_t raw) noexcept {
        switch (raw) {
            case 0U: return State::Offline;
            case 1U: return State::Registering;
            case 2U: return State::Online;
            default: return std::nullopt;
        }
    }

    [[nodiscard]] static const char* ToString(State s) noexcept {
        switch (s) {
            case State::Offline: return "offline";
            case State::Registering: return "registering";
            case State::Online: return "online";
        }
        return "invalid";
    }
};
```

**阅读检查**：`ToString(State)` 中故意没有写 `default:` 分支，这样将来新增一个枚举值时，编译器（`-Wall`/`-Wswitch`）会立刻提醒你漏处理分支；同时在 `switch` 后保留兜底 `return "invalid";` 避免未定义行为。

> **边界小注**：**Parse, Don't Validate**：与其在业务函数里到处写 `if (raw > 2) return ERR;`，不如在边界处一次解析成 `Modem::State`，内部所有函数直接信任该强类型。

## C vs Modern C++

```cpp
// C 风格：全局宏/非限定 enum，容易重名且任意整数都能强转混入
typedef enum {
    STATE_OFFLINE = 0,
    STATE_ONLINE = 2
} modem_state_t;

void handle_state(int s); // 调用方传入 99 也不会报编译错
```

```cpp
// Modern C++：强类型作用域 + 固定宽度 + 入口 std::optional 拒绝非法值
auto s = Modem::DecodeState(2U);   // 含 State::Online
auto bad = Modem::DecodeState(9U); // std::nullopt，非法值被挡在边界外
```

## 常见坑

1. **直接 `static_cast<State>(raw)`**：把越界整数塞进枚举变量，破坏内部 `switch` 的穷举假设。
2. **省略底层类型**：不同平台/ABI 下默认枚举宽度不一致，影响跨平台协议结构体布局。
3. **滥用 `default:` 吞掉新增枚举值**：以后加了新状态，旧 `switch` 静默走进 `default`，编译期零提示。

## Embedded 边界与规范

- **精确控制结构体大小**：指定 `: std::uint8_t` 后，枚举只占 1 字节，适合放在 RAM 敏感的状态数组、事件队列或报文结构体中。
- **防范硬件寄存器/线路噪声**：来自 UART、CAN 或 DMA 寄存器的字节值可能出现未定义保留位（如 `0x07`、`0xFF`）。绝不能直接 `static_cast<Status>(raw)`，必须经过 `Parse(raw)` 拦截并记录故障/拒绝处理。
- **日志友好性**：集中提供 `static const char* ToString(State) noexcept`，无需在堆上分配 `std::string`，在嵌入式日志与断言中零分配输出状态名。

### 编码规范

- **MUST**：类内状态域优先使用 `enum class` 并显式指定固定底层类型（如 `: std::uint8_t`）。
- **MUST**：不可信原始整数（协议/寄存器/IPC）必须通过 `Decode` / `Parse` 校验函数转换，禁止裸 `static_cast` 直接进入业务层。
- **SHOULD**：枚举 `switch` 尽量省略 `default:`，借助 `-Wswitch` 让编译器检查穷举性，并在 `switch` 外保留安全的兜底返回。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-085/main.cpp](../examples/day-085/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-085/main.cpp -o day85
./day85
```

观察重点：

- `Modem::DecodeState(2U)` 返回 `Modem::State::Online`；
- `Modem::DecodeState(9U)` 返回 `std::nullopt`，非法值在边界被拒绝。

### Exercise 01

源码：[examples/day-085/exercise-01.cpp](../examples/day-085/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-085/exercise-01.cpp -o day85-ex01
./day85-ex01
```

**练习任务**：给 `DmaChannel::Status` 增加一个新状态 `Cancelled = 4U`，先不修改 `Parse`，再尝试补一个 `ToString(Status)` 并观察 `-Wswitch` 编译告警如何帮助你定位遗漏分支。

## 自测与设计题

1. 相比传统 `enum`，`enum class State : std::uint8_t` 解决了哪三个具体问题？
2. 为什么在 `ToString(State)` 中“不写 `default` 并在 `switch` 后兜底返回”通常比“直接写 `default:`”更利于维护？

**设计题**：为一个电池管理模块 `BatteryCharger` 设计类内状态枚举（如 `Idle`、`Precharge`、`FastCharge`、`Full`、`Fault`）以及来自 I2C 寄存器的解码接口，要求拦截保留位值、零堆分配日志输出、并给出边界测试点。

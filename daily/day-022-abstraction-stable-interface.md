# Day 22 · 抽象：稳定接口与隐藏实现

> **一句话结论**：Abstraction 的核心不是“多写一层 class”，而是把稳定能力暴露给调用者，把可能变化的实现藏起来。

## 核心概念与代码

### 先用白话建立概念

- **抽象**：保留调用者所需语义的模型。
- **实现细节**：可在边界内部替换的做法。

### 跟着本课实验走一遍

1. 从会话调用发送能力。
2. 查看接口约定。
3. 换成 fake 实现。
4. 验证上层无需知道具体硬件。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

Abstraction 的核心不是“多写一层 class”，而是把稳定能力暴露给调用者，把可能变化的实现藏起来。ModemSession 需要的是 Send/Receive 能力，而不是 UART 寄存器、DMA channel 或 ring-buffer layout。

好的抽象边界有三个特征：调用点只表达业务意图；内部表示可改变而不迫使调用者修改；约束在边界内集中维护。例如 Transport 从 polling UART 换成 DMA UART，只要契约不变，ModemSession 就不应改变。

抽象也不等于继承。函数、class、template、concept、type-erasure 都能形成抽象。今天使用简单的 class/interface 思维；继承会在后续章节系统学习。

“隐藏实现”也不是机械增加 getter/setter。RingBuffer 若直接暴露 write_index，调用者可以破坏 invariant；更好的 API 是 Push()/Pop()/Size()，让索引环绕规则只存在一处。

## C vs Modern C++

```c
int modem_send(void* uart, const unsigned char* data,
unsigned int len, int timeout_ms);
```

调用者必须知道 uart handle、裸 buffer/length 配对、timeout 单位和错误码约定。

```cpp
enum class Status { kOk, kTimeout, kIoError, kInvalidArgument };
struct SendOptions {
  std::chrono::milliseconds timeout{1000};
};
class Transport {
public:
  virtual ~Transport() = default;
  virtual Status Send(std::span<const std::byte> data, const SendOptions& options) = 0;
};
```

## 常见坑

- 误以为引入接口就自动实现解耦合：若接口依然透传底层描述符，耦合并未消除。

- Getter/Setter 泛滥：private + 全量可写 setter 仍可能破坏 invariant；优先暴露业务动作。

- 过度抽象：没有变化轴、测试边界或契约价值时，不要机械创建五层 wrapper。

## Embedded 边界与规范

SHOULD：接口尽量小。 只暴露调用者真正需要的 API，实现细节保持 private。
MUST：避免可写全局状态。 硬件实例、缓冲区和状态应封装或显式注入。
MUST/SHOULD：显式表达意图。 状态用 enum class，时间/长度用有单位的类型或名称。

违反规范

```cpp
extern int g_uart_port;
class Modem {
public:
  int uart_fd;
  unsigned char* rx_buf;
  int Send(unsigned char* p, int n, int timeout);
};
```

推荐写法

```cpp
class ModemSession {
public:
  explicit ModemSession(Transport& transport) : transport_(transport) {}
  Status Execute(std::string_view command, std::chrono::milliseconds timeout);

private:
  Transport& transport_;  // borrowed, non-owning
};
```
嵌入式注意：抽象层不能成为“性能免责层”。硬实时路径仍需审计 virtual dispatch、动态分配、锁、日志和最坏执行时间。不要为了架构漂亮而增加无法证明价值的层次。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-022/main.cpp`](../examples/day-022/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 列一张表：波特率寄存器位置可隐藏，最大发送长度不可隐瞒；各写出一个理由。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

目标：实现一个不依赖真实 UART 的 ModemSession，并证明 transport 实现可替换。

完整源码：[main.cpp](../examples/day-022/main.cpp)。

```cpp
#include <cassert>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <span>
#include <string_view>

using namespace std::chrono_literals;

enum class Status { kOk, kTimeout, kIoError, kInvalidArgument };
struct SendOptions {
  std::chrono::milliseconds timeout{1000ms};
};

class Transport {
public:
  virtual ~Transport() = default;
  virtual Status Send(std::span<const std::byte> data, const SendOptions& options) = 0;
};

class FakeTransport final : public Transport {
public:
  Status Send(std::span<const std::byte> data, const SendOptions& options) override {
    if (data.empty()) return Status::kInvalidArgument;
    if (options.timeout <= 0ms) return Status::kTimeout;
    ++send_count_;
    last_size_ = data.size();
    return Status::kOk;
  }

  [[nodiscard]] std::size_t SendCount() const {
    return send_count_;
  }
  [[nodiscard]] std::size_t LastSize() const {
    return last_size_;
  }

private:
  std::size_t send_count_{0};
  std::size_t last_size_{0};
};

class ModemSession {
public:
  explicit ModemSession(Transport& transport) : transport_(transport) {}

  Status Execute(std::string_view command, std::chrono::milliseconds timeout) {
    if (command.empty()) return Status::kInvalidArgument;
    const auto* begin = reinterpret_cast<const std::byte*>(command.data());
    const std::span<const std::byte> bytes{begin, command.size()};
    return transport_.Send(bytes, SendOptions{.timeout = timeout});
  }

private:
  Transport& transport_;
};

int main() {
  FakeTransport transport;
  ModemSession modem{transport};
  const Status status = modem.Execute("AT+CSQ\r\n", 500ms);
  assert(status == Status::kOk);
  std::cout << "send_count=" << transport.SendCount() << ", bytes=" << transport.LastSize() << '\n';
  return 0;
}
```

在仓库根目录运行：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-022/main.cpp -o /tmp/day-022
/tmp/day-022
```

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 抽象等于把所有细节藏起来吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

不是；会影响正确使用或资源预算的性质必须公开，隐藏它们只会制造隐含依赖。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

Q1：ModemSession 返回 UartDmaDescriptor 是好的抽象吗？
答：通常不是，它泄漏底层 UART/DMA 实现，使替换 transport 时上层也必须变化。

Q2：为什么 std::span<const std::byte> 比 const uint8_t* + size_t 更适合借用 buffer？
答：pointer 与长度绑定成非拥有 view，const 表达只读借用，减少错配；但底层生命周期仍必须由调用者保证。

今日完成标准：你能在自己的项目中画出一条边界，并回答“接口承诺什么、实现隐藏什么、谁拥有资源、哪些约束必须由类型表达”。

Day 23：继续 Chapter 4，进入 Reuse——什么时候复用标准库/第三方库，什么时候自己实现，以及嵌入式项目如何评估依赖成本。

### 对照现有资料库

- [需求与约束贯穿实验](<../docs/engineering-learning-path.md>)。
- [系统架构资料：进阶对照](<../references/system-design-notes/content/33. Cpp System Architecture/index.zh.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

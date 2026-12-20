# Day 26 · 设计取舍、变化管理与稳定边界

> **一句话结论**：稳定边界不等于抽象越多越好。

## 核心概念与代码

### 先用白话建立概念

- **变化轴**：可能独立变化的一类需求。
- **取舍**：收益与代价的共同选择。

### 跟着本课实验走一遍

1. 找到 transport 注入位置。
2. 追踪发送到具体实现。
3. 检查发送长度和状态。
4. 列出替换实现需要改的文件。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

稳定边界不等于抽象越多越好。 抽象的价值是隔离真正可能变化的东西。嵌入式系统常见变化轴包括 UART/USB/SPI transport、RTOS/裸机、modem vendor、板级 MMIO、日志后端与 timeout 策略。

让依赖指向更稳定的一侧。 业务层依赖“发送命令”的能力，而不是 UART 寄存器布局：Application → ModemSession → ITransport → UartTransport → BSP。

策略与机制分离。 重试次数与等待时长属于策略；如何将字节写入 UART 属于机制。

设计是权衡取舍。 虚接口便于运行时替换但存在间接调用；模板可以静态绑定但可能增加编译依赖和代码膨胀。应依据 Flash/RAM、实时性、测试和维护成本选择。

## C vs Modern C++

```c
int modem_send(int type, const char* data, int len) {
if (type == 0) return uart_send(data, len);
if (type == 1) return usb_send(data, len);
return -1;
}
```

上层依赖具体的传输类型，每新增一种传输实现都要修改核心函数。

```cpp
class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Send(std::span<const std::byte> data, std::chrono::milliseconds timeout) = 0;
};
```

```cpp
class ModemSession {
public:
  explicit ModemSession(ITransport& transport) : transport_{transport} {}

private:
  ITransport& transport_;  // borrowed, non-owning
};
```

## 常见坑

- 为了低耦合制造几十个接口——抽象也有成本。

- 把依赖注入等同于 shared_ptr——DI 与 ownership 是两个问题。

- 接口隐藏实时风险——漂亮的 Send() 若无限阻塞或分配内存仍不合格。

## Embedded 边界与规范

- MUST：平台差异集中隔离，BSP/MMIO/RTOS/vendor API 不泄漏到业务层。

- SHOULD：接口保持小而稳定，不为“以后也许会用”提前增加 API。

- MUST：所有权和借用明确。非空借用优先使用引用，不因依赖注入而滥用 shared_ptr。

违反规范

```cpp
std::shared_ptr<UartDriver> g_uart;
class Modem {
public:
  int Send(const char* p, int n, bool retry, bool log) {
    return g_uart->Write(p, n);
  }
};
```

推荐写法

```cpp
struct SendOptions {
  std::chrono::milliseconds timeout{1000};
  std::uint8_t max_retries{0};
};
```

```cpp
class ModemSession {
public:
  explicit ModemSession(ITransport& transport) : transport_{transport} {}
  Status Send(std::span<const std::byte> data, const SendOptions& options);

private:
  ITransport& transport_;
};
```

嵌入式注意：抽象不能掩盖无界等待或 heap allocation。硬实时路径必须能审计最坏执行时间和内存行为。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-026/main.cpp`](../examples/day-026/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 为 UART 与 fake 写下相同契约，再比较两者的阻塞与错误路径；结果相同不代表资源成本相同。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实现可在 UART 与 Fake transport 之间替换的发送层，发送路径不动态分配。

完整源码：[main.cpp](../examples/day-026/main.cpp)。

```cpp
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>

using namespace std::chrono_literals;

enum class Status { kOk, kTimeout, kIoError, kInvalidArgument };

class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Send(std::span<const std::byte> data, std::chrono::milliseconds timeout) = 0;
};

class FakeTransport final : public ITransport {
public:
  Status Send(std::span<const std::byte> data, std::chrono::milliseconds timeout) override {
    if (timeout <= 0ms || data.size() > last_frame_.size()) {
      return Status::kInvalidArgument;
    }
    for (std::size_t i = 0; i < data.size(); ++i) {
      last_frame_[i] = data[i];
    }
    last_size_ = data.size();
    return Status::kOk;
  }

  [[nodiscard]] std::size_t LastSize() const {
    return last_size_;
  }

private:
  std::array<std::byte, 64> last_frame_{};
  std::size_t last_size_{0};
};

struct SendOptions {
  std::chrono::milliseconds timeout{1000ms};
};

class ModemSession {
public:
  explicit ModemSession(ITransport& transport) : transport_{transport} {}

  Status Send(std::span<const std::byte> command, const SendOptions& options) {
    if (command.empty()) return Status::kInvalidArgument;
    return transport_.Send(command, options.timeout);
  }

private:
  ITransport& transport_;
};

int main() {
  FakeTransport transport;
  ModemSession modem{transport};
  constexpr std::array command{std::byte{'A'}, std::byte{'T'}, std::byte{'\r'}};
  const Status status = modem.Send(command, SendOptions{500ms});
  assert(status == Status::kOk);
  assert(transport.LastSize() == command.size());
  std::cout << "Sent " << transport.LastSize() << " bytes successfully\n";
  return 0;
}
```

在仓库根目录运行：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-026/main.cpp -o /tmp/day-026
/tmp/day-026
```

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 虚接口是不是永远比模板更灵活？

<details>
<summary>辨析题参考答案与通过依据</summary>

它便于运行期替换，但也有间接调用与生命周期成本；模板适合某些编译期配置，需看需求。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

- 为什么把 UART/MMIO 类型直接暴露给 ModemSession 会扩大硬件变化的影响范围？

- ITransport 虚接口与模板静态注入都可工作时，你会收集哪些证据再决定？

今日完成标准：能够指出系统中的一个变化轴，建立稳定边界，并明确说明该抽象的成本，而不只是说“这样更面向对象”。
下一节 Day 27：Chapter 4 收束——从需求、抽象、复用到可演进设计，为 Chapter 5 Designing with Classes 建立过渡。

### 对照现有资料库

- [需求与约束贯穿实验](<../docs/engineering-learning-path.md>)。
- [系统架构资料：进阶对照](<../references/system-design-notes/content/33. Cpp System Architecture/index.zh.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

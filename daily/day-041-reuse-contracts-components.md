# Day 41 · 复用始于稳定契约

> **一句话结论**：上层 PacketSender 不需要知道 UART 寄存器、DMA channel 或 Linux fd。

## 核心概念与代码

### 先用白话建立概念

- **稳定契约**：不同实现都遵守的输入输出约定。
- **复用**：在新场景保持同一语义。

### 跟着本课实验走一遍

1. 正常 packet 进入 sender。
2. 检查 sink 记录长度。
3. 再沿空输入与无效超时分支。
4. 核对错误类别。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

### 复用的第一条件：依赖稳定抽象

```cpp
class IByteSink {
public:
  virtual ~IByteSink() = default;
  virtual Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) = 0;
};
```

上层 PacketSender 不需要知道 UART 寄存器、DMA channel 或 Linux fd。

### 可复用组件应拥有自己的 invariant

```text
PacketSender contract
- 输入 payload 不得为空
- frame 大小有固定上限
- Write 必须显式 timeout
- 不拥有底层 sink
```

contract 越清楚，组件越容易在新环境复用。

### 复用 ≠ 泛化一切

不要一开始就设计“万能 TransportFramework”。先提取真实变化点：数据输出 contract、buffer 上限、timeout、错误模型。过早的过度泛化容易将具体的平台实现细节误暴露为公共接口。

### 依赖方向

推荐：

```text
Application -> Reusable Component -> Small Contract <- Platform Adapter
```

而不是：

```text
Reusable Component -> STM32 HAL / RTOS global / Linux fd
```

## C vs Modern C++

C 项目常通过 function pointer 做可替换后端：

```c
struct byte_sink {
  int (*write)(void* ctx, const unsigned char* data, size_t size,
               unsigned int timeout_ms);
  void* ctx;
};
```

这是有效的 contract 思维，但类型与 lifetime 约束主要靠约定。

Modern C++ 可把 contract、borrow 与单位表达得更清楚：

```cpp
class PacketSender {
public:
  explicit PacketSender(IByteSink& sink) : sink_(sink) {}

private:
  IByteSink& sink_;  // required non-owning dependency
};
```

重点不是“C++ 比 C 高级”，而是让调用点直接读出 contract 与 lifetime 意图。

## 常见坑

1. **把复用理解为复制代码到 common/**：目录位置不会自动产生稳定 contract。
2. **为了通用暴露所有底层能力**：接口越大，平台耦合通常越强。
3. **复用组件自己创建硬件/线程资源**：ownership 和测试边界会迅速变模糊。

## Embedded 边界与规范

### MUST：可复用组件不得偷偷依赖可写全局状态

错误：

```cpp
extern UartDriver g_uart;

class PacketSender {
public:
  Status Send(std::span<const std::uint8_t> data) {
    return g_uart.Write(data, 100);
  }
};
```

推荐：

```cpp
class PacketSender {
public:
  explicit PacketSender(IByteSink& sink) : sink_(sink) {}

private:
  IByteSink& sink_;
};
```

### MUST：阻塞 contract 显式表达 timeout 与单位

错误：

```cpp
Status Send(Data data, int timeout);
```

推荐：

```cpp
Status Send(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout);
```

### SHOULD：公共接口只暴露真正稳定的最小能力

不要为了“以后可能用到”把 DMA、IRQ、fd、RTOS handle 泄漏进通用接口。

这些规则延续规范中的读者优先、显式意图、小接口、避免可写全局状态与阻塞 API 显式 timeout。辅教材明确要求代码可读、意图显式，并优先静态检查。 

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-041/main.cpp`](../examples/day-041/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 为刚好达到容量上限的输入补测试；先根据现有容量约定给出预期。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实验：`examples/day-041/main.cpp`

目标：实现一个与具体 UART 无关的 `PacketSender`，通过小型 `IByteSink` contract 同时支持生产 adapter 与测试 fake。

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic \
  examples/day-041/main.cpp -o day041
./day041
```

### 修复违规代码

```cpp
UartDriver* g_uart;

class Protocol {
public:
  bool Send(const uint8_t* p, int len) {
    return g_uart->Write(p, len, 1000) == 0;
  }
};
```

要求：

1. 去掉可写全局依赖；
2. 明确 borrow/ownership；
3. 用 `std::span` 表达 buffer；
4. timeout 使用带单位类型；
5. 用项目统一 Status，而不是把所有错误压成 bool。

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 复制一段代码到另一个项目算稳定复用吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

只能算代码搬运；若语义、依赖和资源约束不清楚，复制后仍容易出现分叉与错误。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

### Q1

为什么 `PacketSender(IByteSink&)` 比内部直接访问 `g_uart` 更容易复用和测试？

### Q2

设计 reusable component 时，为什么“最小稳定 contract”通常比“功能最全接口”更重要？

**答案要点：**依赖注入让平台实现可替换并显式表达 borrow；小 contract 减少耦合、变化传播和测试组合数量。

### 对照现有资料库

- [模式选型工作坊](<../patterns/engineering-workshop.md>)。
- [复用契约章末评审](<../docs/chapter-06-review.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

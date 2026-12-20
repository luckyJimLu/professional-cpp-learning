# Day 40 · Mixin 类

> **一句话结论**：一个简单 mixin 可以只提供一项正交能力：。

## 核心概念与代码

### 先用白话建立概念

- **mixin**：组合附加行为的类型技术。
- **模板实例化**：为具体类型生成模板实体。

### 跟着本课实验走一遍

1. 找到追踪类型包裹的发送实现。
2. 连续发送两次。
3. 检查追踪和底层发送各发生两次。
4. 换 fake 验证语义。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

### 1. Mixin 是“加入行为”，不是“建立分类”

一个简单 mixin 可以只提供一项正交能力：

```cpp
class TxCounterMixin {
public:
  [[nodiscard]] std::size_t TxCount() const {
    return tx_count_;
  }

protected:
  void RecordTx() {
    ++tx_count_;
  }

private:
  std::size_t tx_count_{0};
};
```

concrete type 使用它：

```cpp
class UartTransport final : private TxCounterMixin {
public:
  using TxCounterMixin::TxCount;

  Status Write(std::span<const std::uint8_t> data) {
    if (data.empty()) {
      return Status::kInvalidArgument;
    }
    RecordTx();
    return Status::kOk;
  }
};
```

这里 `UartTransport` 并不是业务意义上的 `TxCounterMixin`；继承只是受控地复用一小块行为。

### 2. Mixin 应小、正交、依赖少

适合 mixin 的候选能力通常具有这些特点：

```text
- 行为单一
- 状态很少或无状态
- 不拥有复杂资源
- 不需要独立运行时身份
- 不要求运行时替换
```

例如计数、轻量检查、编译期 instrumentation 比“完整 Logger/Driver/Queue”更像 mixin。

### 3. Template mixin 可以在编译期组合能力

```cpp
template <typename Derived>
class HealthCheckMixin {
public:
  [[nodiscard]] bool Healthy() const {
    const auto& self = static_cast<const Derived&>(*this);
    return self.ErrorCount() == 0U;
  }
};
```

派生类提供约定接口：

```cpp
class Modem final : public HealthCheckMixin<Modem> {
public:
  [[nodiscard]] std::size_t ErrorCount() const {
    return error_count_;
  }

private:
  std::size_t error_count_{0};
};
```

这类 CRTP 风格可以避免 runtime virtual dispatch，但代价是要求在编译期满足隐含/显式 contract。

### 4. Mixin 与 runtime polymorphism 解决不同问题

```text
virtual interface:
  目标：运行时通过共同 contract 替换对象

mixin:
  目标：编译期给 concrete type 组合一小块行为

composition:
  目标：对象拥有/借用另一个对象并委托工作
```

不要因为 mixin 可以避免 virtual 就机械替换所有接口。

### 5. 嵌入式中要关注代码体积与可预测性

模板 mixin 可能为多个 concrete type 生成实例化代码。对于 MCU 项目，应配合 map file、size report 和 LTO 检查，而不是假设“模板一定零成本”。

## C vs Modern C++

### C：宏或 helper 函数注入重复行为

```c
#define RECORD_TX(counter) (++(counter))

struct uart_transport {
  unsigned int tx_count;
};
```

或者：

```c
static inline void record_tx(unsigned int* counter) {
  ++(*counter);
}
```

优点是直接；缺点是宏缺乏类型边界，状态与行为的关系主要靠约定。

### Modern C++：受控 mixin

```cpp
class TxCounterMixin {
protected:
  void RecordTx() {
    ++tx_count_;
  }

public:
  [[nodiscard]] std::size_t TxCount() const {
    return tx_count_;
  }

private:
  std::size_t tx_count_{0};
};
```

然后由 concrete type 选择性暴露 API。

核心优势并非代码更加简短，而是：

> mixin 把一项正交行为封装在类型系统中，并限制可访问边界。

## 常见坑

1. **把 mixin 当成新的万能继承模式**  
   如果 mixin 开始拥有大量状态、线程、锁和资源，它已经偏离“小行为组合”。

2. **CRTP contract 隐藏在模板报错里**  
   使用清晰命名、concept 或静态断言让要求尽早暴露。

3. **假设模板组合一定没有成本**  
   嵌入式工程仍要检查 flash、RAM、实例化数量和实时路径。

## Embedded 边界与规范

### SHOULD：Mixin 保持无状态或小状态

错误写法：

```cpp
class LoggingMixin {
protected:
  std::vector<std::string> logs_;
  FileHandle file_;
  Mutex mutex_;
};
```

它拥有复杂资源、动态内存和同步状态，更像独立对象。

推荐写法：

```cpp
class TxCounterMixin {
protected:
  void RecordTx() {
    ++tx_count_;
  }

private:
  std::size_t tx_count_{0};
};
```

### MUST：Mixin 对派生类的要求必须可读

错误写法：

```cpp
template <typename T>
class RetryMixin {
public:
  void Retry() {
    static_cast<T*>(this)->DoSomethingMagic();
  }
};
```

推荐至少使用清晰命名，并在现代代码中用 concept/约束表达要求：

```cpp
template <typename T>
concept HasErrorCount = requires(const T& value) {
                          { value.ErrorCount() } -> std::convertible_to<std::size_t>;
                        };
```

### SHOULD：需要运行时替换、ownership 或复杂资源时优先 composition

错误方向：

```cpp
class Modem : public LoggerMixin, public QueueMixin, public UartMixin {};
```

推荐：

```cpp
class Modem {
public:
  Modem(UartDriver& uart, ILogger& logger) : uart_(uart), logger_(logger) {}

private:
  UartDriver& uart_;
  ILogger& logger_;
};
```

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-040/main.cpp`](../examples/day-040/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 给追踪层增加一个只读查询而不改变发送逻辑，预期所有原有发送测试仍通过。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实验文件：

```text
examples/day-040/main.cpp
```

实验使用一个小型 `TxCounterMixin` 给两个 concrete transport 加入发送计数能力，同时保留 `ITransport` 作为运行时 contract：

```text
ITransport <--------- UartTransport
                         |
                         +-- private TxCounterMixin

ITransport <--------- FakeTransport
                         |
                         +-- private TxCounterMixin
```

这样可以清楚看到：

- `ITransport` 负责 runtime substitution；
- `TxCounterMixin` 负责 compile-time behavior reuse；
- `ModemSession` 仍只借用 `ITransport&`；
- 没有 heap allocation；
- 阻塞发送仍显式携带 timeout。

编译：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic \
  examples/day-040/main.cpp -o day040
./day040
```

### 修复违规代码

重构：

```cpp
class DriverMixin {
protected:
  std::vector<std::uint8_t> rx_buffer_;
  Mutex mutex_;
  virtual int ReadHardware() = 0;
};

class Modem : public DriverMixin {};
```

要求：

1. 把硬件资源和 buffer ownership 移入明确的 driver/component；
2. 如果只需要轻量统计，拆成独立小 mixin；
3. 实时路径避免无界动态分配；
4. blocking read 显式提供 timeout；
5. 说明哪些能力需要 runtime interface，哪些只需要 compile-time reuse。

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** mixin 是任何附加功能的默认答案吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

不是；普通组合更容易理解时优先组合，模板继承只在收益明确且成本可解释时采用。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

### Q1

`ITransport` 与 `TxCounterMixin` 分别解决什么问题？为什么它们可以同时存在？

### Q2

什么时候应该把一个候选 mixin 改成 composition？

**答案要点：**

- `ITransport` 是运行时可替换 contract；`TxCounterMixin` 是编译期复用的小型正交行为；
- 当能力拥有复杂资源/ownership、需要独立生命周期、运行时替换、同步或大量状态时，composition 通常更清晰。

---

### 对照现有资料库

- [拥有、借用与对象协作](<../patterns/ownership-and-smart-pointers.md>)。
- [模式选型：先看无模式基线](<../patterns/engineering-workshop.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

### 今日 Code Review 快检
- [ ] mixin 是否只承担一个可命名的小行为
- [ ] 是否无状态或只有小型、有界状态
- [ ] 是否隐藏了 heap / mutex / file / device ownership
- [ ] 对 Derived 的要求是否明确可读
- [ ] runtime substitution 是否仍由明确 interface 负责
- [ ] 实时路径是否避免无界动态分配
- [ ] blocking API 是否显式 timeout
- [ ] 是否检查模板实例化对 flash / RAM 的影响

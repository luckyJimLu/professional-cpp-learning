# Day 36 · has-a 与 is-a 的边界

> **一句话结论**：ModemSession 并不是 Transport 的一种。

## 核心概念与代码

### 先用白话建立概念

- **转发**：把请求交给内部协作者。
- **装饰**：保持接口并附加行为。

### 跟着本课实验走一遍

1. 请求进入 tracing wrapper。
2. 追踪计数增加。
3. 转发 UART。
4. 核对外层计数、底层计数和波特率。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

### Has-a：组合表达“我使用它”

```cpp
class ModemSession {
public:
  explicit ModemSession(ITransport& transport) : transport_(transport) {}

private:
  ITransport& transport_;
};
```

这里的语义是：

```text
ModemSession uses-a / has-a ITransport
```

ModemSession 并不是 Transport 的一种。

### Is-a：继承表达“我就是这种抽象”

```cpp
class UartTransport final : public ITransport {
public:
  Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) override;
};
```

这里的语义是：

```text
UartTransport is-a ITransport
```

### 边界判断：先问“能否替换”

不要先问：

> 继承能不能让我少写几行代码？

应该先问：

> 任何需要 ITransport 的地方，UartTransport 是否都能自然满足同一个 contract？

如果答案只是“它内部刚好用到了 UART”，那更可能是 has-a。

### 组合 + delegation

组合并不意味着把所有实现复制一遍。

```cpp
class BufferedTransport final : public ITransport {
public:
  explicit BufferedTransport(ITransport& inner) : inner_(inner) {}

  Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) override {
    return inner_.Write(data, timeout);
  }

private:
  ITransport& inner_;
};
```

这里 `BufferedTransport` 对外仍是 ITransport，但内部对另一个 transport 使用 has-a/delegation。

## C vs Modern C++

### C：结构体嵌套 + 函数

```c
struct uart {
  unsigned int baudrate_bps;
};

struct modem {
  struct uart* uart;
};
```

关系是明确的组合/借用，但 contract 容易散落在函数命名中。

### Modern C++：用类型区分关系

```cpp
class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) = 0;
};

class UartTransport final : public ITransport {
  // is-a
};

class ModemSession {
public:
  explicit ModemSession(ITransport& transport) : transport_(transport) {}

private:
  ITransport& transport_;  // has-a / uses-a
};
```

继承与组合在代码中承载着不同的设计语义，绝非同一种代码复用的替代手段。

## 常见坑

1. **为了复用实现就继承**  
   结果 hierarchy 表达了错误语义。

2. **把 composition 理解成性能更差**  
   是否有实际成本必须测量，不能凭结构猜测。

3. **组合后继续暴露成员全部接口**  
   `GetUart().ConfigureDma()` 之类调用会重新击穿抽象边界。

## Embedded 边界与规范

### SHOULD：关系不明确时优先组合

错误写法：

```cpp
class Modem : public UartDriver {
  // 只是因为 Modem 内部需要 UART
};
```

推荐写法：

```cpp
class Modem {
public:
  explicit Modem(UartDriver& uart) : uart_(uart) {}

private:
  UartDriver& uart_;
};
```

### MUST：接口保持小

如果基类只为了让派生类拿到一堆内部工具函数，它可能不是一个真实抽象。

### MUST：组合仍需明确 ownership

```cpp
UartDriver& uart_;  // borrow
```

和：

```cpp
std::unique_ptr<UartDriver> uart_;  // owner
```

含义完全不同。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-036/main.cpp`](../examples/day-036/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 增加一次发送，预期两个计数都增加；只增加日志而忘记转发属于功能错误。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实验文件：

```text
examples/day-036/main.cpp
```

实验展示三种关系：

```text
UartTransport  is-a   ITransport
ModemSession   uses-a ITransport
TracingTransport has-a ITransport and is-a ITransport
```

编译：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic   examples/day-036/main.cpp -o day036
./day036
```

### 规范修复题

重构：

```cpp
class Logger {
public:
  void Log(const char* text);
};

class Modem : public Logger {
public:
  void Send();
};
```

要求回答：

1. Modem 真的是一种 Logger 吗？
2. 如果只是需要日志能力，应如何改成 composition？
3. Logger 生命周期由谁负责？
4. 如果日志是可选依赖，引用还是指针更合适？

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** has-a 与 is-a 能在同一个对象中同时出现吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

可以；包装器可实现发送接口，同时组合底层发送器，关键在于各自关系是否真实。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

### Q1

`UartTransport : public ITransport` 为什么是合理的 is-a，而 `Modem : public UartTransport` 通常不是？

### Q2

如果 has-a 与 is-a 两种设计都能实现功能，为什么通常应优先考虑 composition？

**答案要点：**

- is-a 应满足同一抽象 contract，而不是“内部依赖某个实现”；
- composition 降低耦合、限制继承契约、让 ownership 与替换边界更清晰。

---

### 对照现有资料库

- [拥有、借用与对象协作](<../patterns/ownership-and-smart-pointers.md>)。
- [模式选型：先看无模式基线](<../patterns/engineering-workshop.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

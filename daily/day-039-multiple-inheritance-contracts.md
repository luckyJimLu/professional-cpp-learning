# Day 39 · 多重继承与多重契约

> **一句话结论**：这段设计只有在下面两句话都成立时才合理：。

## 核心概念与代码

### 先用白话建立概念

- **多接口**：一个对象提供多个独立能力。
- **菱形继承**：继承路径汇合形成的结构。

### 跟着本课实验走一遍

1. 找到发送与健康检查两个入口。
2. 确认由同一业务对象提供。
3. 调用 SendAt 与 IsHealthy。
4. 分别观察结果。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

### 1. 多继承首先是“多个 is-a”声明

```cpp
class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) = 0;
};

class IHealthSource {
public:
  virtual ~IHealthSource() = default;
  virtual HealthSnapshot ReadHealth() const = 0;
};

class ModemEndpoint final : public ITransport, public IHealthSource {
  // ...
};
```

这段设计只有在下面两句话都成立时才合理：

```text
ModemEndpoint is-an ITransport
ModemEndpoint is-an IHealthSource
```

调用者可以独立地只依赖其中任一 contract。

### 2. 小而正交的接口比“大一统基类”更清楚

错误方向：

```cpp
class IEverythingDevice {
public:
  virtual Status Write(...) = 0;
  virtual HealthSnapshot ReadHealth() const = 0;
  virtual void Reset() = 0;
  virtual void DumpDiagnostics() = 0;
};
```

这会强迫不需要全部能力的类型实现无关 API。

如果能力确实独立，可以让客户端分别依赖：

```cpp
void SendCommand(ITransport& transport);
void ReportHealth(const IHealthSource& health_source);
```

### 3. 带状态的多继承风险更高

```cpp
class UartBuffer {
protected:
  std::array<std::uint8_t, 256> buffer_{};
};

class RetryState {
protected:
  int retry_count_{0};
};

class Modem : public UartBuffer, public RetryState {};
```

这里的继承并没有表达明确的 is-a 语义，仅仅是为了复用内部实现。

更好的模型：

```cpp
class Modem {
private:
  UartBuffer buffer_;
  RetryPolicy retry_policy_;
};
```

状态归属、初始化顺序和生命周期都更直接。

### 4. 名字冲突是设计信号

两个 base 都提供同名成员时：

```cpp
class A {
public:
  void Reset();
};

class B {
public:
  void Reset();
};

class C : public A, public B {};
```

调用 `c.Reset()` 会产生二义性。

虽然可以限定：

```cpp
c.A::Reset();
```

但在工程设计中应进一步问：为什么一个对象拥有两个互不协调的 `Reset()` contract？是否应该重命名、拆接口或使用 composition？

### 5. 多继承不解决 ownership

即使一个类实现多个 interface，依赖的所有权仍应单独表达：

```cpp
class ModemEndpoint final : public ITransport, public IHealthSource {
public:
  explicit ModemEndpoint(UartDriver& uart) : uart_(uart) {}

private:
  UartDriver& uart_;  // borrowed dependency
};
```

继承表达 type relationship；成员表达 dependency / lifetime relationship。

## C vs Modern C++

### C：多个 capability table

嵌入式 C 中经常把能力拆成函数指针表：

```c
struct transport_ops {
  int (*write)(void* ctx, const unsigned char* data, unsigned int size);
};

struct health_ops {
  int (*read_health)(void* ctx, int* temperature_c);
};
```

同一个对象可以注册两套 capability。

优点是能力边界明确；缺点是 `void*` context、函数表和生命周期约束依赖人工维护。

### Modern C++：多个小 contract

```cpp
class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Write(...) = 0;
};

class IHealthSource {
public:
  virtual ~IHealthSource() = default;
  virtual HealthSnapshot ReadHealth() const = 0;
};
```

concrete type 同时实现两个 contract，但业务函数仍只接收自己需要的最小接口：

```cpp
Status SendAt(ITransport& transport);
bool IsHealthy(const IHealthSource& source);
```

这比把所有能力塞进一个 `IDevice` 更符合小接口原则。

## 常见坑

1. **把“能继承”当成“应该继承”**  
   多继承必须对应多个真实 is-a contract，而不是多个可复用实现。

2. **多个 base 各自携带状态和生命周期**  
   初始化、析构、资源归属和名字查找都会变复杂。

3. **用一个巨大 `IDevice` 逃避多接口设计**  
   大接口同样会制造耦合；客户端应依赖自己真正需要的 capability。

## Embedded 边界与规范

### SHOULD：多继承只用于清晰、独立的小 contract

错误写法：

```cpp
class Modem : public UartDriver, public Logger, public RetryManager {};
```

这些大多是 implementation dependency，不是 Modem 的类型身份。

推荐写法：

```cpp
class ModemEndpoint final : public ITransport, public IHealthSource {
public:
  ModemEndpoint(UartDriver& uart, ILogger& logger) : uart_(uart), logger_(logger) {}

private:
  UartDriver& uart_;
  ILogger& logger_;
};
```

### MUST：不要用继承隐藏 ownership / lifetime

错误写法：

```cpp
class Modem : private UartDriver {
  // 谁拥有 UART 硬件资源？为什么 Modem 是 UartDriver？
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

### SHOULD：出现状态型多继承时优先重新评估 composition

如果多个 base 都有数据成员、初始化约束或资源生命周期，Code Review 默认要求解释为什么 composition 不够。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-039/main.cpp`](../examples/day-039/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 分别列出两类调用者真正需要的方法；如果其中一方被迫依赖另一方的方法，尝试拆小接口。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实验文件：

```text
examples/day-039/main.cpp
```

实验设计：

```text
          ITransport       IHealthSource
               \             /
                \           /
                 ModemEndpoint
                      |
                      | borrows
                      v
                  UartDriver
```

`ModemEndpoint` 同时满足两个独立 contract，但 UART driver 使用 composition/borrowing，不通过实现继承复用。

编译：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic \
  examples/day-039/main.cpp -o day039
./day039
```

### 修复违规代码

把下面代码重构为“小接口多 contract + composition”：

```cpp
class DriverBase {
protected:
  int error_count_{0};
};

class LoggerBase {
protected:
  void Log(const char* text);
};

class HealthBase {
public:
  virtual bool Healthy() const = 0;
};

class Modem : public DriverBase, public LoggerBase, public HealthBase {};
```

要求：

1. `HealthBase` 改成职责明确的小接口；
2. logger 改为借用依赖；
3. driver 改为 member object 或借用；
4. 错误计数由真正拥有该状态的对象管理；
5. 不在实时发送路径新增动态分配。

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 用作用域限定解决同名函数就解决所有多继承问题了吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

没有；仍有替换契约、重复基类状态、析构顺序和复杂度问题，需要按具体结构审查。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

### Q1

`ModemEndpoint : public ITransport, public IHealthSource` 在什么条件下是合理的？

### Q2

为什么 `Modem : public UartDriver, public Logger` 通常比 `Modem` 持有/借用 `UartDriver` 和 `ILogger` 更差？

**答案要点：**

- 两个 base 必须是独立、稳定、可被客户端分别依赖的真实 contract；
- UART 与 logger 通常是实现依赖而非 Modem 的类型身份，composition 能更明确表达职责、ownership 和 lifetime，并避免状态型多继承复杂度。

---

### 对照现有资料库

- [拥有、借用与对象协作](<../patterns/ownership-and-smart-pointers.md>)。
- [模式选型：先看无模式基线](<../patterns/engineering-workshop.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

### 今日 Code Review 快检
- [ ] 每个 base 都能读成真实的 “is-a”
- [ ] base interface 足够小且职责单一
- [ ] 没有仅为共享实现而继承
- [ ] 多个 base 没有隐藏的资源 ownership
- [ ] 名字冲突是否暴露了 contract 设计问题
- [ ] 状态型 base 是否能改成 composition
- [ ] 实时路径没有新增无界动态分配
- [ ] 阻塞 API 仍有显式 timeout

# Day 34 · override、final 与安全的多态析构

> **一句话结论**：由于签名不同，编译器会拒绝。

## 核心概念与代码

### 先用白话建立概念

- **override**：要求匹配基类虚函数。
- **虚析构**：通过基类删除时正确执行派生清理。

### 跟着本课实验走一遍

1. 查看基类析构和虚发送函数。
2. 对照覆写签名。
3. 连续调用成功与失败路径。
4. 核对 fake 的两次记录。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

### override 是可静态验证的意图

~~~cpp
class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Write(std::span<const std::uint8_t> data) = 0;
};
~~~

如果派生类误写为：

~~~cpp
Status Write(std::span<std::uint8_t> data) override;
~~~

由于签名不同，编译器会拒绝。于是“我认为这是覆写”不再只是开发者假设。

### final 表达扩展边界终点

~~~cpp
class UartTransport final : public ITransport {
  // concrete leaf implementation
};
~~~

它适合具体叶子实现，不应无差别使用。

### 虚析构函数（virtual destructor）

当对象可能通过基类 owning handle 管理时：

~~~cpp
std::unique_ptr<ITransport> transport = std::make_unique<UartTransport>();
~~~

基类应提供：

~~~cpp
virtual ~ITransport() = default;
~~~

### 借用仍然保持简单

~~~cpp
UartTransport uart;
ModemSession modem{uart};
~~~

若 `ModemSession` 只是 non-owning borrower，不要因为使用多态就自动引入 shared ownership。

## C vs Modern C++

C 中常用函数表：

~~~c
struct transport_ops {
  int (*write)(void* ctx, const uint8_t* data, size_t size);
  void (*close)(void* ctx);
};
~~~

它适合 C ABI 和底层边界，但 context 类型、函数签名与销毁协议主要靠人工保持一致。

Modern C++ 可以把契约交给类型系统：

~~~cpp
class ITransport {
public:
  virtual ~ITransport() = default;
  virtual Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) = 0;
};

class UartTransport final : public ITransport {
public:
  Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) override;
};
~~~

## 常见坑

1. 同名函数不一定是 override；参数或限定符变化都可能破坏覆写。
2. 基类有 virtual method，却没有明确析构策略。
3. 为了复用实现继续从具体 Driver 派生，导致 hierarchy 不断加深。

## Embedded 边界与规范

### MUST：所有 virtual override 显式写 override

错误：

~~~cpp
Status Write(std::span<std::uint8_t> data);
~~~

推荐：

~~~cpp
Status Write(std::span<const std::uint8_t> data, std::chrono::milliseconds timeout) override;
~~~

### MUST：多态基类提供安全析构策略

推荐：

~~~cpp
virtual ~ITransport() = default;
~~~

### SHOULD：没有继续扩展需求的具体 Driver 使用 final

~~~cpp
class UartTransport final : public ITransport {};
~~~

这清晰表达了类的设计边界；至于性能收益，不能靠臆测，必须基于实际测量。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-034/main.cpp`](../examples/day-034/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 在实验副本给覆写函数故意改错参数类型，预期带 `override` 的声明编译失败；还原后再运行。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实验文件：

~~~text
examples/day-034/main.cpp
~~~

结构：

~~~text
ITransport
├── UartTransport
└── FakeTransport

ModemSession --borrows--> ITransport
~~~

要求：
- 基类 virtual destructor；
- 所有覆写函数使用 override；
- 具体实现使用 final；
- ModemSession 只借用 ITransport&；
- 不使用 heap allocation；
- Fake 验证动态分派；
- 开启常用编译告警。

修复下面的违规接口：

~~~cpp
class Driver {
public:
  virtual bool Send(unsigned char* data, int len) = 0;
  ~Driver() = default;
};

class UartDriver : public Driver {
public:
  bool Send(const unsigned char* data, int len);
};
~~~

至少检查：析构策略、签名一致性、buffer const/boundary、signed length、错误模型、override、final。

编译：

~~~bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-034/main.cpp -o day034
./day034
~~~

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 基类有一个虚函数就一定有虚析构吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

不一定；若允许经基类指针销毁派生对象，必须明确正确的析构策略。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

1. 为什么即使“不写也能编译”，团队仍应要求 virtual override 写 `override`？
2. `ITransport` 与 `Stm32UartTransport` 中，哪个通常更适合 `final`？为什么？

**答案要点：** override 能在基类签名变化和重构时发现契约漂移；通常具体平台实现更适合 final，而抽象接口本身就是扩展边界。

### 对照现有资料库

- [拥有、借用与对象协作](<../patterns/ownership-and-smart-pointers.md>)。
- [模式选型：先看无模式基线](<../patterns/engineering-workshop.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

### 今日 Code Review 快检
- [ ] 多态基类有明确析构策略
- [ ] 所有覆写函数使用 override
- [ ] 叶子实现是否应 final
- [ ] 接口未泄漏平台细节
- [ ] ownership / borrowing 清楚
- [ ] 实时路径未意外引入动态分配
- [ ] timeout、buffer 长度、错误模型强类型化

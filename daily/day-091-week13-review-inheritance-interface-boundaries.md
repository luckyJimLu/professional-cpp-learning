# Day 91 · 第 13 周复盘：从类接口到运行时多态的稳定边界

> **一句话结论**：Day 85 的类内 enum class 把状态集合收进所属类型。

## 核心概念与代码

### 3.1 类型先表达领域语义

Day 85 的类内 enum class 把状态集合收进所属类型。来自 UART、Modem 或协议报文的原始 byte 仍是不可信输入：先 decode / validate，再进入状态机。指定底层类型可以控制表示宽度，但不会自动验证输入值。

### 3.2 运算符只表达调用者自然预期的值语义

Day 86 的 ByteCount / Duration 适合 +、+=、比较等值操作。设备重配置、发送 AT 命令、等待 DMA、获取锁或写寄存器不应伪装成运算符。算术边界也要有策略：若计数可能溢出，使用 checked operation 或明确前置条件，不要让自然语法掩盖失败。

### 3.3 稳定接口与实现隐藏是不同于继承的边界

Day 87 的 PImpl 将实现表示从公共头文件移走。std::unique_ptr<Impl> 表达唯一 owner；Impl 中的 IAtTransport& 仍然是 borrow。工厂中的 nothrow allocation 属于创建路径，不代表发送热路径可以随意分配。PImpl 也不自动提供跨工具链 ABI 稳定性。

### 3.4 继承先回答 is-a，再回答如何复用

Day 88 的 public inheritance 是 substitutability 承诺。base view 只暴露 base contract；derived 新增的操作不会因为继承而自动成为 base API。若对象只是“使用一个 UART”或“把命令交给 transport”，通常是 has-a / uses-a，应使用 composition。

### 3.5 virtual 与 override 是运行时契约，不是 ownership

Day 89 的 virtual 建立动态分派点，override 让编译器验证签名确实重写。Day 90 解释常见 vtable / vptr 实现模型与虚析构策略。两者都不意味着必须 new，也不意味着必须 shared_ptr。

### 3.6 编译期与运行期扩展要分别付费

- **Compile-time**：具体类型、模板、concept；目标可静态确定，可能增加模板实例化、编译时间和 Flash。
- **Runtime**：virtual interface / Strategy；可在启动期替换实现，需承担间接分派、对象表示和更复杂的生命周期治理。
- **Stable ABI / implementation hiding**：PImpl；隐藏表示，但通常引入间接访问和初始化分配成本。
- 不能把这三种机制混成“多态都一样”，也不能仅为追求抽象而同时引入 PImpl、virtual、Factory 和 shared_ptr。

> **边界小注**：**Facade**：ModemController 面向 AT command 提供高层 API，隐藏帧编码与底层 transport。它应该包含 ByteTransport&，而不是为了转发 Write() 就继承 ByteTransport。

## C vs Modern C++

| 维度 | C / 旧式实现 | Modern C++ |
|---|---|---|
| 状态域 | enum + 手工约定整数范围 | enum class + decode / validate |
| 资源接口 | struct + function pointer + void* context | 小型 interface、明确引用借用、RAII owner |
| 实现隐藏 | opaque handle + create/destroy | PImpl + unique_ptr，析构在 Impl 完整处定义 |
| 复用 | 嵌入公共 struct、复制函数表 | 先 composition；只有真实 is-a 才 public inheritance |
| 运行时扩展 | 手工函数表 | virtual / override / Strategy |
| 固件固定配置 | 手工宏与函数指针 | 具体类型或 template / concept |
| 测试 | 替换函数表和 context | Fake 实现注入同一稳定 contract |
| 成本 | ABI 直观，但 context / teardown 易散落 | 类型检查更强；仍需审查间接调用、分配、代码体积与生命周期 |

Modern C++ 的价值不是“所有东西都变成 class”，而是把类型语义、资源所有权和替换边界放在编译器可检查的位置。

## 常见坑

1. **把实现细节当标准保证**：vtable / vptr 的具体布局、对象增加的字节数和 ABI 不是可移植的 C++ 标准契约；性能必须在目标平台测量。
2. **把继承当作代码复用快捷键**：如果高层对象只是调用底层 transport，它通常是 has-a / uses-a。继承会扩大可见 API，并可能让调用者绕过领域不变量。
3. **把 borrow 当 owner，或把同步 span 当异步 buffer**：引用、span、string_view 都不会自动延长生命周期。DMA / callback 必须有独立 owner、cancel、drain 与 teardown 顺序。

## Embedded 边界与规范

~~~text
Composition Root
  ├── owns FakeUartTransport / UartTransport / UsbTransport
  └── constructs ModemController
                 |
                 | borrows ByteTransport&
                 v
          ModemController (Facade)
            ├── owns AtCommandEncoder by value
            └── calls ByteTransport::Write
                         |
                         v
                    HAL / Driver
~~~

- **Task context**：由 ModemTask 作为 transport 的唯一调用者，或在接口层定义有界串行化。不要让多个 task 随意竞争 UART。
- **ISR**：ISR 只做最小状态记录 / 固定容量队列投递；不要在 ISR 中调用可能阻塞、分配、等待 DMA 或执行无界 callback 的发送路径。
- **Memory**：Lab 的命令帧使用固定 std::array，最大命令长度固定；编码复杂度为 O(n)，n 有明确上界。真实固件还要核算栈、DMA buffer 和 queue 深度。
- **WCET**：将最多 32 字节的编码、virtual indirect call、HAL 提交、锁和失败路径一起测量；Host 输出不能代表目标 MCU WCET。
- **Timeout**：API 使用 std::chrono::milliseconds；HAL 转 RTOS tick 时检查溢出、舍入和最大等待值。
- **Thread safety**：virtual 不提供同步。若 transport 由单一 ModemTask 独占，其他 task 通过消息队列提交请求。
- **Error propagation**：输入非法、timeout、transport failure 必须保持可区分；不要把失败折叠成 bool 或日志文本。
- **Callback / DMA**：本 Lab 是同步借用。异步化后必须重新设计 buffer owner 和 teardown，不能继续借用栈上的 EncodedAtCommand。

### 编码规范

### MUST 1：Facade / orchestrator 通过 composition 使用底层 transport

**错误写法：**

~~~cpp
class ModemController : public ByteTransport {
 public:
  Status Write(std::span<const std::byte> bytes,
               std::chrono::milliseconds timeout) noexcept override {
    return transport_.Write(bytes, timeout);
  }
 private:
  ByteTransport& transport_;
};
~~~

这让高层控制器伪装成底层 transport，并暴露绕过 AT command 校验 / 编码的低层入口。

**推荐写法：**

~~~cpp
class ModemController {
 public:
  explicit ModemController(ByteTransport& transport) noexcept
      : transport_(transport) {}
  Status SendAt(std::string_view command) noexcept;
 private:
  ByteTransport& transport_;  // borrow; owner outlives controller
};
~~~

### MUST 2：required dependency 的 owner / borrow 必须显式

**错误写法：**

~~~cpp
class ModemController {
  ByteTransport* transport_{nullptr};  // required dependency 却允许空状态
};
~~~

**推荐写法：**

~~~cpp
class ModemController {
 public:
  explicit ModemController(ByteTransport& transport) noexcept
      : transport_(transport) {}
 private:
  ByteTransport& transport_;
};
~~~

若依赖确实可选，再用指针或 optional reference wrapper 表达可选语义，并定义缺省行为。

### SHOULD 3：实时路径使用有界存储、显式单位和可审计错误

**错误写法：**

~~~cpp
std::vector<std::byte> frame;
frame.insert(frame.end(), payload.begin(), payload.end());  // 可能扩容
transport.Write(frame, 100);  // 裸整数 timeout
~~~

**推荐方向**：使用固定容量 std::array / 有界 span，timeout 使用 chrono duration，状态使用 enum class，边界长度与超时值用命名常量；若目标路径允许动态分配，必须有预算和失败模型。

## 可编译 Lab

所有程序都在独立源文件中，包含自己的 main()，不得将多个 main() 链接到同一个可执行文件。

### 主 Lab：用 Facade + Composition 组织 Modem AT 发送

源码：[examples/day-091/main.cpp](../examples/day-091/main.cpp)

~~~bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-091/main.cpp -o day91
./day91
~~~

预期行为：

~~~text
UART TX bytes=8
sent=ok empty=invalid-argument too_long=invalid-argument timeout=timeout
uart_writes=1
controller_is_transport=false
Facade composes a transport; fixed buffers keep the send path bounded
~~~

检查：ModemController 不继承 ByteTransport；transport 是 required borrow；encoder 和 frame 使用值语义 / 固定容量；只有有效命令到达 transport；没有发送热路径 heap allocation。

### Exercise 01：Code Review 修复“Facade 冒充 Transport”

源码：[examples/day-091/exercise-01.cpp](../examples/day-091/exercise-01.cpp)

~~~bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-091/exercise-01.cpp -o day91-ex01
./day91-ex01
~~~

Starter 是**逻辑 / 设计违规但可编译运行**的版本。它故意让 ModemController public inherit ByteTransport 并转发 Write()，因此调用者可以绕过 SendAt() 的高层校验。

请按以下步骤重构：

1. 删除 ModemController 对 ByteTransport 的 public inheritance。
2. 保留 ByteTransport& 作为 required borrowed member；不要改成 shared_ptr。
3. 删除 ModemController 的 Write() override；只暴露 SendAt() 这样的领域 API。
4. SendAt() 直接调用 transport_.Write()，并保留命令长度、空输入、timeout 与错误映射检查。
5. 删除通过 ByteTransport& 指向 ModemController 的调用；这条调用在正确设计中应无法编译。
6. 重新编译运行，检查 controller 不再是 ByteTransport，底层 raw Write 不会通过控制器公开 API 绕过 AT 边界。

主 Lab 提供了一个完整的 composition / Facade 参考实现。

## 自测与设计题

### 知识 / 代码检查

1. 为什么 override 是编译期重写检查，而 virtual 提供运行时分派？如果只通过 Base& 借用对象，是否因此就必须使用 shared_ptr？说明 owner 与 borrower 的区别。
2. Day 87 的 PImpl 使用 unique_ptr<Impl>。为什么析构函数通常放在 Impl 完整定义之后实现？PImpl 的初始化分配能否直接放进 ISR / 硬实时路径？

### 设计题

某 Modem 产品线有三种构建：

- A：单板固件，UART 在编译期固定，严格 WCET 预算；
- B：多 SKU，启动时按配置选择 UART 或 USB，并需要 Host Fake；
- C：Linux Middleware 支持运行时插件，但插件数量、ABI 版本和卸载必须受控。

请分别选择具体类型 / composition、template / concept、Strategy / virtual interface、Facade、Adapter 或受控插件边界。回答必须覆盖：

- 真实变化轴与稳定的 Write / SendAt contract；
- 哪些接口是 runtime extension，哪些应保持普通值类型；
- composition root、owner、borrow、PImpl 和 teardown；
- shared_ptr / Factory / Service Locator 是否必要，为什么；
- DMA buffer、callback unregister / cancel / in-flight drain；
- task / ISR 上下文、timeout、错误传播、RAM / Flash、WCET 与边界测试。

### 今日设计决策路径

需求变化 → 识别变化轴 → 寻找稳定边界 → 选择 C++ 语言机制 → 判断是否需要 Pattern → 设计 owner / borrow / lifetime → 检查 Embedded / 实时约束 → Code Review。

**本周结论：先确定调用者真正需要的契约，再选择 value / composition / inheritance / virtual。Facade 不应为了转发而伪装成底层接口；Strategy 只服务真实运行时变化；ownership 与生命周期始终独立于多态机制。**

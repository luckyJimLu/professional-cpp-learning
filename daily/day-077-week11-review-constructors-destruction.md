# Day 77 · 第 11 周复盘：Copy、Construction、Destruction 与 Lifetime Contract

> **一句话结论**：Memberwise copy 只按成员类型复制，不理解 raw pointer 背后的 ownership，也不会自动修复 self-pointer。

## 核心概念与代码

### Copy 是语义决策

- **独立值**：固定容量 AT Frame，复制后各自拥有数据。
- **共享资源**：确有共享生命周期时才考虑 `shared_ptr`。
- **借用视图**：`std::span` / `initializer_list` 复制 view 不会延长 payload 生命周期。
- **唯一资源**：DMA lease 通常删除 copy；跨 task 交接应定义 move/transfer。

Memberwise copy 只按成员类型复制，不理解 raw pointer 背后的 ownership，也不会自动修复 self-pointer。

### 初始化与不变量

- `initializer_list` 是只读 view；长期保存必须复制到 owner 成员。
- `{}` 优先考虑 initializer-list constructors；`{count, fill}` 意图冲突时使用命名工厂或 tag type。
- Delegating constructor 把便利入口收敛到 canonical constructor，避免默认值漂移。
- `explicit` 控制隐式转换，不负责运行期范围校验；单位必须用 distinct strong types，而非同一整数的 alias。

### 编译器生成操作与销毁

`=default` 表示接受成员操作语义，`=delete` 表示该操作不属于类型契约。Type traits 只检查表达式能力，不证明深复制、资源唯一性、线程安全或 WCET。优先 Rule of Zero；析构是 lifetime contract 的最后一环：

```text
构造：Transport → CallbackRegistration
销毁：CallbackRegistration → Transport
```

真实 callback 还需区分 unregister/cancel 与 in-flight drain。最后一个 `shared_ptr` owner 在哪个线程释放，也必须纳入 HAL / RTOS teardown 设计。

> **边界小注**：**变化轴**：payload 是否需要独立快照、初始化参数组合、HAL 实现差异、资源 teardown 依赖。

## C vs Modern C++

| 问题 | C / 旧式做法 | Modern C++ |
|---|---|---|
| 值复制 | `memcpy` / 结构体赋值，指针字段仍是地址 | 值成员、明确 copy contract、必要时 `=delete` |
| 初始化入口 | 多个 `init_*()` 重复默认值 | delegating constructor + canonical invariant |
| 单位区分 | 多个 `uint32_t` 参数 | strong types + `explicit` |
| 资源释放 | 每条错误路径手工 close | RAII owner + 显式 `Stop(timeout)` |
| 依赖替换 | 全局函数、宏、service locator | 小接口 / template DI / HAL Adapter |

现代 C++ 不自动消除成本：固定数组复制仍是 O(N)，`std::string` copy 可能分配，`shared_ptr` 有 refcount 成本，virtual call 有间接调用成本。按目标平台 RAM、线程上下文和 WCET 预算验证。

```cpp
class TimeoutMs {
public:
    explicit constexpr TimeoutMs(unsigned v) noexcept : value_(v) {} // 防隐式单位混用
    constexpr unsigned Value() const noexcept { return value_; }
private:
    unsigned value_;
};
```

## 常见坑

1. 把 type traits 的“可构造”误当成深复制、资源唯一、线程安全或 WCET 正确。
2. 把 span、initializer_list、raw pointer 当 owner；异步边界必须复制、转移 owner 或使用有界 pool handle。
3. 把 RAII 误解为析构里能做所有关闭工作；unregister 不等于 in-flight drain，显式 teardown 与 destructor fallback 必须分层。

## Embedded 边界与规范

- `AtFrame`：固定容量 value type；按值入队后生产者可复用缓冲区，复制上界为最大帧长度。
- `std::span<const std::byte>`：用于同步解析或明确 borrow 区间；不能把临时 view 保存到异步 queue。
- `DmaLease`：唯一资源 owner，禁止复制；跨 task 交接用明确 transfer 或有界 pool handle。
- `ModemConfig`：值对象；构造入口委托到 canonical constructor；timeout / retry / baud rate 使用不同类型。
- `Transport` 与 `CallbackRegistration`：Transport 先构造、后销毁；registration 后构造、先销毁。
- `Stop(timeout)`：在 owner task 中 unregister、drain、停止 DMA/UART 并传播失败；析构只做幂等、非阻塞 fallback。

审查 RAM / queue / pool 上界、最大复制字节数、WCET、锁与阻塞、ISR 上下文、错误传播、Fake HAL 可测试性及 vendor HAL 隔离。`volatile` 不是线程同步；ISR 不执行分配、等待或复杂析构。

### 编码规范

### MUST 1：先定义 copy contract，再决定 default

错误：含 raw owning pointer / DMA handle 的类依赖隐式 memberwise copy。  
推荐：值类型使用值成员并在语义正确时 `=default`；唯一资源 owner 删除 copy；borrow view 明确 lifetime。

### MUST 2：构造入口统一 invariant，单位进入类型

错误：多个构造函数复制默认值，或 `uint32_t timeout, uint32_t retries` 可传反。  
推荐：delegating constructor + canonical constructor；`Milliseconds`、`RetryCount` 使用 distinct strong types，单参数构造默认 `explicit`。

### MUST 3：析构 no-throw、有界；可失败 teardown 显式化

错误：析构等待 DMA、阻塞锁或 callback drain。  
推荐：`Stop(timeout)` 返回 Status；registration 先注销并 drain；成员声明顺序保证 borrower 先销毁；destructor 只做幂等安全兜底。

## 可编译 Lab

### 主 Lab：正确的 owner / borrower 销毁顺序

源码：[examples/day-077/main.cpp](../examples/day-077/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-077/main.cpp -o day077
./day077
```

观察 `Stop(2U)` 超时、`Stop(20U)` 成功，以及未显式 Stop 时 registration 先注销、transport 再执行 fallback。

### Exercise 01：修复 callback registration 成员顺序

源码：[examples/day-077/exercise-01.cpp](../examples/day-077/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-077/exercise-01.cpp -o day077-ex01
./day077-ex01
```

Starter 是完整 runnable 的逻辑违规程序，预期 `lifetime violation observed: true`。将 `FakeTransport transport_` 声明在 `CallbackRegistration callback_` 之前，并同步调整 initializer list；将断言改为 `assert(!ledger.violation)`。重新运行应得到 `false`。解释为什么只改 initializer-list 文字顺序不改变真实成员顺序。

## 自测与设计题

1. 固定数组 `AtFrame` 与包含 pool borrow 的 `DmaLease`，默认 copy 是否合适？为什么 type trait 不能证明资源语义？
2. `Service { CallbackRegistration callback_; Transport transport_; }` 中 callback 借用 transport，指出生命周期问题及需要同时调整的两个位置。
3. Modem 子系统支持两个 HAL 平台、固定容量 TX queue、DMA callback 与可超时 Stop：选择 composition、Adapter、template/concept、virtual、Observer、Factory 或 shared_ptr 中哪些？说明变化轴、owner/borrow/lifetime、compile-time/runtime extensibility、unregister/drain、线程/IRQ、RAM 与 WCET，并解释为何不能用 shared_ptr/service locator 掩盖 teardown。

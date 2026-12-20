# Day 96 · Interesting and Obscure Inheritance Issues：隐藏、默认参数静态绑定与协变返回

> **一句话结论**：识别 C++ 继承体系中最容易踩坑的隐蔽规则——名称隐藏（与 `using` 恢复）、虚函数默认参数的静态绑定、协变返回类型以及 NVI（`private virtual`）。

## 核心概念与代码

1. **名称隐藏（Name Hiding）**：C++ 名称查找先于重载决议。只要派生类定义了同名函数 `Write(int)`，基类的 `Write(std::string_view)` 就会在派生类作用域内被完全遮蔽——除非显式写 `using BaseChannel::Write;`。
2. **默认参数静态绑定**：虚函数调用分两步——编译期按**静态类型**填入默认参数，运行期按**动态类型**跳转到重写函数体。如果基类默认 `100`、派生类改成 `250`，通过 `BaseChannel&` 调用就会得到“基类参数 `100` + 派生类逻辑 `+1` = `101`”的诡异结果！
3. **协变返回类型**：重写虚函数时，允许把返回的基类指针/引用（如 `const Packet*`）收窄为派生类指针/引用（如 `const FramePacket*`）。
4. **私有虚函数与 NVI**：访问控制（`public`/`private`）和虚分派正交。基类可用 `public` 非虚函数固定流程，内部调用 `private virtual` 钩子由派生类重写（Non-Virtual Interface）。

```cpp
class BaseChannel {
public:
    virtual ~BaseChannel() = default;
    virtual void Write(int code) const;
    virtual void Write(std::string_view text) const;
    virtual int TimeoutMs(int value = 100) const noexcept { return value; }
};

class DerivedChannel final : public BaseChannel {
public:
    using BaseChannel::Write; // 恢复基类的 Write(std::string_view) 重载
    void Write(int code) const override;
    // ⚠ 实践规范：不要修改继承来的默认参数值
    int TimeoutMs(int value = 250) const noexcept override { return value + 1; }
};
```

**阅读检查**：如果删掉 `using BaseChannel::Write;`，`ch.Write("AT");` 还能通过编译吗？如果不通过，为什么不是去匹配基类的 `std::string_view` 版本？

> **边界小注**：**Template Method / NVI（Non-Virtual Interface）**：把算法骨架与不变量校验锁在基类公有非虚函数里，只把可变步骤下放给 `private virtual` 钩子，彻底消除默认参数分裂与前置条件被绕过的风险。

## C vs Modern C++

C 不存在重载、默认参数与作用域遮蔽，但在 C++ 中若不了解这些规则，很容易写出比 C 更难排查的隐蔽 Bug：

```cpp
// 反例：修改虚函数默认参数，导致通过基类引用与派生类对象调用结果不一致
const BaseChannel& base_ref = ch;
base_ref.TimeoutMs(); // 传入 100 -> DerivedChannel::TimeoutMs(100) -> 101
ch.TimeoutMs();       // 传入 250 -> DerivedChannel::TimeoutMs(250) -> 251
```

```cpp
// 推荐：NVI 把默认参数与固定流程留在基类非虚入口，派生类只实现私有钩子
class BasePolicy {
public:
    virtual ~BasePolicy() = default;
    void Execute() const { /* 前置检查 */ DoExecute(); /* 后置记录 */ }
private:
    virtual void DoExecute() const = 0;
};
```

## 常见坑

1. **派生类重写一个重载后，误以为基类其余重载仍可见**：结果触发隐式转换到错误的重载或直接编译报错。
2. **在派生类修改虚函数默认参数**：导致静态类型不同、运行时行为分裂。
3. **误以为 `private` 虚函数不能被派生类重写**：C++ 允许派生类重写基类的 `private virtual`，这是 NVI 模式的核心机制。

## Embedded 边界与规范

- **驱动超时参数事故**：如果基类驱动接口把默认超时写成 `100ms`，某个子类悄悄改成 `250ms`，通过 `BaseChannel&` 调用的看门狗任务仍会按 `100ms` 超时，而直接调用子类对象的调试代码却看到 `250ms`，造成极难复现的现场差异。
- **NVI 守护硬件时序**：上电、写寄存器、锁/关中断临界区等固定时序放在基类 `public` 非虚入口中，派生驱动只实现“如何发这一帧”的私有虚钩子，避免某款新芯片驱动忘记恢复锁或标志位。

### 编码规范

- **MUST**：禁止在派生类中修改继承来的虚函数默认参数值；更好做法是通过 NVI 把默认参数留在基类非虚入口。
- **SHOULD**：派生类重写基类重载集合中的某一个版本时，显式添加 `using Base::Func;` 引入其余重载。
- **SHOULD**：优先使用 NVI（公有非虚入口 + 私有纯虚钩子）保护必须执行的前后置条件。

## 可编译 Lab

### 主 Lab

源码：[examples/day-096/main.cpp](../examples/day-096/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-096/main.cpp -o day96
./day96
```

观察重点：

- `ch.Write("AT")` 因 `using BaseChannel::Write;` 而正常解析到基类重载；
- `via_base_timeout=101` 与 `via_derived_timeout=251` 直观展示了默认参数的静态绑定。

### Exercise 01

源码：[examples/day-096/exercise-01.cpp](../examples/day-096/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-096/exercise-01.cpp -o day96-ex01
./day96-ex01
```

**练习任务**：在 `BasePolicy` 中增加一个固定前置检查或统计计数，验证 `RetryPolicy` 无法绕过 `Execute()` 的固定流程。

## 自测与设计题

1. 解释为什么 `base_ref.TimeoutMs()` 在主 Lab 中输出 `101` 而不是 `251` 或 `100`？
2. 在 C++ 中，为什么 `using Base::Write;` 能解决名称隐藏？

**设计题**：为一个包含“加锁 → 写入 → 校验 → 解锁”固定时序的 Flash 驱动抽象 `FlashDriver`，使用 NVI 模式设计基类与两款芯片派生类，说明默认超时参数应该放在哪里。

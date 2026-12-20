# Day 98 · Week 14 & Chapter 10 Review：继承技术收束与多态边界工程评审

> **一句话结论**：完成 **Week 14（Day 92–98）与 Chapter 10 全章复盘**，通过一个完整的 Code Review / Design Review 案例把抽象接口、组合复用、`final`、虚析构、借用生命周期与转型边界串成决策树。

## 核心概念与代码

| 问题 | 结论 | 对应课程 |
| --- | --- | --- |
| 只是想复用内部工具代码？ | 用**组合（has-a）**，不要用公有继承 | Day 88, 93 |
| 确实需要在运行期替换多种实现？ | 定义纯虚抽象基类（`= 0`），提供 `virtual ~Base() = default;` | Day 89, 90, 94 |
| 派生类重写虚函数？ | 必须加 `override`；不想再被扩展的叶子实现加 `final` | Day 89, 92 |
| 需要暴露多种独立能力视图？ | 拆分为正交纯虚接口做多重继承；避免带状态菱形继承 | Day 95 |
| 需要固定前后置时序或默认参数？ | 使用 **NVI**（公有非虚入口 + 私有纯虚钩子） | Day 96 |
| 重载基类同名函数？ | 显式 `using Base::Func;` 防名称隐藏 | Day 96 |
| 必须区分具体子类型？ | 先问能否虚分派；其次 `dynamic_cast` 或 `-fno-rtti` 显式 `Kind()` | Day 97 |

```cpp
class ILink {
public:
    virtual ~ILink() = default;
    [[nodiscard]] virtual std::string_view Name() const noexcept = 0;
    [[nodiscard]] virtual bool Transmit(std::string_view frame) noexcept = 0;
};

class ModemLink final : public ILink {
public:
    [[nodiscard]] std::string_view Name() const noexcept override { return "ModemLink"; }
    [[nodiscard]] bool Transmit(std::string_view frame) noexcept override {
        if (frame.empty()) return false;
        stats_.Record(frame.size());
        return true;
    }

private:
    TxStats stats_{}; // 组合复用统计，而非继承 TxStats
};
```

> **边界小注**：**Strategy**：`TelemetrySession` 借用 `ILink&`，隔离链路变化轴。

## C vs Modern C++

相比 C 用手动 `ops` 函数指针表 + `void*` 上下文 + 宏强转，Modern C++ 的继承与多态将以下保证交给编译器：

```cpp
// Modern C++：所有权、借用、虚表绑定、派生覆盖校验均在编译期显式化
class TelemetrySession {
public:
    explicit TelemetrySession(ILink& link) noexcept : link_(link) {}
    [[nodiscard]] bool Publish(std::string_view payload) noexcept {
        return link_.Transmit(payload);
    }
private:
    ILink& link_; // required borrow：非拥有借用，调用方确保 link 生命周期更长
};
```

## 常见坑

1. **把 `is-a` 和“想复用几行代码”混淆**：造成臃肿且脆弱的继承层次。
2. **忘记对象生命周期顺序**：`TelemetrySession` 如果比被引用的 `ModemLink` 活得更久，`link_` 就变成悬垂引用。
3. **滥用 `dynamic_cast` / 菱形继承**：把原本可以通过清晰接口和组合解决的问题复杂化。

## Embedded 边界与规范

在固件 Code Review 中检查 Chapter 10 相关的 5 条硬红线：

1. **多态基类无虚析构**：通过基类指针释放派生对象直接 UB。
2. **按值传递多态对象**：静默对象切片（或被纯虚基类拦截）。
3. **构造/析构期内调用虚函数**：只会绑定到当前层静态类型，不会下探派生类。
4. **`-fno-rtti` 下残留 `dynamic_cast`**：无法编译或被迫打开 RTTI 膨胀 Flash。
5. **在高频 ISR 中层层虚分派**：增加间接跳转与难以预估的栈/时间开销。

### 编码规范

- **MUST**：多态基类有 `virtual ~Base() = default;`，所有重写标 `override`，默认不对无扩展需要的叶子类开放继承（标 `final`）。
- **MUST**：非 `is-a` 的复用一律优先组合（`has-a`）。
- **SHOULD**：在设计评审时先画出 `owner -> borrow -> lifetime`，再决定接口签名是 `T&`、`T*` 还是 `std::unique_ptr<T>`。

## 可编译 Lab

### 主 Lab

源码：[examples/day-098/main.cpp](../examples/day-098/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-098/main.cpp -o day98
./day98
```

观察重点：

- `ILink` 定义最小抽象契约，`ModemLink` 标 `final` 并组合 `TxStats`，`TelemetrySession` 通过 `ILink&` 表达 required borrow；
- 整个案例零堆分配、零 RTTI、零异常，完全满足嵌入式静态边界要求。

### Exercise 01

源码：[examples/day-098/exercise-01.cpp](../examples/day-098/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-098/exercise-01.cpp -o day98-ex01
./day98-ex01
```

**练习任务**：完成注释中的两项 Code Review 检查（按值传递 `BaseUnit` 与去掉 `virtual` 析构函数的后果），并在笔记本里记录 Chapter 10 你最容易犯的 1 个错误。

## 自测与设计题

1. 结合 `ModemLink`、`TxStats` 与 `TelemetrySession`，说明这三者之间分别是什么关系（`is-a` / `has-a` / `borrow`）？
2. 为什么说在 Chapter 10 结束时，“知道什么时候**不**用继承”比“会写所有继承语法”更重要？

**设计题（Chapter 10 结业）**：为一个需要同时运行在 STM32（无堆、`-fno-rtti`）与 Linux Host Test 上的传感器上报模块画出类关系草图，涵盖：至少 1 个抽象接口、1 处组合复用、1 处 `final`、明确的 `owner`/`borrow` 与析构顺序。

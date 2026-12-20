# Day 108 · C++20 Concepts, Subsumption & Chapter 12 Review：概念契约与章末评审

> **一句话结论**：C++20 Concepts 把隐式类型要求前置为编译期可验证契约；复用具名 Concept 组合可触发约束包含（Subsumption），消除重载二义性并替代 `enable_if` SFINAE。

## 核心概念与代码

1. **Concept 契约前置**：在进入函数体/类体**之前**检查类型能力，传入不兼容类型时在调用点精准报告违背的约束，告别数百行模板展开天书。
2. **约束包含（Constraint Subsumption）**：`Bidirectional` 定义为 `Incrementable<T> && requires(...)` 时，编译器识别它严格包含 `Incrementable`；传入 `int` 时自动选中更特化的版本，无二义性。

```cpp
template <typename T>
concept Incrementable = requires(T x) {
    { ++x } -> std::same_as<T&>;
};

template <typename T>
concept Bidirectional = Incrementable<T> && requires(T x) {
    { --x } -> std::same_as<T&>;
};

template <Incrementable T> void DescribeStep(T&) { std::cout << "forward-only\n"; }
template <Bidirectional T> void DescribeStep(T&) { std::cout << "bidirectional\n"; }
```

### Chapter 12 核心要点速览（Day 104–108）

- **Day 104**：类模板定义可见 + 选择性实例化（单测覆盖冷门成员）
- **Day 105**：NTTP 固定容量零堆 + `std::span` 擦除尺寸 + CTAD 推导指引
- **Day 106**：替换底层用特化，扩展能力用继承/组合，函数定制优先重载
- **Day 107**：普通重载优先 + `decltype(auto)` 保留引用 + 简写 `auto` 独立推导
- **Day 108**：`<concepts>` 与具名 Concept 组合触发约束包含

> **边界小注**：运行期替换实现用虚基类（Chapter 10）；编译期零开销装配用 Concept 约束模板（Chapter 12）。

## C vs Modern C++

```cpp
// 旧式无约束模板：报错深藏在模板函数体内部
template <typename T> T ClampToNonNegative(T v) { return v < T{0} ? T{0} : v; }

// Modern C++20/23：Concept 在接口边界拦截非法类型，零运行期开销
template <std::integral T>
[[nodiscard]] constexpr T ClampToNonNegative(T v) noexcept {
    return v < T{0} ? T{0} : v;
}
```

## 常见坑

1. **复制粘贴匿名 `requires` 表达式**：即使文本完全相同，编译器也不认为存在包含关系，重载直接二义性。
2. **过度碎片化的单运算符 Concept**：应表达完整语义能力而非拼凑零散语法。
3. **误以为 Concept 有运行期开销**：检查完全在编译期完成，生成机器码与普通函数一致。

## Embedded 边界与规范

- **零 `vptr` 抽象**：通过 CMake 编译期选择板端驱动或 Host Fake 时，Concept 提供清晰的接口约束且零间接跳转开销。
- **SHOULD**：优先复用 `<concepts>` 标准概念，用 Concepts 替代晦涩的 `std::enable_if`。
- **MUST**：需要按能力强弱分派多个受约束重载时，必须复用**具名 Concept** 组合以触发约束包含。

## 可编译 Lab

- 主 Lab：[examples/day-108/main.cpp](../examples/day-108/main.cpp)
- 练习：[examples/day-108/exercise-01.cpp](../examples/day-108/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-108/main.cpp -o day108 && ./day108
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-108/exercise-01.cpp -o day108-ex01 && ./day108-ex01
```

**练习任务**：尝试给 `PrintName` 传入缺少 `Name()` 的空结构体，观察 GCC 给出的精准 Concept 诊断。

## 自测与设计题

1. 为什么 `DescribeStep` 传入 `int` 不会触发重载二义性？
2. 什么时候选 Chapter 10 的抽象基类，什么时候选 Chapter 12 的 Concepts？
3. **设计题（Chapter 12 结业）**：为嵌入式采样管线设计 `ReadableSensor` Concept（要求 `ReadRaw()` 返回整数、`Name()` 可转 `std::string_view`）和受约束函数 `SampleAverage`，说明为何它比虚基类更适合编译期装配。

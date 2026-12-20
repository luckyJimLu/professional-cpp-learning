# Day 107 · Function Templates, `decltype(auto)` & Abbreviated Syntax：推导与重载

> **一句话结论**：匹配度相同时非模板普通函数优先于函数模板；返回引用必须用 `decltype(auto)` 而非 `auto`；C++20 简写语法中每个 `auto` 形参彼此独立。

## 核心概念与代码

1. **普通函数优先**：重载决议中，若非模板重载与函数模板实例匹配度相同，编译器优先选择非模板普通函数。
2. **`decltype(auto)` 保留引用**：`auto` 返回类型会剥离引用与顶层 `const`，导致容器访问函数退化为按值拷贝；`decltype(auto)` 原样保留表达式的值类别与限定符。
3. **简写函数模板**：`auto AddMixed(const auto& a, const auto& b)` 等价于双类型参数模板 `template <typename T, typename U>`；若需强制两参同型，必须显式写 `template <typename T>`。

```cpp
template <typename Container>
[[nodiscard]] decltype(auto) FirstElement(Container& c) {
    return c.front(); // 精确保留引用，可原地修改 c[0]
}

[[nodiscard]] constexpr auto AddMixed(const auto& a, const auto& b) noexcept {
    return a + b; // 两个 auto 独立推导，允许 (3, 2.5)
}
```

## C vs Modern C++

```cpp
// 反例：auto 剥离引用，静默触发拷贝且无法原地修改元素
template <typename C> auto FirstElement(C& c) { return c.front(); }
// FirstElement(values) = 99; // 编译报错：左值是临时拷贝

// 正例：decltype(auto) 零拷贝原样转发引用
template <typename C> decltype(auto) FirstElement(C& c) { return c.front(); }
FirstElement(values) = 99; // OK：直接修改 values[0]
```

## 常见坑

1. **误用 `auto` 返回引用**：大对象热路径上悄悄产生栈拷贝或导致原地修改失效。
2. **`decltype(auto)` 多加括号返回局部变量**：`return (local_var);` 会推导出 `T&`，造成悬垂引用 UB。
3. **误以为简写 `f(auto a, auto b)` 要求同类型**：实际允许传入两个完全不同的类型。

## Embedded 边界与规范

- **避免热路径隐式拷贝**：协议帧、采样 struct 动辄数十到数百字节，泛型访问器漏用 `decltype(auto)` 会引入额外栈占用与复制周期。
- **MUST**：需要透明转发引用的泛型包装函数使用 `decltype(auto)`，且禁止 `return (local_var);`。
- **SHOULD**：要求两个形参类型严格一致时，使用显式 `template <typename T>` 而非双 `auto`；针对特定硬件优化（如 CRC）优先普通重载。

## 可编译 Lab

- 主 Lab：[examples/day-107/main.cpp](../examples/day-107/main.cpp)
- 练习：[examples/day-107/exercise-01.cpp](../examples/day-107/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-107/main.cpp -o day107 && ./day107
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-107/exercise-01.cpp -o day107-ex01 && ./day107-ex01
```

**练习任务**：把 `AddTwo(const auto& a, const auto& b)` 改为要求两参同类型的 `template <typename T>`，验证传入 `(5, 2.5)` 时编译失败。

## 自测与设计题

1. 非模板普通函数与函数模板同时精确匹配时，编译器会选谁？
2. `auto` 与 `decltype(auto)` 在推导返回类型时最核心的差异是什么？
3. **设计题**：为一个零拷贝嵌入式容器包装层设计 `GetAt(container, idx)` 函数，说明为何选 `decltype(auto)`，并分析如果被包装函数按值返回它是否依然正确。

# Day 100 · Linkage, ODR & Forward Declarations：链接属性与打破循环依赖

> **一句话结论**：分清内部链接（匿名命名空间）与外部链接（`extern`）、掌握 `inline` 函数/变量如何合法满足 ODR，并用前向声明（forward declaration）打破头文件循环依赖。

## 核心概念与代码

- **ODR（单一定义规则）**：非 `inline` 的普通函数/变量在整个程序中只能有 **1 份定义**。若直接把定义放进 `.h` 被两个 `.cpp` 包含，就会在链接期报 `multiple definition`。
- **合法解决重复定义的三条路径**：
  1. 仅放声明在 `.h`，把定义放进单个 `.cpp`（外部链接）；
  2. 函数或常量变量加 `inline`（如 `inline constexpr int kMaxRetries = 3;`），允许多个 `.cpp` 包含完全相同的定义；
  3. 仅本 `.cpp` 使用的私有辅助放入**匿名命名空间 `namespace { ... }`**（内部链接，链接器对外不可见）。
- **前向声明（Forward Declaration）**：当头文件只涉及目标类的**指针、引用或函数声明参数/返回值**时，写 `class Session;` 即可打破 `A.h <-> B.h` 循环包含并缩短编译时间。

```cpp
class Session; // 前向声明：仅持有指针时无需完整定义

class Channel {
public:
    explicit Channel(int id) noexcept : id_(id) {}
    void Attach(Session* s) noexcept { session_ = s; }
    [[nodiscard]] bool HasSession() const noexcept { return session_ != nullptr; }

private:
    int id_;
    Session* session_{nullptr};
};
```

**阅读检查**：如果 `Channel` 改成按值持有成员 `Session session_;`（而不是 `Session*`），前向声明 `class Session;` 还能通过编译吗？

> **边界小注**：**Dependency Breaking（打破依赖环）**：两个类相互包含头文件往往是架构耦合过紧的信号；除了前向声明，还应思考是否能抽出最小接口（Dependency Inversion）把双向依赖变成单向。

## C vs Modern C++

```cpp
// 反例：文件级全局符号未限制链接属性，也未加 inline，多 .cpp 链接冲突
int Helper(int x) { return x + 1; } // 放头文件 -> ODR multiple definition
```

```cpp
// 正例：按作用域与共享意图精确选择 inline 或匿名命名空间
inline constexpr int kMaxRetries = 3;
inline int ComputeBackoffMs(int attempt) noexcept {
    return attempt <= 0 ? 10 : attempt * 20;
}
namespace {
[[nodiscard]] int LocalHelper(int n) noexcept { return n + 1; }
}
```

## 常见坑

1. **以为 `#pragma once` 能防多 `.cpp` 链接重定义**：Include Guards 只防单个翻译单元重复展开，不解决 ODR。
2. **在头文件里放匿名命名空间定义大变量**：每个包含该头文件的 `.cpp` 都会生成一份独立副本，白白浪费 RAM/Flash！
3. **滥用前向声明**：按值成员或继承基类时前向声明无法通过编译（不完整类型）。

## Embedded 边界与规范

- **控制固件编译时间与依赖爆炸**：在大型 BSP/Middleware 工程中，一个底层驱动 `.h` 被几百个文件间接包含。用前向声明取代不必要的 `#include` 能显著缩短全量与增量构建时间。
- **避免全局符号污染**：RTOS 多库静态链接时，如果两个驱动 `.c/.cpp` 都定义了同名的非 `static` 内部辅助函数 `InitBuffer()`，链接期会直接冲突或默默绑错符号；在 `.cpp` 内一律放进匿名命名空间。

### 编码规范

- **MUST**：`.cpp` 内仅本文件使用的辅助函数与局部常量必须放入匿名命名空间 `namespace { ... }`。
- **MUST**：头文件中的非模板函数定义必须标记 `inline`（或 `constexpr`，其隐含 `inline`）；常量优先使用 `inline constexpr`。
- **SHOULD**：头文件里仅用指针/引用引用另一类型时优先前向声明，把 `#include` 下沉到 `.cpp`。

## 可编译 Lab

### 主 Lab

源码：[examples/day-100/main.cpp](../examples/day-100/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-100/main.cpp -o day100
./day100
```

### Exercise 01

源码：[examples/day-100/exercise-01.cpp](../examples/day-100/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-100/exercise-01.cpp -o day100-ex01
./day100-ex01
```

**练习任务**：总结头文件 `inline`、匿名命名空间、以及“声明在 `.h` + 定义在单个 `.cpp`”三种写法各自的链接属性与适用场景。

## 自测与设计题

1. 为什么 `inline constexpr int kMaxRetries = 3;` 可以安全写在头文件里被多个 `.cpp` 包含？
2. 为什么说在**头文件**里写匿名命名空间定义非 `const` 变量通常是个错误？

**设计题**：`ModemManager` 和 `AtParser` 两个类互相引用对方头文件导致循环包含。请给出打破循环的两种方案（前向声明方案 vs 抽离接口方案），并说明各自的头文件依赖与测试隔离度。

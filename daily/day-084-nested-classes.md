# Day 84 · Nested Classes：把辅助类型收进所有权边界（含 Week 12 复盘）

> **一句话结论**：掌握嵌套类的作用域、访问权限与生命周期分离规则，把只服务于某个父类的辅助类型收敛进父类的所有权边界，并完成 Week 12（Day 78–84）知识收束。

## 核心概念与代码

嵌套类适合表达“**离开外围类就没有独立语义**”的辅助类型：

- **`public` 嵌套类**：调用方需要持有该类型的对象（如迭代器、游标 `FixedRing::Cursor`、配置选项），但类型名被限定在父类作用域内，避免全局命名污染。
- **`private` 嵌套类**：纯内部实现细节（如 `DmaQueue::Descriptor`），调用方甚至无法声明它的变量，彻底封闭内部结构。
- **没有隐式外围指针**：与 Java 的非静态内部类不同，C++ 的嵌套类不自动保存外围类实例引用；如果需要关联，必须显式传入或由外围类管理。

```cpp
#include <cstddef>

class FixedRing {
public:
    class Cursor {
    public:
        explicit Cursor(std::size_t p) noexcept : position_(p) {}
        [[nodiscard]] std::size_t Position() const noexcept { return position_; }

    private:
        std::size_t position_;
    };

    explicit FixedRing(std::size_t n) noexcept : capacity_(n) {}
    [[nodiscard]] Cursor Begin() const noexcept { return Cursor{0U}; }
    [[nodiscard]] bool IsValid(const Cursor& c) const noexcept {
        return c.Position() < capacity_;
    }

private:
    std::size_t capacity_;
};
```

### Week 12 复盘清单（Day 78–84）

| 课程 | 核心机制 | 你现在应能回答的问题 |
| --- | --- | --- |
| Day 78 | 赋值运算符 | 拷贝/移动赋值如何保证自赋值安全与异常安全？ |
| Day 79 | `friend` | 如何把信任边界压到最小函数而非整类？ |
| Day 80 | 动态成员 / Rule of Zero | 为什么优先 `vector`/`unique_ptr` 而非裸 owning pointer？ |
| Day 81 | `const`/`static`/ref-qualifier | `const &` 与 `&&` 如何分别防悬垂与实现零拷贝移交？ |
| Day 82 | `constexpr`/`consteval` | 哪些校验应该前移到编译期并替换宏？ |
| Day 83 | 数据成员分类 | 哪些状态属于实例、类级、不变或 `mutable`？ |
| Day 84 | 嵌套类 | 哪些辅助类型该放进 `public`/`private` 嵌套作用域？ |

> **边界小注**：**Iterator / Cursor 模式**：容器内部节点用 `private` 嵌套类，对外暴露的游标/迭代器用 `public` 嵌套类（如 `FixedRing::Cursor`）。

## C vs Modern C++

C 没有类作用域，只能用长前缀模拟归属关系，且无法阻止外部模块直接构造或篡改内部描述符：

```cpp
// C 风格：长前缀防冲突，但任何文件都能直接读写字段
struct dma_queue_descriptor {
    unsigned id;
    int owned;
};
```

```cpp
// Modern C++：private 嵌套类把描述符彻底锁在 DmaQueue 内部
class DmaQueue {
private:
    struct Descriptor {
        unsigned id{0U};
        bool owned{false};
    };

public:
    void Submit(unsigned id) noexcept { descriptor_ = Descriptor{id, true}; }
    [[nodiscard]] bool Complete(unsigned id) noexcept {
        if (!descriptor_.owned || descriptor_.id != id) return false;
        descriptor_.owned = false;
        return true;
    }

private:
    Descriptor descriptor_{};
};
```

## 常见坑

1. **误以为嵌套类自动拥有外围类的 `this` 指针**：C++ 嵌套类只是作用域嵌套，不隐含实例关联。
2. **把通用值类型（如 `Timestamp`、`ByteRange`）强行塞进某个业务类**：导致其它模块为了用这个类型必须耦合该业务类头文件。
3. **对外暴露的 `Cursor` 缺少生命周期说明**：调用方误把旧 `FixedRing` 的游标传给新的 `FixedRing` 实例，导致逻辑越界或错位。

## Embedded 边界与规范

- **硬件描述符隔离**：DMA 描述符、寄存器快照等结构体一旦被外部随意修改就会破坏硬件状态机；将其设为驱动类的 `private` 嵌套结构体，由公开方法维护 `owned` / `id` 状态转换。
- **零额外内存开销**：嵌套类本身不携带隐式外围指针（不像某些语言的 inner class），不会增加描述符在 SRAM 中的尺寸或破坏硬件对齐要求。
- **头文件依赖控制**：只有真正需要在调用方栈上创建的游标才放进 `public`；内部节点和状态描述符保持 `private`，配合 Day 87 的 PImpl 可进一步缩短固件编译时间。

### 编码规范

- **MUST**：仅服务于单个类的内部结构体优先声明为 `private` 嵌套类，禁止暴露到全局命名空间。
- **SHOULD**：当嵌套类超过 1 个屏幕或被两个以上模块复用时，拆分为独立命名空间类型或 `.cpp` 匿名命名空间类型。
- **SHOULD**：对外暴露 `Cursor`/`Handle` 等 `public` 嵌套类时，明确其生命周期是否依赖外围对象仍存活。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-084/main.cpp](../examples/day-084/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-084/main.cpp -o day84
./day84
```

观察重点：

- `FixedRing::Cursor` 是 `public` 嵌套类，不持有外围 `FixedRing` 指针，通过 `ring.IsValid(cursor)` 校验边界；
- 思考如果 `ring` 析构后仍保留 `cursor`，为什么 `Cursor` 本身不会立即悬垂，但语义上已失效。

### Exercise 01

源码：[examples/day-084/exercise-01.cpp](../examples/day-084/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-084/exercise-01.cpp -o day84-ex01
./day84-ex01
```

**练习任务**：观察 `DmaQueue::Descriptor` 如何被私有化并阻止错误的 `Complete(18U)` 清除 `id=17U`；尝试在 `main()` 中直接声明 `DmaQueue::Descriptor d;` 并确认编译器会拦截访问。

## 自测与设计题

1. C++ 中 `public` 嵌套类与 `private` 嵌套类各自解决什么问题？`DmaQueue::Descriptor` 为什么应是 `private`？
2. 嵌套类声明在外围类内部时，是否会增加外围类实例的 `sizeof`？

**设计题（Week 12 综合）**：为一个固定容量 UART TX 环形队列设计类草图，要求：内部包含不对外暴露的 `Descriptor`，对外提供 `Cursor` 读取视角、编译期容量 2 的幂校验（`consteval`）以及 `const`/`noexcept` 查询接口。请说明哪些类型放 `private`、哪些放 `public` 以及如何保证所有权清晰。

# Day 104 · Class Templates & Selective Instantiation：模板定义可见性与按需实例化

> **一句话结论**：类模板是编译期蓝图而非机器码，定义必须在调用点可见（头文件/模块接口），且编译器只实例化实际被调用的成员函数。

## 核心概念与代码

1. **定义可见性**：普通类可把声明放 `.h`、实现放 `.cpp`；类模板 `PairBox<T>` 只有在使用点看到完整定义，编译器才能为具体类型 `T` 生成代码。若把实现藏在 `.cpp` 却未显式实例化（如 `template class PairBox<int>;`），链接期必然报 `undefined reference`。
2. **选择性实例化（Selective Instantiation）**：编译器按需生成代码。即使 `IsOrdered()` 要求 `T` 支持 `operator<=`，只要你对 `PairBox<NoOrder>` 没有调用 `IsOrdered()`，依然能通过编译。

```cpp
#include <array>

template <typename T>
class PairBox {
public:
    constexpr PairBox(T first, T second) noexcept : items_{first, second} {}
    [[nodiscard]] constexpr const T& First() const noexcept { return items_[0]; }

    // 只有真正调用 IsOrdered() 时，编译器才会检查 T 是否支持 operator<=
    [[nodiscard]] constexpr bool IsOrdered() const noexcept {
        return items_[0] <= items_[1];
    }

private:
    std::array<T, 2> items_;
};

struct NoOrder { int id{0}; };

// PairBox<NoOrder> tags{{1}, {2}}; // OK：未调用 IsOrdered()
```

> **边界小注**：编译期已知元素类型用模板（零 `vptr`、可内联）；运行期需切换实现才用 Chapter 10 的虚接口。

## C vs Modern C++

```cpp
// C：void* 或巨型宏模拟泛型，无类型检查且难以调试
struct PairBoxC { void* first; void* second; };

// Modern C++：强类型、零强转、支持编译期求值
constexpr PairBox<int> nums{3, 9};
static_assert(nums.IsOrdered());
```

## 常见坑

1. **把类模板成员实现放进 `.cpp`**：调用方链接报未定义符号；仅在参数类型封闭且极少时才使用显式实例化。
2. **依赖选择性实例化掩盖错误**：冷门成员函数里的拼写/类型约束错误会潜伏到未来首次调用时才爆发。
3. **无关逻辑全塞进模板类**：对 10 种类型实例化会生成 10 份机器码（code bloat），与 `T` 无关的逻辑应下沉到非模板辅助函数。

## Embedded 边界与规范

- **零开销内存布局**：模板直接将 `T` 按值内嵌，无堆分配与虚表指针开销；但必须监控 Flash 体积，避免对重量级模板做无节制类型实例化。
- **MUST**：通用类模板的完整定义放在 `.hpp` 头文件或 `.cppm` 模块接口中。
- **SHOULD**：模板单元测试应显式覆盖**每个**成员函数的实例化，避免冷门分支隐藏缺陷。

## 可编译 Lab

- 主 Lab：[examples/day-104/main.cpp](../examples/day-104/main.cpp)
- 练习：[examples/day-104/exercise-01.cpp](../examples/day-104/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-104/main.cpp -o day104 && ./day104
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-104/exercise-01.cpp -o day104-ex01 && ./day104-ex01
```

**练习任务**：给 `ValueCell<T>` 新增依赖 `operator+` 的 `Combine()` 方法，用不支持 `+` 的结构体实例化并验证不调用时仍能编译通过。

## 自测与设计题

1. 为什么通用类模板通常不能把成员函数定义放进独立的 `.cpp`？
2. 选择性实例化同时带来了什么灵活性和什么测试风险？
3. **设计题**：为一个嵌入式定长队列设计 `FixedQueue<T>`，说明定义放置位置、是否使用显式实例化以及如何控制 Flash 代码膨胀。

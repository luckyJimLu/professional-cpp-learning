# Day 105 · NTTP & CTAD：非类型模板参数与类模板实参推导

> **一句话结论**：非类型模板参数（NTTP）把容量编码进类型实现零堆固定存储，但不同尺寸是独立类型；CTAD 面对 `const char*` 时需自定义推导指引避免误存裸指针。

## 核心概念与代码

1. **NTTP（Non-type Template Parameter）**：允许把编译期常量值（如 `std::size_t N`）作为模板参数，对象内部可直接内嵌 `std::array<T, N>`，无堆分配。代价是 `StaticRing<int, 4U>` 与 `StaticRing<int, 8U>` 属于两个**毫无关系的类型**，不可互赋。
2. **CTAD 与推导指引（Deduction Guides）**：C++17 起可从构造函数实参推导模板类型；但 `Box{"AT+CSQ"}` 默认推导出 `Box<const char*>`，显式加上 `Box(const char*) -> Box<std::string>;` 即可安全拥有字符串。

```cpp
#include <array>
#include <cstddef>
#include <string>

template <typename T, std::size_t N>
class StaticRing {
public:
    static_assert(N > 0U, "capacity must be positive");
    [[nodiscard]] constexpr std::size_t Capacity() const noexcept { return N; }
private:
    std::array<T, N> data_{};
    std::size_t count_{0U};
};

template <typename T>
class Box {
public:
    explicit Box(T v) : value_(std::move(v)) {}
private:
    T value_;
};

Box(const char*) -> Box<std::string>; // 防止字符串字面量被推导为裸指针
```

> **边界小注**：尺寸固定且不跨尺寸互赋用 NTTP；需要统一处理多种尺寸的业务接口边界用 `std::span<T>` 擦除尺寸。

## C vs Modern C++

```cpp
// C：用宏复制粘贴不同容量的结构体，类型混乱且易错
#define DECLARE_RING(NAME, TYPE, CAP) typedef struct { TYPE data[CAP]; size_t count; } NAME;

// Modern C++：单一模板 + static_assert 守卫容量合法性
StaticRing<int, 4U> ring;
```

## 常见坑

1. **误以为不同 NTTP 值属于同一类型**：`FixedMatrix<int, 2, 2>` 与 `FixedMatrix<int, 2, 3>` 不能直接赋值或放入同一容器。
2. **让 NTTP 尺寸 `N` 穿透到业务函数签名**：每种尺寸重复实例化一份函数体，Flash 体积成倍膨胀。
3. **盲目信任 CTAD 推导 C 字符串**：漏写推导指引时，容易悄悄存下易悬垂的 `const char*`。

## Embedded 边界与规范

- **编译期确定 SRAM**：`StaticRing<Frame, 16U>` 等容器的内存占用直接体现在 `.map` 文件中，杜绝运行期 OOM 与碎片。
- **SHOULD**：固定容量零堆容器使用 NTTP，并配合 `static_assert(N > 0U)` 校验。
- **SHOULD**：跨尺寸借用接口优先使用 `std::span<const T>`，避免尺寸参数扩散。
- **SHOULD**：涉及 `const char*` 构造的类模板提供显式 CTAD 推导指引。

## 可编译 Lab

- 主 Lab：[examples/day-105/main.cpp](../examples/day-105/main.cpp)
- 练习：[examples/day-105/exercise-01.cpp](../examples/day-105/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-105/main.cpp -o day105 && ./day105
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-105/exercise-01.cpp -o day105-ex01 && ./day105-ex01
```

**练习任务**：说明为什么 `FixedMatrix<int, 2, 2>` 和 `FixedMatrix<int, 2, 3>` 不能直接赋值，并设计只读视图借用方案。

## 自测与设计题

1. 为什么 `Box{"AT+CSQ"}` 在没有自定义推导指引时会存在隐患？
2. `StaticRing<std::byte, 64>` 如何配合 `std::span<const std::byte>` 兼顾零堆和低 Flash 占用？
3. **设计题**：多协议串口模块底层有 64B、128B、256B 三种固定缓冲，请给出容器定义与对上层暴露的发送函数签名，说明为什么不把 `N` 暴露给协议解析器。

# Day 86 · Operator Overloading：让语法糖保持类型语义

> **一句话结论**：掌握值类型运算符重载的最小惯用规则（成对定义 `+=` 与 `+`、用 C++20 `operator<=> = default` 自动生成比较），防止单位混淆并保持直觉契约。

## 核心概念与代码

运算符重载的唯一正当理由是：**让代码读起来像数学或领域直觉，同时获得强类型安全**。

以 `ByteCount` 和 `Milliseconds` 为例，它们都是轻量值类型：

- 用 `explicit constexpr` 构造函数阻止裸整数隐式混入（例如不能把 `Milliseconds` 和 `ByteCount` 相加）；
- 成员 `operator+=` 就地修改并返回 `*this`；
- 非成员 hidden friend `operator+` 按值接收 `lhs`，复用 `lhs += rhs` 后返回，保证左右操作数转换规则对称；
- 直接写 `friend constexpr auto operator<=>(ByteCount, ByteCount) noexcept = default;` 由编译器合成全部 6 个比较运算符，零重复、零逻辑矛盾。

```cpp
#include <compare>
#include <cstddef>

class ByteCount {
public:
    explicit constexpr ByteCount(std::size_t n) noexcept : value_(n) {}

    [[nodiscard]] constexpr std::size_t Value() const noexcept { return value_; }

    constexpr ByteCount& operator+=(ByteCount rhs) noexcept {
        value_ += rhs.value_;
        return *this;
    }

    friend constexpr ByteCount operator+(ByteCount lhs, ByteCount rhs) noexcept {
        lhs += rhs;
        return lhs;
    }

    friend constexpr auto operator<=>(ByteCount, ByteCount) noexcept = default;

private:
    std::size_t value_;
};
```

**阅读检查**：如果把 `operator+` 写成成员函数而不是 hidden friend，且未来某个类型允许隐式构造，`10 + x` 和 `x + 10` 的编译行为会有什么不同？

> **边界小注**：**Value Object（值对象）**：无身份、可拷贝、不可混淆的度量单位（`ByteCount`、`Milliseconds`、`BaudRate`）是最适合运算符重载的对象。

## C vs Modern C++

C 只能用裸 `unsigned` / `std::size_t` 传递超时与字节数，单位仅靠变量名后缀提醒，编译器无法阻止把毫秒和字节数直接相加：

```cpp
// C 风格：全是 size_t / unsigned，编译器放行单位混淆 bug
unsigned timeout_ms = 100U;
std::size_t frame_bytes = 32U;
unsigned oops = timeout_ms + static_cast<unsigned>(frame_bytes); // 无意义但能编译
```

```cpp
// Modern C++：强类型值 + constexpr 运算，零运行期开销拦截单位混用
constexpr ByteCount total = ByteCount{8U} + ByteCount{24U};
static_assert(total.Value() == 32U);
constexpr bool fits = (total <= ByteCount{64U});
// auto bad = ByteCount{8U} + Milliseconds{100U}; // 编译期直接报错
```

## 常见坑

1. **只重载 `+` 不重载 `+=`（或二者行为不一致）**：破坏使用者对常规算术直觉的预期。
2. **手写比较运算符导致全序违背**：例如 `<` 和 `>` 或 `==` 规则不一致，引发排序/查表 UB。
3. **为非值语义的操作重载运算符**：如用 `uart + "AT"` 发送串口命令，掩盖了阻塞、错误返回与副作用。

## Embedded 边界与规范

- **零开销抽象（Zero-cost Abstraction）**：`ByteCount` 和 `Milliseconds` 仅包装单个标量，配合 `constexpr noexcept`，在 `-O2` 下生成的汇编指令与裸 `std::size_t` / `unsigned` 完全一致，零额外 RAM/Flash 成本。
- **杜绝单位事故**：嵌入式驱动中常因把 `us` 当 `ms`、把 `bits` 当 `bytes` 导致超时或缓冲区溢出；用强类型 + 运算符重载在编译期消灭整类缺陷。
- **溢出边界意识**：本课示例展示的是语法契约；在生产固件的算术运算中，若输入来自外部，还需明确是否使用饱和加（saturating add）或上界检查（checked add）。

### 编码规范

- **MUST**：单参数值类型构造函数默认标记 `explicit`，避免裸数字意外隐式参与运算符重载。
- **SHOULD**：提供 `+` 时同时提供 `+=`，并让 hidden friend `operator+` 复用 `operator+=`，保证语义一致。
- **SHOULD**：在 C++20/23 下优先使用 `friend constexpr auto operator<=>(T, T) noexcept = default;`，不要手写一套重复且易出错的 6 个比较运算符。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-086/main.cpp](../examples/day-086/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-086/main.cpp -o day86
./day86
```

观察重点：

- `ByteCount{8U} + ByteCount{24U}` 在编译期完成并通过 `static_assert`；
- `operator<=>(ByteCount, ByteCount) = default` 自动提供 `<=` 等全部比较运算符。

### Exercise 01

源码：[examples/day-086/exercise-01.cpp](../examples/day-086/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-086/exercise-01.cpp -o day86-ex01
./day86-ex01
```

**练习任务**：对比 `exercise-01.cpp` 中手写 `operator==` / `<` / `>` 与主 Lab 使用 `operator<=> = default` 的代码量差异；把 `Milliseconds` 改为使用 `<compare>` 的 defaulted `operator<=>`，并验证 `timeout <= Milliseconds{200U}` 与 `timeout != Milliseconds{120U}` 自动可用。

## 自测与设计题

1. 为什么二元 `operator+` 通常推荐写成 hidden friend（非成员友元）而不是普通成员函数？
2. `friend constexpr auto operator<=>(ByteCount, ByteCount) noexcept = default;` 会自动为你启用哪些比较运算符？

**设计题**：为一个固件通信层设计 `BufferCapacity` 与 `TimeoutMs` 两个强类型值对象，要求支持同单位相加、比较、编译期构造与 `static_assert` 校验，且禁止跨单位相加或从裸整数隐式转换。请给出类草图、溢出处理策略与测试点。

# Day 82 · constexpr and consteval：编译期计算与强制常量求值

> **一句话结论**：掌握 `constexpr`（编译期/运行期两用）与 `consteval`（强制编译期立即求值）的边界，把协议掩码、位图和容量校验前移到编译期。

## 核心概念与代码

| 关键字 | 编译期求值 | 运行期求值 | 适用场景 |
| --- | --- | --- | --- |
| `constexpr` | 支持（当参数为常量表达式且在常量上下文中使用） | 支持 | 通用纯函数（如 `IsPowerOfTwo`、`Popcount8`） |
| `consteval` | **强制** | **禁止**（编译错误） | 必须固化为编译期常量的表项、掩码、协议标签（如 `RingMask`、`ProtocolTag`） |

在 `consteval` 函数里，如果遇到非法参数（如 `!IsPowerOfTwo(n)`），执行 `throw` 分支会让常量求值失败并**在编译阶段直接报错**——它不会真的在运行时抛异常，零运行时开销：

```cpp
#include <cstddef>

constexpr bool IsPowerOfTwo(std::size_t n) noexcept {
    return n != 0U && (n & (n - 1U)) == 0U;
}

consteval std::size_t RingMask(std::size_t n) {
    if (!IsPowerOfTwo(n)) {
        throw "capacity must be power of two";
    }
    return n - 1U;
}

constexpr std::size_t kCapacity = 128U;
static_assert(kCapacity >= 64U && IsPowerOfTwo(kCapacity));
constexpr std::size_t kMask = RingMask(kCapacity); // 编译期直接得到 127U
```

**阅读检查**：如果把 `kCapacity` 改成 `100U`，`RingMask(kCapacity)` 会在哪个阶段失败？如果把 `RingMask` 的 `consteval` 改成 `constexpr` 并在运行期传入变量 `n`，非法输入又会发生什么？

> **边界小注**：**Compile-time Policy Validation**：把硬件/协议参数的不变量校验前移到构建阶段，而不是等到设备上线后触发运行时错误处理。

## C vs Modern C++

C 习惯用宏来计算位掩码与常量表达式，缺乏类型检查，容易出现运算符优先级事故和重复求值副作用：

```cpp
// C 风格：宏无类型、无范围校验，传 100 也能悄悄算出错误的掩码 99
#define IS_POWER_OF_TWO(n) (((n) != 0U) && (((n) & ((n) - 1U)) == 0U))
#define RING_MASK(n) ((n) - 1U)
```

```cpp
// Modern C++：有类型、有编译期合法性检查、调试器可见
consteval unsigned ProtocolTag(unsigned major, unsigned minor) {
    if (major > 15U || minor > 15U) {
        throw "field out of range";
    }
    return (major << 4U) | minor;
}
constexpr unsigned kTag = ProtocolTag(2U, 3U); // 编译期常量 0x23
```

## 常见坑

1. **误以为 `constexpr` 函数“一定在编译期运行”**：把结果存进普通局部变量并传入运行期参数时，它只是普通运行期函数。
2. **用 `consteval` 封装运行期也需调用的逻辑**：导致调用点无法传入运行时变量，接口可用性骤降。
3. **继续用宏写位运算和掩码**：绕过类型检查与窄化告警，且无法用 `static_assert` 强制验证前置条件。

## Embedded 边界与规范

在资源受限的嵌入式系统中，编译期计算几乎是“免费的性能与可靠性红利”：

- **零 Flash 初始化代码、零 RAM 占用**：`constexpr` / `consteval` 计算出的查找表、CRC 表、Ring Buffer 掩码直接落入 `.rodata` 或立即数指令中，不消耗启动时间和堆栈。
- **替代运行时 `assert`**：固件里很多容量必须是 2 的幂（方便用 `& kMask` 替代昂贵的 `%` 取模指令）。用 `consteval RingMask` 确保错配在 CI 编译阶段就被挡下，绝不带进固件镜像。
- **与 `-fno-exceptions` 兼容**：虽然 `consteval` 分支内写了 `throw`，但只要在常量求值时未触发，最终产物里不会生成任何异常表或运行期抛出代码。

### 编码规范

- **SHOULD**：纯计算、无副作用的小函数（位运算、协议编码、容量判定）优先标记 `constexpr noexcept`。
- **MUST**：依赖编译期不变量的派生常量（如环形缓冲区掩码、寄存器位域）用 `consteval` 或 `static_assert` 保护。
- **MUST**：禁止用带参数的宏替代 `constexpr` / `consteval` 常量函数。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-082/main.cpp](../examples/day-082/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-082/main.cpp -o day82
./day82
```

观察重点：

- `IsPowerOfTwo` 可同时用于 `static_assert` 与运行期判断；
- `RingMask(kCapacity)` 在编译期求值，尝试把 `kCapacity` 临时改为 `100U` 验证编译报错。

### Exercise 01

源码：[examples/day-082/exercise-01.cpp](../examples/day-082/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-082/exercise-01.cpp -o day82-ex01
./day82-ex01
```

**练习任务**：扩展 `ProtocolTag` 增加 1 个校验维度（例如禁止 `major == 0 && minor == 0`），并分别验证合法常量编译通过、非法常量编译期失败。

## 自测与设计题

1. `constexpr` 函数和 `consteval` 函数在调用参数为运行期变量时，行为有什么本质区别？
2. 为什么在 `consteval` 函数内部写 `throw "msg"` 不会在嵌入式 `-fno-exceptions` 固件里引入运行期异常开销？

**设计题**：为一个 DMA 环形缓冲区设计编译期配置器，要求编译期强制校验 `capacity >= 16` 且为 2 的幂，并同时生成 `kMask` 与索引回绕纯函数 `Wrap(std::size_t index)`。请写出类型/函数草图、边界验证方式与 runtime/compile-time 分工。

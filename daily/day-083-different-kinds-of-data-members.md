# Day 83 · Different Kinds of Data Members：实例、static、const 与 mutable

> **一句话结论**：清楚划分实例数据成员、`static` 类级成员、`const` 不变成员与 `mutable` 成员的存储位置、生命周期、赋值影响与线程安全边界。

## 核心概念与代码

类的每个数据成员都在回答两个问题：**谁拥有它（实例 vs 类级）？它何时可变（初始化期 vs 运行期 vs `const` 语境下）？**

| 成员类型 | 存储位置 / 归属 | 生命周期 | 关键约束 |
| --- | --- | --- | --- |
| 普通实例成员 | 每个对象内 | 与对象相同 | 默认可变，参与拷贝/移动 |
| `const` 实例成员 | 每个对象内 | 与对象相同 | 必须在初始化列表中初始化；会使默认拷贝/移动赋值运算符变为 deleted |
| `inline static` 成员 | 静态存储区（全类共享 1 份） | 程序级 | 必须明确初始化顺序与并发同步（如 `std::atomic`） |
| `mutable` 实例成员 | 每个对象内 | 与对象相同 | 在 `const` 成员函数中也可修改；**不**改变物理 const 的并发风险 |

```cpp
#include <atomic>

class Sensor {
public:
    explicit Sensor(int offset) : offset_(offset) {}

    [[nodiscard]] int Calibrate(int raw) const noexcept {
        read_count_.fetch_add(1U, std::memory_order_relaxed);
        return raw + offset_;
    }

    [[nodiscard]] static unsigned ReadCount() noexcept {
        return read_count_.load(std::memory_order_relaxed);
    }

private:
    const int offset_;                                  // 不可变标定参数
    inline static std::atomic<unsigned> read_count_{0U}; // 全类共享原子计数
};
```

**阅读检查**：如果把 `read_count_` 换成普通 `unsigned` 而不是 `std::atomic<unsigned>`，当两个线程同时调用 `Calibrate` 时会发生什么？

> **边界小注**：**值语义边界**：如果一个类型打算放进 `std::vector` 并支持排序/赋值，**谨慎使用 `const` 或引用数据成员**——它们会禁用默认赋值运算符，推荐改为 `private` 普通成员 + 只读 getter（无 setter）。

## C vs Modern C++

C 常用文件级 `static` 全局变量承载模块统计量，作用域与类型脱节，且极易漏加同步：

```cpp
// C 风格：隐藏的文件级全局变量，难以表达它属于哪类资源
static unsigned g_sensor_read_count = 0U;

int sensor_calibrate(int raw, int offset) {
    ++g_sensor_read_count; // 非原子，多任务下存在数据竞争
    return raw + offset;
}
```

```cpp
// Modern C++：inline static 收敛到类作用域，用 std::atomic 显式表达并发契约
class DriverStats {
public:
    DriverStats() noexcept { instances_.fetch_add(1U, std::memory_order_relaxed); }
    ~DriverStats() noexcept { instances_.fetch_sub(1U, std::memory_order_relaxed); }

    [[nodiscard]] static unsigned Instances() noexcept {
        return instances_.load(std::memory_order_relaxed);
    }

private:
    unsigned tx_count_{0U};
    inline static std::atomic<unsigned> instances_{0U};
};
```

## 常见坑

1. **给普通值类型成员加 `const`**：结果类无法被拷贝/移动赋值，后续无法作为容器元素或状态成员被替换。
2. **`const` 成员函数内修改非同步的 `mutable` / `static` 变量**：打破 C++ 对 `const` 读操作无数据竞争的默认预期。
3. **只计入默认构造、漏计拷贝构造的实例计数**：一旦发生对象复制，析构次数多于构造计数，计数器下溢为巨大无符号数。

## Embedded 边界与规范

- **静态初始化顺序问题（SIOF）**：复杂的非平凡 `static` 成员在跨翻译单元时初始化顺序不确定；嵌入式固件中优先使用 `constexpr` 或 `inline static` 的平凡原子/标量类型。
- **ISR 与主循环并发**：`const` 成员函数并不自动等于“线程安全/ISR 安全”！只要里面修改了 `mutable` 成员或 `static` 变量，就必须使用原子操作、关中断临界区或互斥锁保护。
- **RAM 成本**：`static` 成员不增加单个对象实例的 `sizeof`，在大量实例化轻量对象（如传感器通道、协议帧）时可节省 RAM。

### 编码规范

- **MUST**：跨线程/ISR 共享的 `static` 或 `mutable` 状态必须显式使用 `std::atomic` 或同步原语保护。
- **SHOULD**：需要支持赋值的类避免使用 `const` 或引用数据成员；改用私有普通成员 + 只读访问器。
- **SHOULD**：`static` 数据成员优先使用 C++17 `inline static` 就地声明并初始化，避免声明与定义分离。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-083/main.cpp](../examples/day-083/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-083/main.cpp -o day83
./day83
```

观察重点：

- `a` 与 `b` 各自拥有独立的 `offset_`，但共享同一个 `Sensor::read_count_`；
- `a` 是 `const Sensor`，仍可调用 `Calibrate` 并安全递增原子计数。

### Exercise 01

源码：[examples/day-083/exercise-01.cpp](../examples/day-083/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-083/exercise-01.cpp -o day83-ex01
./day83-ex01
```

**练习任务**：观察 `DriverStats` 在内层作用域析构后 `Instances()` 的变化；思考如果给 `DriverStats` 添加拷贝构造（未递增 `instances_`），统计不变量会在哪里失真并修复它。

## 自测与设计题

1. 为什么带有 `const int offset_;` 的类通常不适合直接放进需要 `erase` / `sort` 的 `std::vector` 中？
2. `DriverStats` 的 `inline static std::atomic<unsigned> instances_{0U};` 为什么不适合用来表达某个具体 UART 通道的 `tx_count_`？

**设计题**：为一个多通道 SPI 驱动设计 `SpiChannel` 类，需记录每个通道独立的波特率（初始化后不可变）、每通道发送计数、以及驱动级总活跃通道数。请决定哪些字段用普通成员、`const`、`mutable` 或 `inline static std::atomic`，并说明赋值语义与并发策略。

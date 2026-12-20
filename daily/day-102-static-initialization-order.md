# Day 102 · Static Initialization Order：初始化顺序灾难、`constinit` 与按需构造

> **一句话结论**：理解跨翻译单元非局部 `static` 对象初始化顺序未定义（SIOF）的根源，掌握 **Construct On First Use（函数内局部 `static`）** 与 C++20 **`constinit`** 两种根治手段。

## 核心概念与代码

| 策略 | 初始化时机 | 能否运行期修改 | 适用场景 |
| --- | --- | --- | --- |
| 非局部动态 `static`（反例） | `main()` 之前，跨文件**顺序未定义** | 可变 | ❌ 禁止在构造中依赖其他全局对象 |
| 函数内局部 `static`（Construct On First Use） | 首次调用函数时（C++11 起线程安全） | 可加 `const` | 需要动态构造但要保证依赖先就绪 |
| `constinit`（C++20） | **编译期常量初始化**（零启动开销） | **可变**（不同于 `constexpr`） | 计数器、状态标志、零运行期初始化的全局静态对象 |

```cpp
// 1) Construct On First Use：保证依赖就绪且线程安全
const Config& GetConfig() {
    static const Config kInstance{"modem0", 250};
    return kInstance;
}

// 2) constinit：强制编译期初始化，允许运行期写入
constinit int g_boot_stage = 0;
```

**阅读检查**：`constinit` 与 `constexpr` 最大的区别是什么？（`constexpr` 隐含 `const` 且不可修改；`constinit` 只强制**初始化**发生在编译期，对象本身仍然可以修改。）

> **边界小注**：**显式依赖注入优于隐藏全局**：能通过构造函数或 `Init()` 显式传参的对象，尽量不要做成全局 `static`；只有在真正需要单一运行时服务入口时，才考虑 Construct On First Use。

## C vs Modern C++

```cpp
// 反例：b.cpp 的 g_cfg 与 a.cpp 的 g_log 跨翻译单元相互依赖，顺序随机
// b.cpp: Config g_cfg{LoadConfig()};
// a.cpp: Logger g_log{g_cfg.device_name}; // 可能读取到未构造的 g_cfg！
```

```cpp
// 正例：要么用函数内局部 static 延迟构造，要么用 constinit 固化初值
constinit Counters g_counters{}; // 零启动构造函数开销
```

## 常见坑

1. **跨 `.cpp` 全局对象互相依赖**：换编译器或调整链接对象文件顺序后突然崩溃。
2. **误以为 `constinit` 变量不可修改**：它只约束“必须常量初始化”，不代表变量是 `const`。
3. **忽略程序退出时的逆序析构依赖**：在某个静态对象析构函数里再次调用已经销毁的全局日志对象。

## Embedded 边界与规范

- **早启动阶段与 `.data`/`.bss` 段的确定性**：MCU 复位后 `Reset_Handler` 会清零 `.bss` 并拷贝 `.data`；标记 `constinit` 的对象直接落入 `.data`/`.bss`，不需要放进 `.init_array` 跑 C++ 动态构造函数，缩短启动时间且完全避免启动期隐式堆分配。
- **警惕局部 `static` 在 `-fno-threadsafe-statics` 下的行为**：部分极简裸机工具链会关闭线程安全静态初始化保护守卫（guard variable），在单线程主循环里安全，但在多任务/ISR 并发首次调用时必须改为 `constinit` 或在启动阶段显式初始化。

### 编码规范

- **MUST**：禁止非平凡的全局/命名空间级动态 `static` 对象在构造时依赖其他翻译单元的静态对象。
- **SHOULD**：全局可变计数器、状态结构优先标记 `constinit`（C++20/23），保证零启动期动态构造。
- **SHOULD**：在多线程/多任务环境下若需延迟构造只读配置，使用返回 `const T&` 的函数内局部 `static`；若工程启用了 `-fno-threadsafe-statics`，必须在启动期单线程阶段预热初始化。

## 可编译 Lab

### 主 Lab

源码：[examples/day-102/main.cpp](../examples/day-102/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-102/main.cpp -o day102
./day102
```

### Exercise 01

源码：[examples/day-102/exercise-01.cpp](../examples/day-102/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-102/exercise-01.cpp -o day102-ex01
./day102-ex01
```

**练习任务**：对比 `g_counters`（`constinit`）与 `GetCounters()`（局部 `static`）在编译期初始化要求、启动开销和首次调用同步机制上的差异。

## 自测与设计题

1. 什么是静态初始化顺序灾难（SIOF）？为什么同一文件内不会出现，跨文件却会出现？
2. `constinit` 和 `constexpr` 分别约束了什么？什么时候应该用 `constinit` 而不是 `constexpr`？

**设计题**：为一个 RTOS 固件设计全局运行诊断计数器（在启动后、任务调度前就可能被早期驱动递增）与只读设备配置表，说明分别使用 `constexpr`、`constinit` 还是局部 `static`，并解释原因。

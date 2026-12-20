# Day 99 · C++20 Modules & Header Units：模块接口隔离与平滑过渡

> **一句话结论**：理解 `#include` 文本拷贝的根源痛点与 C++20 模块（`.cppm`、`export`、分区、`module :private;`）及 C++23 `import std;` 的隔离模型，并在传统单文件/旧工具链环境中保持同样清晰的接口边界。

## 核心概念与代码

| 维度 | 传统 `#include` 头文件 | C++20 模块 / C++23 `import std;` |
| --- | --- | --- |
| 编译方式 | 每个 `.cpp` 重复文本展开与词法/语法解析 | 接口只编译一次为 BMI，导入复用 |
| 宏隔离 | 双向污染（头文件宏影响调用方，反之亦然） | 默认完全隔离（导入顺序无关） |
| 隐藏实现 | 依赖 `.h`/`.cpp` 分离或 PImpl | 仅 `export` 对外实体，内部辅助自动不可见 |

**可见性 vs 可达性**：如果导出函数 `MakeFoo()` 返回未导出的类型 `Foo`，外部代码不能直接写 `Foo x;`（不可见），但可以用 `auto x = MakeFoo();` 调用它的公有成员（可达）。在工程中，公共 API 的返回类型仍建议显式 `export`。

```cpp
// C++20 模块接口示意（.cppm）
export module modem.api;

export struct FrameSummary {
    std::string_view tag;
    std::size_t length{0U};
};

export FrameSummary ParseFrame(std::string_view raw) noexcept;

module :private;
// 以下实现细节与辅助函数不对导入方可见
```

**阅读检查**：为什么 `export module mylib.detail;` 在 C++20 语法上**不是** `mylib` 的子模块，而是一个完全独立的模块名？

> **边界小注**：**Facade / Stable API Boundary**：只导出调用方真正需要的类型与函数，把协议解析细节和辅助数据结构隐藏在模块内部（相当于编译单元级别的封装）。

## C vs Modern C++

在尚未全量迁移到 C++20 模块的嵌入式/跨平台工具链中，也可以先按模块化纪律组织传统头文件与匿名命名空间：

```cpp
// 传统头文件风险：把内部辅助函数和宏暴露给所有包含者
#define PARSE_SEP ':'
std::string_view ExtractTag(std::string_view raw); // 污染命名空间
```

```cpp
// 过渡期等价边界：公开 API 收敛在命名空间，内部辅助锁在匿名命名空间
namespace modem::api {
struct FrameSummary { std::string_view tag; std::size_t length{0U}; };
[[nodiscard]] FrameSummary ParseFrame(std::string_view raw) noexcept;
}
namespace {
[[nodiscard]] std::string_view ExtractTag(std::string_view raw) noexcept;
}
```

## 常见坑

1. **误以为带点号 `mylib.detail` 拥有父子访问权限**：语法上它与 `mylib` 完全独立，同一模块拆分必须用分区 `mylib:detail`。
2. **依赖 `#include` 顺序碰巧编译通过**：把前一个头文件的 `#include` 隐式泄漏当成依赖契约，换环境或转模块时立刻编译失败。
3. **不看交叉工具链支持就强推模块**：导致嵌入式 SDK、静态分析器或 IDE 无法解析 BMI。

## Embedded 边界与规范

- **工具链现实评估**：桌面/服务端编译器（MSVC、新版 Clang/GCC + CMake 3.28+）对模块支持日趋成熟；而部分 MCU 交叉编译链（旧版 `arm-none-eabi-gcc`、厂商 SDK）仍停留在传统头文件模型。
- **兼容性策略**：固件核心协议层保持“无宏泄露、自包含头文件、明确命名空间”，必要时通过薄包装兼容模块构建与传统 CMake/Make 构建。

### 编码规范

- **MUST**：无论是否使用 C++20 模块，都禁止把仅供内部实现使用的辅助函数放进公开接口命名空间或头文件。
- **SHOULD**：在模块接口中显式 `export` 公共返回类型，避免迫使调用方只能依赖 `auto`。
- **SHOULD**：拆分大型模块时使用模块分区（`M:part`），单文件隐藏实现使用 `module :private;`。

## 可编译 Lab

> 注：为确保在单文件严格编译门禁下跨工具链可运行，本课示例用命名空间 + 匿名命名空间模拟模块导出与 `module :private;` 隔离边界。

### 主 Lab

源码：[examples/day-099/main.cpp](../examples/day-099/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-099/main.cpp -o day99
./day99
```

### Exercise 01

源码：[examples/day-099/exercise-01.cpp](../examples/day-099/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-099/exercise-01.cpp -o day99-ex01
./day99-ex01
```

**练习任务**：在 `exercise-01.cpp` 的匿名命名空间中新增 `Clamp(int value, int lo, int hi)` 辅助函数，只通过 `math_unit` 对外暴露安全入口，并注释说明它对应模块里的哪一层。

## 自测与设计题

1. C++20 模块相比传统 `#include` 头文件，解决了哪两类最核心的工程痛点？
2. 解释模块中“可见性（Visibility）”和“可达性（Reachability）”的区别。

**设计题**：为一个需同时支持 PC（CMake + GCC/Clang C++23）和 MCU 交叉编译链的通信协议库设计模块/头文件边界方案，说明哪些类型对外导出、哪些隐藏在内部、以及如何避免宏污染。

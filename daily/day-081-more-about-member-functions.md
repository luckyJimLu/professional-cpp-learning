# Day 81 · More About Member Functions：const、static 与 ref-qualifier

> **一句话结论**：熟练运用 `const` 成员函数、`static` 成员函数与 ref-qualifiers（`&` / `&&` / `const &`）把调用前提、对象可变性与值类别约束直接编码进函数签名。

## 核心概念与代码

成员函数尾部的限定符不是装饰，而是编译器强制执行的契约：

- **`const` 限定符**：承诺不修改对象的逻辑状态（允许对 `const T` 与 `const T&` 调用）。读取、校验、格式化等查询接口默认应标 `const`。
- **`static` 限定符**：无 `this` 指针，不能访问非静态成员。适合实现与具体实例无关的规则校验（如 `CommandName::IsAllowed(std::string_view)`、`SensorReading::IsInRange(int)`）和命名构造函数。
- **ref-qualifiers（`&` / `const &` / `&&`）**：
  - `const std::string& Get() const & noexcept`：只允许在**具名左值**上返回内部引用，避免调用方在临时对象上拿到悬垂引用；
  - `std::string Take() && noexcept`：只允许在**右值**（临时对象或显式 `std::move`）上把内部 `std::string` 移走，零拷贝且不破坏仍在使用的左值对象。

```cpp
#include <string>
#include <string_view>
#include <utility>

class CommandName {
public:
    explicit CommandName(std::string v) : value_(std::move(v)) {}

    [[nodiscard]] std::string_view View() const noexcept { return value_; }

    [[nodiscard]] static bool IsAllowed(std::string_view v) noexcept {
        return v == "AT" || v == "AT+CSQ";
    }

    // 仅左值可借用内部引用，防止 CommandName{"AT"}.Get() 留下悬垂引用
    [[nodiscard]] const std::string& Get() const & noexcept { return value_; }

    // 仅右值可移走内部字符串
    [[nodiscard]] std::string Take() && noexcept { return std::move(value_); }

private:
    std::string value_;
};
```

**阅读检查**：如果一个成员函数不依赖任何实例字段，它是否应该改成 `static`？如果一个 getter 返回 `const std::string&`，加上 `&` ref-qualifier 会不会堵住临时对象悬垂的漏洞？

> **边界小注**：**Fluent / Builder 接口**：链式构建器通常在 `&&` 与 `&` 重载上区分“就地修改返回 `*this`”和“临时对象右值传递”，避免返回局部临时引用。

## C vs Modern C++

C 语言没有成员限定符，所有约束只能靠参数类型 `const T*` 和命名习惯维持，也无法在编译期禁止“从临时返回值里取成员地址”：

```cpp
// C 风格：常量性与无实例依赖都依赖调用者自觉
int command_is_allowed(const char* cmd);
const char* command_get(const struct CommandName* self);
```

```cpp
// Modern C++：编译器直接拒绝在临时对象上借用引用、在 const 对象上调用修改接口
CommandName cmd{"AT+CSQ"};
const std::string& ref = cmd.Get();              // OK：cmd 是左值
std::string moved = std::move(cmd).Take();       // OK：右值显式移走
// const std::string& bad = CommandName{"AT"}.Get(); // 建议删掉或仅提供 const & 以编译期拦截
```

> 注：如果只声明 `const std::string& Get() const &` 而不提供 `&&` 重载，对临时对象 `CommandName{"AT"}.Get()` 会直接编译失败，这正是防止悬垂引用的常用防线。

## 常见坑

1. **忘记给 getter 加 `const`**：导致 `const T&` 参数根本无法调用读取函数，逼着下游去除 `const`。
2. **返回内部成员引用却不加 `&` ref-qualifier**：`const auto& name = MakeCommand().Get();` 编译通过但运行时悬垂引用 UB。
3. **滥用 `static` 成员函数访问全局可变状态**：表面上像工具函数，实际上隐藏了模块级共享副作用，破坏单元测试隔离。

## Embedded 边界与规范

在嵌入式模块中：

- **只读数据放 Flash / ROM**：配合 `const` 成员函数，只读配置对象可以被安全地放在 `.rodata`（Flash）而不占用稀缺的 RAM。
- **`static` 工具函数的可测性**：像 `SensorReading::IsInRange(int)` 这样的纯函数无需 mock 硬件实例，直接在 host 端做单元测试覆盖边界值。
- **零拷贝移交**：在消息队列或帧解析管线中，用 `Take() &&` 把已完成解析的 `std::string` / 缓冲移交给下游任务，避免额外堆拷贝，减少中断/实时上下文抖动。

### 编码规范

- **MUST**：所有不修改对象逻辑状态的查询成员函数必须标记 `const`。
- **SHOULD**：不访问 `this` 的校验/解析/构造辅助函数改为 `static`。
- **SHOULD**：返回内部成员引用的 getter 考虑添加 `const &` ref-qualifier，阻断临时对象悬垂引用。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-081/main.cpp](../examples/day-081/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-081/main.cpp -o day81
./day81
```

观察重点：

- `CommandName::IsAllowed(c.View())` 不依赖实例状态；
- `c.Get()` 在左值上返回借用引用，`std::move(c).Take()` 在右值上转移内部字符串。

### Exercise 01

源码：[examples/day-081/exercise-01.cpp](../examples/day-081/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-081/exercise-01.cpp -o day81-ex01
./day81-ex01
```

**练习任务**：给 `SensorReading` 尝试添加非 `const` 版本与 `const` 版本接口，并用 `const SensorReading` 验证哪些调用会被编译器拦截；说明 `IsInRange` 为何应保持 `static noexcept`。

## 自测与设计题

1. 为什么在 `const CommandName&` 上可以调用 `View()` 和 `Get()`，却不能调用 `Take()`？
2. `static` 成员函数能否同时标记为 `const` 或 `virtual`？为什么？

**设计题**：为一个串口 AT 命令解析器设计 `CommandFrame` 类，需要同时支持“只读检查命令名”、“在右值上零拷贝移交 payload”以及“不构造实例即可校验命令合法性”。请给出类声明草图、限定符选择理由与边界测试点。

# Day 106 · Template Specialization vs Inheritance：特化、偏特化与继承取舍

> **一句话结论**：类模板全特化是独立重写、不继承主模板任何成员；彻底替换特定类型底层实现用特化，保留通用逻辑并扩展新能力用继承或组合。

## 核心概念与代码

| 手段 | 保留主模板成员 | 适用目的 |
| --- | --- | --- |
| 全特化 `template <> class Slot<const char*>` | 否（从零重写） | 替换特定类型的底层存储/语义 |
| 偏特化 `template <typename T> struct IsPtr<T*>` | 否 | 匹配一族类型特征（仅类模板支持） |
| 继承模板 `NamedSlot<T> : public Slot<T>` | 是 | 复用通用存储并增量扩展方法 |
| 别名模板 `using TaggedValue = NamedSlot<T>` | — | 简化冗长模板类型名 |

```cpp
// 全特化：为 const char* 拥有 std::string，消除浅指针悬垂
template <>
class Slot<const char*> {
public:
    explicit Slot(std::string_view text) : value_(text) {}
    [[nodiscard]] std::string_view Get() const noexcept { return value_; }
private:
    std::string value_;
};

// 继承模板：复用 Slot<T> 并增量新增 name_
template <typename T>
class NamedSlot : public Slot<T> {
public:
    NamedSlot(std::string name, T value)
        : Slot<T>(std::move(value)), name_(std::move(name)) {}
    [[nodiscard]] const std::string& Name() const noexcept { return name_; }
private:
    std::string name_;
};
```

## C vs Modern C++

```cpp
// 易踩坑：函数模板全特化（不参与重载决议，受重载顺序影响）
template <typename T> bool IsPtr(T) { return false; }
template <> bool IsPtr<int*>(int*) { return true; }

// 推荐：类模板偏特化做类型萃取（或直接用 <type_traits> 的 std::is_pointer_v）
template <typename T> struct IsPointerType : std::false_type {};
template <typename T> struct IsPointerType<T*> : std::true_type {};
```

## 常见坑

1. **误以为类模板特化会继承主模板成员**：漏写 `Get()` 等既有方法会导致调用方直接报错。
2. **试图写函数模板偏特化**：C++ 语法不允许函数模板偏特化，应改用重载或 `if constexpr`。
3. **特化版破坏主模板对外契约**：返回值或异常语义不一致，会让泛型调用代码失效。

## Embedded 边界与规范

- **统一配置别名**：用 `template <typename T> using DmaBuffer = StaticRing<T, 128U>;` 收口容量配置；为 `bool` 等场景做紧凑位存储时才考虑特化。
- **MUST**：扩展通用模板的新行为时用继承或组合，不要误用模板特化复制粘贴。
- **SHOULD**：函数定制优先普通重载或 `if constexpr`，优先复用 `<type_traits>`。

## 可编译 Lab

- 主 Lab：[examples/day-106/main.cpp](../examples/day-106/main.cpp)
- 练习：[examples/day-106/exercise-01.cpp](../examples/day-106/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-106/main.cpp -o day106 && ./day106
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-106/exercise-01.cpp -o day106-ex01 && ./day106-ex01
```

**练习任务**：验证 `IsPointerType<const int*>::value`，说明为什么它已被 `IsPointerType<T*>` 匹配。

## 自测与设计题

1. 全特化 `Slot<const char*>` 与继承 `NamedSlot<T> : public Slot<T>` 在复用机制上有何本质区别？
2. 为什么函数模板定制通常推荐普通重载而非函数模板全特化？
3. **设计题**：为配置存储类 `ConfigSlot<T>` 设计方案：当 `T` 为 `const char*` 时必须安全拷贝成 `std::string`，同时提供一个带标签名的扩展版本，说明分别采用哪种手段。

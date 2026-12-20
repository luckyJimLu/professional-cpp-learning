# Day 97 · Casts in Inheritance Hierarchies：static_cast、dynamic_cast 与零 RTTI 替代

> **一句话结论**：掌握继承体系内 `static_cast` 与 `dynamic_cast` 的安全边界，理解 RTTI 的开销，并在嵌入式 `-fno-rtti` 环境下掌握基于显式类型标签的受控转型替代方案。

## 核心概念与代码

遇到 `Base&` 却想调用派生类特有方法时，按以下优先级决策：

1. **首选：把操作提升为基类虚函数**（消除 downcast，遵循多态设计）；
2. **通用 C++：使用 `dynamic_cast`**（依赖 RTTI，运行期校验真实动态类型，指针版失败返回 `nullptr`）；
3. **零 RTTI 嵌入式（`-fno-rtti`）：显式 `Kind()` 枚举标签 + 受控 `static_cast`**（零 RTTI 表开销、无异常，但必须由维护者保证 `Kind()` 与真实类型一一对应）。

```cpp
// 1) 通用 C++（开启 RTTI）
void InspectWithDynamicCast(const DriverBase& drv) {
    if (const auto* uart = dynamic_cast<const UartDriver*>(&drv)) {
        // 安全访问 uart->Baud()
        (void)uart;
    }
}

// 2) 零 RTTI 嵌入式替代：显式 Kind() 标签 + 受控 static_cast
void InspectWithoutRtti(const DriverBase& drv) {
    if (drv.Kind() == DriverKind::Uart) {
        const auto& uart = static_cast<const UartDriver&>(drv);
        (void)uart;
    }
}
```

**阅读检查**：如果某天新增了一个 `CanDriver` 却忘记让它返回 `DriverKind::Can`（误复制粘贴成 `DriverKind::Uart`），`InspectWithoutRtti` 会发生什么？

> **边界小注**：**避免到处 `dynamic_cast` 链**：如果代码里出现一长串 `if (dynamic_cast<A*>) ... else if (dynamic_cast<B*>) ...`，通常说明应该把差异行为放进虚函数或使用 Visitor 模式，而不是在外部不断拆箱判断类型。

## C vs Modern C++

C 和早期 C++ 常用裸 C-style cast `(UartDriver*)drv`，它绕过全部类型检查，甚至在多继承中静默丢失指针偏移调整：

```cpp
// C 风格：无安全校验、可读性差、多继承下极易算错地址
const UartDriver* uart = (const UartDriver*)&drv;
```

```cpp
// Modern C++：转型意图显式、可搜索、可被编译器与静态分析工具审查
if (const auto* uart = dynamic_cast<const UartDriver*>(&drv)) {
    std::cout << uart->Baud() << '\n';
}
```

## 常见坑

1. **盲目 `static_cast<Derived*>(base)`**：类型不匹配时编译正常、运行期直接触发内存越界 UB。
2. **`dynamic_cast` 指针结果不判空就解引用**：碰到非目标派生类时直接空指针崩溃。
3. **用 `if (dynamic_cast<...>)` 链条替代多态**：每次新增派生类都要全局搜索修改所有分支，违背开闭原则。

## Embedded 边界与规范

- **`-fno-rtti` 是许多固件的默认门禁**：关闭 RTTI 会消除所有 `typeinfo` 元数据与类型名字符串，显著节省 Flash 空间，同时消除 `dynamic_cast` 不确定的遍历耗时。
- **确定性替代方案**：显式 `enum class DriverKind : std::uint8_t` 配合虚方法 `Kind()` 或构造时写入的不可变标签字段，既可在 `-fno-rtti -fno-exceptions` 下工作，又保持 O(1) 确定性时间。

### 编码规范

- **MUST**：禁止使用 C 风格强转进行继承体系内的指针/引用转型。
- **SHOULD**：优先通过虚函数多态消除向下转型；确实需要时，通用代码用 `dynamic_cast`，`-fno-rtti` 固件用集中校验的 `Kind()` + `static_cast`。
- **MUST**：对 `dynamic_cast` 的指针返回值必须判空后解引用。

## 可编译 Lab

### 主 Lab

源码：[examples/day-097/main.cpp](../examples/day-097/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-097/main.cpp -o day97
./day97
```

观察重点：

- 对比 `InspectWithDynamicCast`（指针版返回 `nullptr` 安全分支）与 `InspectWithoutRtti`（标签匹配后执行 `static_cast`）；
- 可尝试加上 `-fno-rtti` 重新编译，观察 `dynamic_cast` 会编译失败而 `Kind()` + `static_cast` 方案依然可用（拆分测试时）。

### Exercise 01

源码：[examples/day-097/exercise-01.cpp](../examples/day-097/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-097/exercise-01.cpp -o day97-ex01
./day97-ex01
```

**练习任务**：先思考能否给 `Frame` 增加一个虚方法（如 `FormatDetails()`）从而彻底删掉 `Handle()` 中的 `dynamic_cast`。

## 自测与设计题

1. `dynamic_cast<Derived*>(base_ptr)` 与 `dynamic_cast<Derived&>(base_ref)` 在转型失败时行为有什么区别？
2. 为什么许多嵌入式 RTOS 固件会开启 `-fno-rtti`，此时应如何替代 `dynamic_cast`？

**设计题**：为一个包含 `UartDriver`、`SpiDriver`、`I2cDriver` 的固件设备注册表设计诊断接口：要求支持在 `-fno-rtti -fno-exceptions` 下打印各驱动特有配置（波特率 / 时钟频率 / 从机地址），请比较“全虚接口 `DumpConfig()`”与“`Kind()` 标签 + `static_cast`”两种方案的取舍。

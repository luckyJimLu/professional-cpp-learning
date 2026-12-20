# Day 95 · Multiple Inheritance：多重继承、接口 Mixin 与菱形虚继承边界

> **一句话结论**：分清“正交纯虚接口多重继承（推荐）”与“带状态菱形继承（谨慎）”，掌握 `virtual` 继承消除重复基类子对象的初始化规则与成本。

## 核心概念与代码

1. **正交接口多重继承（安全、常用）**：基类只有纯虚方法与虚析构，没有数据成员。派生类 `UartEndpoint` 可以同时以 `IReadable&` 和 `IWritable&` 暴露不同视角，无状态重复、无构造顺序纠结。
2. **带状态菱形继承（高风险、少用）**：如果 `RxUnit` 与 `TxUnit` 都普通继承 `DeviceBase`，那么 `Transceiver` 里会出现**两份** `DeviceBase`，写 `trx.id` 直接编译报错（二义性）。加上 `virtual` 继承后：
   - `Transceiver` 内存中只保留 **1 份** `DeviceBase` 子对象；
   - **关键规则**：虚基类 `DeviceBase(device_id)` 必须由最派生类 `Transceiver` 在初始化列表中直接调用，`RxUnit` / `TxUnit` 对它的构造调用会被忽略。

```cpp
struct DeviceBase {
    int id{0};
    explicit DeviceBase(int device_id) noexcept : id(device_id) {}
    virtual ~DeviceBase() = default;
};

struct RxUnit : virtual DeviceBase {
    explicit RxUnit(int device_id) noexcept : DeviceBase(device_id) {}
};

struct TxUnit : virtual DeviceBase {
    explicit TxUnit(int device_id) noexcept : DeviceBase(device_id) {}
};

struct Transceiver final : RxUnit, TxUnit {
    explicit Transceiver(int device_id) noexcept
        : DeviceBase(device_id), RxUnit(device_id), TxUnit(device_id) {}
};
```

**阅读检查**：如果 `Transceiver` 忘记显式写出 `: DeviceBase(device_id)`，编译器会报错还是默默调用 `RxUnit` 里写的 `DeviceBase(device_id)`？（答案：如果 `DeviceBase` 无默认构造函数，直接编译失败；若有默认构造，则静默调用默认构造！）

> **边界小注**：**Interface Segregation Principle（接口隔离原则）**：与其定义一个臃肿的 `IDevice` 塞满读/写/复位/休眠，不如拆成 `IReadable`、`IWritable`、`Resettable`，让只读消费者只依赖 `IReadable&`。

## C vs Modern C++

C 通常把多个结构体嵌套进一个大 struct，并用 `offsetof` / `container_of` 宏从成员地址反推宿主对象地址，极易在调整字段布局时出错：

```cpp
// C 风格：手动维护多个 ops 指针 + container_of 宏反算宿主指针
struct UartEndpoint {
    struct ReadableOps r_ops;
    struct WritableOps w_ops;
};
```

```cpp
// Modern C++：编译器自动完成多重接口的 this 指针偏移调整
class UartEndpoint final : public IReadable, public IWritable {
public:
    [[nodiscard]] std::string_view Read() const noexcept override { return buffer_; }
    void Write(std::string_view data) noexcept override { buffer_ = data; }
private:
    std::string_view buffer_{"empty"};
};
```

## 常见坑

1. **菱形继承忘记加 `virtual`**：对象内存在两份基类状态，读写字段产生二义性或状态不同步。
2. **误以为中间类会初始化虚基类**：实际由最派生类负责调用虚基类构造函数，漏写可能静默退回默认构造。
3. **两个接口继承导致误以为“指针数值一定相等”**：把 `UartEndpoint*` 转成第二个基类 `IWritable*` 时，编译器可能做非零地址偏移；不要用 `reinterpret_cast` 或 `void*` 绕过类型系统强转。

## Embedded 边界与规范

- **内存与代码膨胀**：`virtual` 继承会给每个派生对象引入额外的虚基类偏移信息（vbptr 或 vtable offset），并增加构造/转型路径复杂度；在资源紧张的 MCU 上应尽量避免带状态虚继承。
- **多个 `vptr` 的现实成本**：实现多个纯虚接口时，单个对象实例可能携带多个 `vptr`（每个多态基类视图一个），需要关注 `sizeof` 增长；但接口拆分带来的解耦收益通常值得这点静态开销。
- **跨模块只暴露最小视图**：把 `&ep` 作为 `IReadable&` 传给解析任务、作为 `IWritable&` 传给发送任务，天然限制权限。

### 编码规范

- **SHOULD**：多重继承仅用于**多个正交的纯虚接口**（无数据成员）。
- **MUST**：避免带状态的菱形继承；若确实无法避免，必须使用 `virtual` 继承并在最派生类中显式初始化虚基类。
- **SHOULD**：遇到两个继承基类存在同名方法冲突时，明确重写或用 `using Base::Func;` 消歧，不要留给调用方猜测。

## 可编译 Lab

### 主 Lab

源码：[examples/day-095/main.cpp](../examples/day-095/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-095/main.cpp -o day95
./day95
```

观察重点：

- `UartEndpoint` 同时作为 `IReadable&` 和 `IWritable&` 使用；
- `Transceiver` 通过 `virtual DeviceBase` 保证 `RxUnit*` 与 `TxUnit*` 转换到 `DeviceBase*` 指向**同一地址**（`same_base=1`）。

### Exercise 01

源码：[examples/day-095/exercise-01.cpp](../examples/day-095/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-095/exercise-01.cpp -o day95-ex01
./day95-ex01
```

**练习任务**：给示例新增一个组合实现（持有 `Resettable` / 日志引用成员），对比多重纯虚接口继承与成员组合在接口依赖与 `sizeof` 上的差异。

## 自测与设计题

1. 为什么“多重继承纯虚接口”被广泛接受，而“多重继承带状态实现类”通常被建议改用组合？
2. 在虚继承菱形结构中，由谁负责调用虚基类 `DeviceBase` 的构造函数？

**设计题**：为一个既支持日志输出、又支持硬件复位和只读状态查询的 `CanController` 设计接口方案。请说明如何拆分接口（ISP），哪些关系用多重纯虚接口继承、哪些用成员组合，并说明在 `-fno-rtti` 固件下如何避免指针强转错误。

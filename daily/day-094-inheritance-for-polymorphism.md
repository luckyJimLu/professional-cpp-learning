# Day 94 · Inheritance for Polymorphism：纯虚函数、抽象基类与运行期多态接口

> **一句话结论**：掌握如何用纯虚函数（`= 0`）与抽象基类定义稳定的运行期多态接口，并明确多态传参、虚析构与所有权边界。

## 核心概念与代码

当系统存在真实的运行时替换需求（如 UART 与 Loopback 两种传输通道共用同一套发送流程），把稳定边界抽成**抽象基类**：

- `virtual ~ITransport() = default;`：确保通过基类指针销毁派生对象时完整执行析构链；
- `= 0` 纯虚方法：禁止直接实例化 `ITransport`，强制每个具体派生类实现全部契约；
- 派生类使用 `override` 校验签名，叶子实现标 `final`（衔接 Day 92），便于编译器去虚化（devirtualization）。

```cpp
#include <string_view>

class ITransport {
public:
    virtual ~ITransport() = default;
    [[nodiscard]] virtual std::string_view Name() const noexcept = 0;
    [[nodiscard]] virtual bool Send(std::string_view payload) noexcept = 0;
};

class UartTransport final : public ITransport {
public:
    [[nodiscard]] std::string_view Name() const noexcept override { return "UART"; }
    [[nodiscard]] bool Send(std::string_view payload) noexcept override {
        bytes_sent_ += payload.size();
        return !payload.empty();
    }

private:
    std::size_t bytes_sent_{0U};
};
```

**阅读检查**：如果调用方把 `void SendFrame(ITransport& t)` 误写成 `void SendFrame(ITransport t)`，抽象基类会在什么时候报错？这比普通可实例化基类静默切片安全在哪里？

> **边界小注**：**Strategy / Dependency Inversion**：`SendFrame` 只依赖抽象接口 `ITransport&`，新增 CAN / RTT / Mock 实现时无需修改调用方代码。

## C vs Modern C++

C 通常通过“函数指针表结构体 + `void* ctx`”手动实现运行期多态，缺乏签名绑定与析构配对保护：

```cpp
// C 风格：手动维护 vtable 和 void* 上下文，容易漏填函数指针或类型错配
struct TransportOps {
    const char* name;
    int (*send)(void* ctx, const char* data, std::size_t len);
    void (*destroy)(void* ctx);
};
```

```cpp
// Modern C++：编译器自动生成虚表、强类型校验 override 并绑定析构链
bool SendFrame(ITransport& transport, std::string_view frame) noexcept {
    return transport.Send(frame); // 无需手动传 ctx，不会漏填函数指针
}
```

## 常见坑

1. **多态基类漏写虚析构函数**：通过 `std::unique_ptr<ITransport>` 销毁派生对象时未调用派生析构，直接构成 UB。
2. **试图实例化抽象基类或按值存进容器**：`std::vector<ITransport>` 无法编译，必须使用借用引用包装或智能指针。
3. **在单实现场景过度抽象**：只有一种具体驱动且无需替换测试时，强行套 `I*` 接口只会增加阅读跳转与间址成本。

## Embedded 边界与规范

- **Host Unit Test 与板端 HAL 解耦**：业务协议层依赖 `ITransport&`，板端注入 `UartTransport`，CI 主机端注入 `LoopbackTransport` / Fake Transport，无需硬件即可覆盖状态机与错误路径。
- **栈/静态存储优先**：在无堆固件中，不需要 `std::unique_ptr<ITransport>` 才能多态；直接把 `UartTransport` 放在静态区或栈上，再以 `ITransport&` 借用给业务模块，零堆分配。
- **ISR 边界**：避免在高频中断服务例程内经由多层虚函数分派；中断里做最小搬运，多态分发放在任务上下文。

### 编码规范

- **MUST**：多态抽象基类必须声明 `virtual ~Base() = default;`（或受保护非虚析构，若明确禁止通过基类指针 `delete`）。
- **MUST**：多态函数参数必须使用引用（required borrow）或指针（optional borrow），禁止按值传递。
- **SHOULD**：纯接口类不保存可变数据成员，防止多重继承或实现演进时引入状态耦合。

## 可编译 Lab

### 主 Lab

源码：[examples/day-094/main.cpp](../examples/day-094/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-094/main.cpp -o day94
./day94
```

观察重点：

- `std::vector<std::unique_ptr<ITransport>>` 持有不同派生实现，`SendFrame(*t, "AT+CSQ")` 按运行期真实类型分派；
- 离开 `main()` 时，因 `~ITransport()` 为 `virtual`，派生对象析构安全。

### Exercise 01

源码：[examples/day-094/exercise-01.cpp](../examples/day-094/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-094/exercise-01.cpp -o day94-ex01
./day94-ex01
```

**练习任务**：新增 `ClampedSensor final : public ISensor`，把读数钳位到 `[0, 3300]` mV，验证在不修改 `PrintReading(const ISensor&)` 的前提下完成扩展。

## 自测与设计题

1. 抽象基类相比“带默认空实现的普通虚基类”有什么编译期优势？
2. 为什么嵌入式固件中“不堆分配”依然可以使用运行期多态？

**设计题**：为一个低功耗传感器节点设计 `ISensor` 抽象接口与两种实现（真实 I2C 驱动与 host 端回放 Fake），要求：不强制堆分配、支持 `const` 只读查询、明确 `lifetime` 与错误返回方式。

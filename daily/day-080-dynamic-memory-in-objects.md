# Day 80 · Dynamic Memory Allocation in Objects：动态成员与 Rule of Zero

> **一句话结论**：当对象内部需要运行时决定大小的存储时，掌握如何通过 RAII 成员（Rule of Zero）或显式独占语义（`std::unique_ptr`）守住所有权、异常安全与嵌入式实时边界。

## 核心概念与代码

当类直接持有裸 owning pointer（如 `std::byte* data_`）时，编译器默认生成的：

- 拷贝构造函数会**浅拷贝指针**，两个对象析构时触发 `double-free`；
- 拷贝赋值会**覆盖旧指针**导致内存泄漏，并同样造成 `double-free`；
- 默认析构函数**不会释放**堆内存，造成泄漏。

现代 C++ 按以下优先级处理对象内动态内存：

1. **Rule of Zero（首选）**：把动态存储交给标准 RAII 成员（`std::vector<std::byte>`、`std::string` 等），不自定义析构、拷贝和移动函数。
2. **独占移动语义（Move-only）**：若对象表示固定容量但运行时创建的缓冲或硬件句柄（不允许意外深拷贝），用 `std::unique_ptr<std::byte[]>` 持有存储，显式 `= delete` 拷贝操作，并在移动时用 `std::exchange` 归零源对象的 `size_` 不变量。
3. **Rule of Five（最后手段）**：仅在自己实现底层分配器、句柄封装或定制 COW / SBO 容器时，才手写全部 5 个特殊成员函数。

```cpp
#include <cstddef>
#include <memory>
#include <utility>

class DynamicBuffer {
public:
    explicit DynamicBuffer(std::size_t size)
        : data_(size == 0U ? nullptr : std::make_unique<std::byte[]>(size)),
          size_(size) {}

    DynamicBuffer(const DynamicBuffer&) = delete;
    DynamicBuffer& operator=(const DynamicBuffer&) = delete;

    DynamicBuffer(DynamicBuffer&& other) noexcept
        : data_(std::move(other.data_)),
          size_(std::exchange(other.size_, 0U)) {}

    DynamicBuffer& operator=(DynamicBuffer&& other) noexcept {
        if (this != &other) {
            data_ = std::move(other.data_);
            size_ = std::exchange(other.size_, 0U);
        }
        return *this;
    }

    [[nodiscard]] std::size_t Size() const noexcept { return size_; }

private:
    std::unique_ptr<std::byte[]> data_;
    std::size_t size_{0U};
};
```

**阅读检查**：把类里的每个成员标注为“对象独占”、“共享所有”、“借用视图”或“编译期常量”。只要出现“裸指针且注释写着需要记得 delete”，就说明应该先重构所有权边界。

> **边界小注**：**RAII（Resource Acquisition Is Initialization）**：构造成功即建立资源与长度不变量，析构自动归还。

## C vs Modern C++

C 风格把分配、错误回滚和释放分散在成对的 `init` / `deinit` 调用中，调用者一旦漏调或中途 `return` 就会泄漏：

```cpp
// C 风格：裸指针 + 手动配对释放，易发生浅拷贝与泄漏
struct CBuffer {
    unsigned char* data;
    std::size_t size;
};

int c_buffer_init(CBuffer* buf, std::size_t n) {
    buf->data = static_cast<unsigned char*>(std::malloc(n));
    if (!buf->data) return -1;
    buf->size = n;
    return 0;
}
void c_buffer_destroy(CBuffer* buf) {
    std::free(buf->data);
    buf->data = nullptr;
    buf->size = 0;
}
```

```cpp
// Modern C++：RAII 成员直接绑定生命周期，默认禁止不安全的隐式浅拷贝
#include <vector>

class SafePacketBuffer {
public:
    explicit SafePacketBuffer(std::size_t capacity) : storage_(capacity) {}
    // Rule of Zero：析构、拷贝、移动均由 std::vector 正确维护
    [[nodiscard]] std::size_t Size() const noexcept { return storage_.size(); }

private:
    std::vector<std::byte> storage_;
};
```

Modern C++ 的核心价值是把“谁负责释放、能否拷贝、移动后状态如何”写进类型系统，而不是依赖注释约定。

## 常见坑

1. **裸 owning pointer 使用默认拷贝**：两个对象共享同一块堆内存，作用域结束时触发 `double-free` 或悬垂写。
2. **只手写析构函数却忽略拷贝/移动语义**：违反 Rule of Three/Five，编译器仍会生成危险的浅拷贝。
3. **在实时路径使用 `std::vector` 隐式扩容**：触发不可预测的堆分配、内存碎片与 WCET 抖动。

## Embedded 边界与规范

在 MCU / RTOS 固件中，动态内存的核心风险不是“能不能分配”，而是**分配时机、上界与碎片**：

- **Init-only Allocation（启动期分配）**：允许在系统启动阶段根据硬件配置（如 `DynamicBuffer rx{cfg.rx_size}`）一次性分配；进入实时循环或 ISR 后禁止再次分配、禁止 `std::vector::push_back` 隐式扩容。
- **确定性失败模型**：在禁用异常（`-fno-exceptions`）的固件中，使用 `std::nothrow` 或预分配静态池（如 `std::array` / `pmr::monotonic_buffer_resource`）并在初始化阶段返回错误码。
- **移动后的不变量**：`DynamicBuffer` 被 `std::move` 后，`data_` 为空且 `size_` 必须同步清零（`std::exchange`），防止消费者按旧 `size_` 越界访问空指针。

### 编码规范

- **MUST**：类内禁止直接持有裸 owning pointer；动态存储优先交给 `std::vector` / `std::string` / `std::unique_ptr`。
- **MUST**：自定义移动构造或移动赋值时，必须保证源对象仍处于有效且可析构状态（指针置空、长度归零）。
- **SHOULD**：在 `-Wall -Wextra -Wconversion -Wpedantic` 下编译通过，并为只读查询函数加上 `[[nodiscard]]` 和 `noexcept`。

## 可编译 Lab

所有程序均为独立 C++23 源文件，包含自己的 `main` 函数。

### 主 Lab

源码：[examples/day-080/main.cpp](../examples/day-080/main.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-080/main.cpp -o day80
./day80
```

观察重点：

- `rx` 写入第 3 字节后，`std::move(rx)` 转移所有权；
- 移动后 `rx.Size()` 变为 `0`，`moved.Size()` 保持 `16`。

### Exercise 01

源码：[examples/day-080/exercise-01.cpp](../examples/day-080/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-080/exercise-01.cpp -o day80-ex01
./day80-ex01
```

**练习任务**：对示例进行改造，覆盖边界条件（如 `size == 0`、自移动赋值 `buf = std::move(buf)`、越界读写），并在注释中明确 ownership / lifetime / failure contract。

## 自测与设计题

1. 相比裸 `std::byte*` + `std::size_t`，`std::vector<std::byte>` 或 `std::unique_ptr<std::byte[]>` 各自适合表达什么所有权契约？
2. 为什么 `DynamicBuffer` 的移动构造函数里必须用 `std::exchange(other.size_, 0U)`，而不是直接写 `size_(other.size_)`？

**设计题**：Modem RX buffer 在启动时按配置创建（最大 2 KiB），初始化后不允许扩容，且需要支持在 `Session` 对象之间转移所有权（不允许复制）。请给出类型草图、ownership / lifetime、失败模型、并发约束和测试策略。

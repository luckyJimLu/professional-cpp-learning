# Day 45 · Use Templates for Generic Data Structures and Algorithms

> **一句话结论**：下面的算法实际上有 contract：元素必须能比较。

## 核心概念与代码

### 先用白话建立概念

- **模板参数**：编译期提供的类型或值。
- **concept**：约束模板可接受操作的条件。

### 跟着本课实验走一遍

1. 读固定容量与正容量检查。
2. Push 三个值。
3. 第四次失败。
4. 按顺序 Pop。
5. 验证空队列行为。

先尝试口头预测，再到「可编译 Lab」运行。下面原有概念、图示与接口对照用于解释这些步骤，短代码片段不一定能单独编译；完整程序以本课 `main.cpp` 为准。

### 1. 泛型不是“任何类型都能传”

下面的算法实际上有 contract：元素必须能比较。

```cpp
template <typename T>
const T& Max(const T& lhs, const T& rhs) {
  return lhs < rhs ? rhs : lhs;
}
```

真正重要的不是 `T`，而是算法需要什么能力。

C++23 中可以用 concept 把这个要求写得更明确：

```cpp
#include <concepts>

template <typename T>
concept LessComparable = requires(const T& lhs, const T& rhs) {
                           { lhs < rhs } -> std::convertible_to<bool>;
                         };

template <LessComparable T>
const T& Max(const T& lhs, const T& rhs) {
  return lhs < rhs ? rhs : lhs;
}
```

### 2. 数据结构应把容量策略显式化

嵌入式实时路径中，固定容量往往比隐藏 heap allocation 更容易审计：

```cpp
template <typename T, std::size_t Capacity>
class FixedQueue;
```

`Capacity` 是设计 contract 的一部分，而不是 magic number。

### 3. 泛型算法应依赖最小能力

如果算法只需要遍历，就不要要求 `std::vector`：

```cpp
template <typename Range>
std::size_t CountErrors(const Range& statuses);
```

这使 `std::array`、固定容量容器以及测试数据都可以复用同一算法。

### 4. static polymorphism 不是 runtime polymorphism 的替代品

模板适合：

- 类型在编译期已知；
- 性能路径希望内联；
- 不需要运行时替换实现。

virtual interface 更适合：

- 驱动在运行时选择；
- plugin/backend 动态替换；
- 需要稳定 ABI 边界。

设计应由变化时机决定，而不是追求某一种机制。

## C vs Modern C++

### C：为每种元素复制容器

```c
struct byte_queue {
  unsigned char data[16];
  unsigned int size;
};

struct event_queue {
  struct event data[16];
  unsigned int size;
};
```

结构相同，却需要维护两套 push/pop/bounds logic。

### Modern C++：把真正变化的维度参数化

```cpp
template <typename T, std::size_t Capacity>
class FixedQueue {
public:
  bool Push(const T& value);
  bool Pop(T& value);

private:
  std::array<T, Capacity> data_{};
  std::size_t head_{0};
  std::size_t tail_{0};
  std::size_t size_{0};
};
```

这里复用的是“固定容量 FIFO”这个概念，而元素类型和容量成为显式参数。

## 常见坑

1. **把 template 当成减少重复代码的万能工具**：先确认变化维度是否真的是 compile-time variation。
2. **忽略模板的资源成本**：不同参数组合可能产生不同实例，嵌入式必须检查 flash/RAM/map file。
3. **泛型接口要求过多能力**：算法只需要遍历就不要绑定具体容器，只需要比较就不要要求完整对象接口。

## Embedded 边界与规范

### MUST：模板参数的要求必须可读

错误：

```cpp
template <typename T>
auto Send(T& x) {
  return x.Write();
}
```

调用者只有在模板深处报错时才知道 `T` 需要 `Write()`。

推荐：

```cpp
#include <concepts>

class Status;

template <typename T>
concept Writable = requires(T& writer) {
                     { writer.Write() } -> std::same_as<Status>;
                   };

template <Writable T>
Status Send(T& writer) {
  return writer.Write();
}
```

### MUST：实时路径中的泛型容器必须有可审计的容量/分配策略

错误：

```cpp
std::vector<Event> events;
events.push_back(event);  // 可能扩容
```

推荐：

```cpp
FixedQueue<Event, 32U> events;
if (!events.Push(event)) {
  return Status::kFull;
}
```

### SHOULD：避免无意义的模板实例化爆炸

错误方向：

```cpp
template <typename Driver, typename Logger, typename Clock, typename Retry, typename Storage,
          typename Metrics>
class EverythingManager;
```

推荐：只参数化真正需要 compile-time variation 的维度；复杂独立依赖仍优先 composition / runtime interface。

## 可编译 Lab

### 第一次做：先运行，再只改一件事

1. 在仓库根目录打开 [`examples/day-045/main.cpp`](../examples/day-045/main.cpp)，先读 `main()`，圈出输入、调用与结果检查。
2. 运行原版，把实际输出和退出状态记下来，再与本节预期对照。无输出也可能成功，必须结合退出码与断言判断。
3. 修改前先写预期；若失败，先读第一条编译错误或失败断言，再回到对应概念，不同时重写多个函数。

**本课小改动：** 用另一种简单值类型实例化同一队列并重复边界测试；容量 0 的负例只做独立编译试验。

<details>
<summary>练习提示：卡住时再展开</summary>

把上面的执行步骤当作检查点；保留原版作为对照。若练习故意让编译或断言失败，请只在实验副本操作，解释失败后还原，不把负例混入日常通过用例。不要执行越界、悬空解引用或重复释放来“观察效果”。

</details>

实验文件：

```text
examples/day-045/main.cpp
```

实验实现一个无 heap allocation 的 `FixedQueue<T, Capacity>`，并用 concept 约束一个可复用的 drain algorithm。

编译：

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic \
  examples/day-045/main.cpp -o day045
./day045
```

### 修复违规代码

```cpp
template <typename T>
class Queue {
public:
  void Push(T value) {
    data_.push_back(value);
  }

private:
  std::vector<T> data_;
};
```

请修复：

1. 实时路径存在无界动态分配；
2. 没有容量 contract；
3. `Push()` 无法报告满队列；
4. 对大对象可能发生不必要复制；
5. 泛型接口没有说明元素能力要求。

## 自测与设计题

### 分层自测：从解释到判断

1. **理解：** 不看代码，用三句话复述本课示例的输入、关键步骤和结果。
2. **应用：** 说明「可编译 Lab」小改动的预期，以及实际结果是否符合预期。
3. **辨析：** 满足 concept 就保证算法语义正确吗？

<details>
<summary>辨析题参考答案与通过依据</summary>

不能；约束主要检查表达式和类型关系，顺序、异常保证、复杂度等仍需约定与测试。

能运行只是第一步。只有能解释本课具体步骤、完成小改动，并说清一个不适用条件，才算完成本次自测；不清楚时回看第③节，不以阅读次数当作掌握证据。

</details>

### 原课检查题

### Q1

什么时候 `template/concept` 比 virtual interface 更适合作为 reusable abstraction？

### Q2

为什么 `FixedQueue<T, Capacity>` 中的 `Capacity` 应被视为接口 contract，而不是实现细节？

**答案要点：**

- 类型和策略在编译期已知、需要静态检查/内联且不需要运行时替换时，模板通常合适；
- 固定容量直接决定内存上界和满队列行为，对实时性与调用者错误处理都有可观察影响。

---

### 对照现有资料库

- [模式选型工作坊](<../patterns/engineering-workshop.md>)。
- [复用契约章末评审](<../docs/chapter-06-review.md>)。

先完成本课小实验，再查对照资料；专题中的线程、网络、板端或模式不是本课默认前置。以上为本项目已有讲解和工程对照，不冒充标准条文，也不表示所有示例已在目标板验证。

### 今日 Code Review 快检
- [ ] template 参数是否代表真实变化维度
- [ ] concept / requires 是否表达最小能力 contract
- [ ] 实时容器容量是否有界
- [ ] 是否隐藏 heap allocation
- [ ] 是否产生不必要的模板实例化
- [ ] ownership / lifetime 是否仍然清晰
- [ ] 错误模型是否能表达 full / invalid / timeout
- [ ] 编译告警与边界测试是否覆盖容量 0/1/满队列

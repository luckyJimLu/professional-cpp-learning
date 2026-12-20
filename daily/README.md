# 每日课程（Daily Lessons）

本目录存放每日 C++ 工程化课程正文。课程基于 *Professional C++, 6th Edition* 的章节顺序展开，目前已发布 Day 1–113，单篇学习时间建议控制在 60 分钟左右。

## 文件命名与规范

课程文件统一采用 `day-XXX-slug.md` 命名，其中 `XXX` 为三位数字序号（如 `day-001-from-c-to-modern-cpp.md`）。

## 6 段式精简结构（全站 Day 1–108 统一）

全站每日课程均已统一为无圆圈编号的 6 段式直奔核心结构，顶部只保留**一句话核心结论**（`tools/check-course.py` 仍兼容历史 8/10 段式格式）：

1. **`核心概念与代码`**：机制原理 + 最小 C++23 代码（仅在有真实变化轴时末尾附 1 行边界小注）。
2. **`C vs Modern C++`**：新旧写法精简对照。
3. **`常见坑`**：高频 UB、误用与性能陷阱。
4. **`Embedded 边界与规范`**：资源/确定性约束 + `MUST`/`SHOULD` 规则。
5. **`可编译 Lab`**：`examples/day-XXX/` 源码链接、编译运行命令与练习任务。
6. **`自测与设计题`**：2 道核心自测 + 1 道工程设计题。

## 课程目录概览

详细的前置依赖与导航可查阅 [逐课入门导航](../docs/beginner-course-map.md)。以下章节划分与 [lessons.meta.json](lessons.meta.json) 保持一致：

| 阶段 / 章节 | 范围 | 主题摘要 |
| --- | --- | --- |
| Chapter 1 | Day 1–7 | C 语言过渡、统一初始化、`const`/`constexpr`、引用指针、`enum class` 与第 1 周 Modem 综合复盘 |
| Chapter 2 | Day 8–12 | `std::string`、`std::string_view` 生命周期、格式化编码与原始字符串命令模板 |
| Chapter 3 | Day 13–18 | 代码风格、自包含头文件依赖边界、命名、`clang-format`/`clang-tidy`、错误处理与函数边界 |
| Chapter 4 | Day 19–27 | 需求分析、用例、架构抽象、复用策略、内聚耦合与 Chapter 4 设计收束 |
| Chapter 5 | Day 28–40 | 类不变量、构造、组合、所有权、`virtual`/多态/切片、Has-a/Is-a 边界、多继承与 Mixin |
| Chapter 6 | Day 41–55 | 面向复用设计、模板与概念、防护边界、易用/通用接口权衡与 SOLID 原则 |
| Chapter 7 | Day 56–66 | 内存所有权、智能指针、自定义删除器、PMR 分配器、placement new 与资源决策树 |
| Chapter 8 | Day 67–78 | class 封装、`this` 与显式对象参数、全系列构造函数、析构、Day 77 周复盘与赋值运算符 |
| Chapter 9 | Day 79–87 | `friend`、动态成员/Rule of Zero、成员限定符、`constexpr`/`consteval`、数据成员分类、嵌套类（含 Week 12 复盘）、类内枚举、运算符重载与 PImpl 稳定接口 |
| Chapter 10 | Day 88–98 | Discovering Inheritance Techniques：基类子对象、`virtual`/`override`、`vtable` 与虚析构、Day 91 周复盘、`final`、继承复用、抽象基类多态、多重/虚继承、名称隐藏/默认参数静态绑定/NVI、RTTI 与零 RTTI 转型替代、Day 98 全章收束 |
| Chapter 11 | Day 99–103 | Modules, Header Files, and Miscellaneous Topics：C++20 模块边界、Linkage/ODR/前向声明、宏与特性探测、`constinit`/SIOF、类型安全变参与章末评审 |
| Chapter 12 | Day 104–108 | Writing Generic Code with Templates：类模板与选择性实例化、NTTP/CTAD、特化 vs 继承、函数模板与 `decltype(auto)`、C++20 Concepts 与约束包含 |
| Chapter 13 | Day 109–113 | Demystifying C++ I/O：流状态机恢复、缓冲刷新/`tie()`、C++23 `<spanstream>`/`<charconv>`、二进制与双向流同步、`<filesystem>` 与章末评审 |

**Chapter 10（Day 98）、Chapter 11（Day 103）、Chapter 12（Day 108）、Chapter 13（Day 113）均已收束**。下一章为 **Chapter 14 · Handling Errors（Day 114 起）**。

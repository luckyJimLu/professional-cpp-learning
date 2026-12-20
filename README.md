# Professional C++ Learning

基于 **Marc Gregoire · Professional C++, Sixth Edition（C++23）** 的每日工程化学习仓库。

面向已有 **C / Embedded** 基础的学习者，重点不是从零学习语法，而是完成：

> C 思维 → Modern C++ → Professional C++ → Embedded / Systems Engineering

## 当前进度

- **已发布：Day 1–113**
- **当前课程：Day 113 · C++17 filesystem & Chapter 13 Review：跨平台文件系统与章末评审（已发布）**
- **下一课：Day 114 · Chapter 14 · Handling Errors**
- **主教材当前：Chapter 13 · Demystifying C++ I/O 已全部收束（Day 109–113）**
- 当前主线：**Chapter 13 已完成（流状态机恢复、缓冲刷新/`tie()`、C++23 `<spanstream>`/`<charconv>`、二进制与双向流同步、`<filesystem>` 与章末评审）**
- 更新方式：**GitHub Markdown only**
- Gmail 邮件投递：**已停止**

## 快速入口

- [16 周学习路线](docs/learning-plan.md)
- [完整学习进度](progress.md)
- [Embedded C++ 编码规范索引](guidelines/embedded-cpp-guideline-notes.md)
- [每日课程目录](daily/)
- [周复盘目录](weekly/)
- [专题目录](topics/)（跨 Day 的源码精读 / 深挖主题）

## 专题

不占用 Day 编号的深挖内容，自成目录（含正文与可编译实验）：

- [shared_ptr 实现原理：控制块、引用计数与内存序](topics/stdlib/shared-ptr-internals/)（衔接 Day 60 智能指针主题）

## 最近课程

- [Day 113 · C++17 filesystem & Chapter 13 Review：跨平台文件系统与章末评审](daily/day-113-filesystem-chapter13-review.md)
- [Day 112 · File Streams: Binary Mode & Bidirectional Sync：二进制模式与双向流同步](daily/day-112-binary-and-bidirectional-streams.md)
- [Day 111 · stringstream vs C++23 spanstream：内存流与零堆分配解析](daily/day-111-spanstream-and-charconv.md)
- [Day 110 · Buffering, std::endl & tie()：缓冲刷新代价与流绑定](daily/day-110-buffering-endl-and-tie.md)
- [Day 109 · Stream States & Recovery：流状态机与输入错误恢复](daily/day-109-stream-states-and-recovery.md)
- [Day 108 · C++20 Concepts, Subsumption & Chapter 12 Review：概念契约与章末评审](daily/day-108-concepts-chapter12-review.md)
- [Day 107 · Function Templates, decltype(auto) & Abbreviated Syntax：推导与重载](daily/day-107-function-templates-decltype-auto.md)
- [Day 106 · Template Specialization vs Inheritance：特化、偏特化与继承取舍](daily/day-106-specialization-vs-inheritance.md)
- [Day 105 · NTTP & CTAD：非类型模板参数与类模板实参推导](daily/day-105-nttp-and-ctad.md)
- [Day 104 · Class Templates & Selective Instantiation：模板定义可见性与按需实例化](daily/day-104-class-templates-selective-instantiation.md)
- [Day 103 · Replacing C Variadic Arguments & Chapter 11 Review：类型安全变参与章末评审](daily/day-103-variadic-args-chapter11-review.md)
- [Day 102 · Static Initialization Order：初始化顺序灾难、constinit 与按需构造](daily/day-102-static-initialization-order.md)
- [Day 101 · Preprocessor Macros & Feature Testing：告别危险宏，拥抱现代探测](daily/day-101-preprocessor-and-feature-testing.md)
- [Day 100 · Linkage, ODR & Forward Declarations：链接属性与打破循环依赖](daily/day-100-linkage-odr-forward-declarations.md)
- [Day 99 · C++20 Modules & Header Units：模块接口隔离与平滑过渡](daily/day-099-modules-and-header-units.md)
- [Day 98 · Week 14 & Chapter 10 Review：继承技术收束与多态边界工程评审](daily/day-098-week14-chapter10-review.md)
- [Day 97 · Casts in Inheritance Hierarchies：static_cast、dynamic_cast 与零 RTTI 替代](daily/day-097-casts-in-inheritance-rtti.md)
- [Day 96 · Interesting and Obscure Inheritance Issues：隐藏、默认参数静态绑定与协变返回](daily/day-096-obscure-inheritance-issues.md)
- [Day 95 · Multiple Inheritance：多重继承、接口 Mixin 与菱形虚继承边界](daily/day-095-multiple-inheritance.md)
- [Day 94 · Inheritance for Polymorphism：纯虚函数、抽象基类与运行期多态接口](daily/day-094-inheritance-for-polymorphism.md)
- [Day 93 · Inheritance for Reuse：继承复用、父类生命周期与安全的扩展边界](daily/day-093-inheritance-for-reuse.md)
- [Day 92 · Preventing Overriding：用 final 关闭不应再变化的继承点](daily/day-092-preventing-overriding-final.md)
- [Day 91 · 第 13 周复盘：从类接口到运行时多态的稳定边界](daily/day-091-week13-review-inheritance-interface-boundaries.md)
- [Day 90 · The Truth about virtual：vtable 心智模型、动态分派成本与虚析构边界](daily/day-090-the-truth-about-virtual.md)
- [Day 89 · Overriding Member Functions：从 virtual 到 override 的运行时契约](daily/day-089-overriding-member-functions-virtual-override.md)
- [Day 88 · Building Classes with Inheritance：从 Base Subobject 到真实的 Is-a 契约](daily/day-088-building-classes-with-inheritance.md)
- [Day 87 · Building Stable Interfaces：用 Interface / Implementation 分离稳定 API](daily/day-087-building-stable-interfaces.md)
- [Day 86 · Operator Overloading：让语法糖保持类型语义](daily/day-086-operator-overloading.md)
- [Day 85 · Enumerations Inside Classes：把状态域绑定到类型边界](daily/day-085-enumerations-inside-classes.md)
- [Day 84 · Nested Classes：把辅助类型收进所有权边界](daily/day-084-nested-classes.md)
- [Day 83 · Different Kinds of Data Members](daily/day-083-different-kinds-of-data-members.md)
- [Day 82 · constexpr and consteval](daily/day-082-constexpr-consteval.md)
- [Day 81 · More About Member Functions](daily/day-081-more-about-member-functions.md)
- [Day 80 · Dynamic Memory Allocation in Objects](daily/day-080-dynamic-memory-in-objects.md)
- [Day 79 · Friends：受控访问与最小信任边界](daily/day-079-friends-minimal-access.md)
- [Day 78 · Assignment Operators：Copy / Move Assignment 与资源语义](daily/day-078-assignment-operators.md)
- [Day 77 · 第 11 周复盘：Copy、Construction、Destruction 与 Lifetime Contract](daily/day-077-week11-review-constructors-destruction.md)
- [Day 76 · Object Destruction：析构顺序、RAII 与可控 Teardown](daily/day-076-object-destruction-raii-teardown.md)
- [Day 75 · Summary of Compiler-Generated Constructors：默认生成、显式 default/delete 与资源语义](daily/day-075-summary-compiler-generated-constructors.md)
- [Day 74 · Converting Constructors and Explicit Constructors：显式转换与强类型边界](daily/day-074-converting-constructors-explicit.md)
- [Day 73 · Delegating Constructors：统一构造入口与类不变量](daily/day-073-delegating-constructors.md)
- [Day 72 · Initializer-List Constructors：花括号初始化的重载规则与边界](daily/day-072-initializer-list-constructors.md)
- [Day 71 · Copy Constructors and Value Semantics](daily/day-071-copy-constructors-value-semantics.md)
- [Day 70 · 构造函数成员初始化列表与成员顺序](daily/day-070-constructor-initializer-list-member-order.md)
- [Day 69 · 对象创建与构造函数](daily/day-069-object-creation-constructors.md)
- [Day 68 · 对象存储期、this 与 C++23 显式对象参数](daily/day-068-object-storage-this-explicit-object-parameter.md)
- [Day 67 · Class Encapsulation and Member Functions](daily/day-067-class-encapsulation-member-functions.md)

## 每日课程结构

全站 Day 1–108 均已统一为无编号 **6 段式精简结构**，顶部只放一句话核心结论：

1. `核心概念与代码`（必要时末尾附 1 行边界小注）
2. `C vs Modern C++`
3. `常见坑`
4. `Embedded 边界与规范`
5. `可编译 Lab`
6. `自测与设计题`

每 7 天安排一次包含 Code Review 与 Design Review 的工程化周复盘。

## 仓库结构

```text
.
├── README.md
├── progress.md
├── docs/
│   └── learning-plan.md
├── daily/
│   ├── day-001-*.md
│   ├── ...
│   └── day-091-*.md
├── examples/
│   └── day-XXX/
├── topics/
│   └── stdlib/
│       └── shared-ptr-internals/     # 专题：正文 README.md + lab/main.cpp
├── weekly/
│   ├── week-01-review.md
│   └── ...
└── guidelines/
    └── embedded-cpp-guideline-notes.md
```

## 编码规范基线

课程示例持续遵循以下规则：

- 类型：`PascalCase`
- 函数：`PascalCase`
- 变量 / 参数：`snake_case`
- 成员：`snake_case_`
- 常量：`kPascalCase`
- 强类型枚举：`enum class`
- 所有权清晰，优先 RAII / value semantics
- required borrow 优先引用，optional borrow 明确 `nullptr` 语义
- 实时路径避免无界动态分配
- 阻塞 API 必须显式 timeout
- 避免 magic number
- 开启 `-Wall -Wextra -Wconversion`
- 持续引入 clang-format / clang-tidy / tests / CI

## 历史迁移说明

Day 1–30 的大部分课程由原 Gmail 正文转换为 Markdown。

以下课程因当时邮件投递失败或邮件流程已停止，依据既有学习记录重建：

- Day 7
- Day 13
- Day 31
- Day 32

后续课程直接以 Markdown 作为唯一主版本，不再维护邮件版。


## Learning Console

仓库现已包含第一版 **Professional C++ Learning Console**。课程 Markdown 仍然是唯一内容源，Web UI 只负责学习流、Lab、复盘与进度状态。

### 本地运行

```bash
npm install
npm run dev
```

生产构建：

```bash
npm run build
npm run preview
```

### 第一版页面

- Today：根据 `progress.md` 和现有 Day 自动确定当前位置
- Roadmap：按 Week / Part 生成纵向课程路径
- Lessons：从 `daily/*.md` 自动建立课程索引
- Lesson：Compile Rail + 10 阶段学习流
- Lab：可编辑 C++ 代码 + 浏览器内 Clang/WASM Compile & Run
- Review：每 7 天复盘入口
- Guidelines：直接渲染 Embedded C++ Guideline Markdown
- Progress：课程覆盖与学习证据

仓库内部（设计与维护）：

- [设计规范](docs/design/DESIGN.md)
- [交互契约](docs/design/UX-CONTRACT.md)
- [学习体验规范](docs/design/learning-ux.md)
- [内容契约](docs/maint/content-contract.md)

> 历史课程保留 Markdown 正文；课程 metadata 集中在 `daily/lessons.meta.json`，独立 Lab 源码位于 `examples/day-XXX/`。


### 浏览器 C++ 编译

Lab 使用 `@live-codes/clang-wasm` 在 Web Worker 中懒加载 Clang 22 工具链：

- 浏览器本地编译与运行，不需要编译服务账号；
- 默认 `gnu++23`；
- 编译参数：`-Wall -Wextra -Wconversion -Wpedantic`；
- 首次点击 Compile & Run 时才下载工具链；
- 后续编译复用同一页面会话中的 WASM runtime；
- `npm run dev` / `npm run build` 会自动把 runtime assets 复制到 `public/clang`。

工具链体积较大，因此不在 Today / Lesson 首屏预加载。

# Day 113 · C++17 `<filesystem>` & Chapter 13 Review：跨平台文件系统与章末评审

> **一句话结论**：用 `std::filesystem::path` 的 `/` 运算符替代硬编码斜杠拼接；常规存在性/权限查询优先用 `std::error_code` 无异常重载，并复用 `directory_entry` 缓存减少系统调用。

## 核心概念与代码

1. **安全路径拼接**：`fs::path{"var"} / "log" / "modem.log"` 自动适配 POSIX（`/`）与 Windows（`\`）分隔符与编码，彻底告别 `#ifdef _WIN32` 拼字符串。
2. **双版本错误处理与元数据缓存**：几乎所有 `<filesystem>` API 都提供“抛 `filesystem_error`”与“接收 `std::error_code&`”两个重载。遍历目录时直接调用 `entry.is_regular_file(ec)` / `entry.file_size(ec)` 可复用系统返回的缓存属性，减少额外的 `stat` 系统调用。

```cpp
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;
std::error_code ec;
const fs::path target = fs::path{"var"} / "log";
for (const auto& entry : fs::directory_iterator{target, ec}) {
    if (entry.is_regular_file(ec)) {
        const auto sz = entry.file_size(ec);
        (void)sz;
    }
}
```

### Chapter 13 核心要点速览（Day 109–113）

- **Day 109**：流状态位（`failbit`/`badbit`）与 `clear()` + `ignore()` 恢复
- **Day 110**：`'\n'` 批处理缓冲 vs `std::endl` 强制刷盘、`tie()` 自动绑定
- **Day 111**：C++23 `<spanstream>` / `<charconv>` 零堆分配解析
- **Day 112**：`std::ios::binary` 与双向流 `seekg`/`seekp` 同步铁律
- **Day 113**：`<filesystem>` 跨平台路径与 `std::error_code` 无异常遍历

## C vs Modern C++

```cpp
// 反例：硬编码斜杠拼字符串，且不处理权限/不存在错误
std::string p = dir + "\\" + filename;

// 正例：path 自动规范化分隔符，error_code 优雅处理常规缺失路径
const fs::path p = fs::path{dir} / filename;
std::error_code ec;
const bool ok = fs::exists(p, ec);
```

## 常见坑

1. **硬编码 `/` 或 `\` 拼接路径**：跨平台构建或混用盘符时直接失效。
2. **对常规“文件不存在”分支依赖异常捕获**：带来不必要的栈展开成本与复杂控制流。
3. **遍历目录时忽略 `ec` 或 `skip_permission_denied`**：遇到单个受限目录直接中断整个遍历。

## Embedded 边界与规范

- **Embedded Linux vs MCU**：Embedded Linux 网关/应用可直接使用 `<filesystem>`；裸机/RTOS 仅在具备 POSIX VFS 时启用，并注意 Flash 寿命与目录遍历耗时。
- **MUST**：禁止手工拼接路径分隔符，统一使用 `std::filesystem::path::operator/`。
- **SHOULD**：在预期可能失败的文件查询（如 `exists`、`file_size`）中使用带 `std::error_code` 的无异常重载。

## 可编译 Lab

- 主 Lab：[examples/day-113/main.cpp](../examples/day-113/main.cpp)
- 练习：[examples/day-113/exercise-01.cpp](../examples/day-113/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-113/main.cpp -o day113 && ./day113
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-113/exercise-01.cpp -o day113-ex01 && ./day113-ex01
```

**练习任务**：在 `exercise-01.cpp` 中增加对一个确实存在的临时文件的检测，验证 `exists == true` 且 `ec.value() == 0`。

## 自测与设计题

1. 为什么遍历海量目录时优先调用 `directory_entry` 的成员函数而不是对 `entry.path()` 调用自由函数？
2. 什么时候选 `std::error_code` 重载，什么时候选让 `<filesystem>` 抛 `filesystem_error`？
3. **设计题（Chapter 13 结业）**：为一个 Embedded Linux 网关日志管理模块设计接口（路径拼接、目录遍历、按大小轮转清理），明确错误处理模式、缓冲刷新策略与二进制/文本模式选择。

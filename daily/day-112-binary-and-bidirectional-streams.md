# Day 112 · File Streams: Binary Mode & Bidirectional Sync：二进制模式与双向流同步

> **一句话结论**：按字节精确读写或随机跳转必须显式开启 `std::ios::binary`；双向 `std::fstream` 在读与写切换之间必须插入 `seekg`/`seekp`（或写切读的 `flush`），否则直接 UB。

## 核心概念与代码

1. **文本模式 vs 二进制模式**：文本模式可能静默转换 `\n` 与 `\r\n`，导致内存字节数与磁盘偏移不一致；结构体、报文和精确随机跳转一律开启 `std::ios::binary`。
2. **双向流切换铁律**：共享同一底层缓冲区的双向流（`in | out`）在**读切写**或**写切读**时必须显式调用定位函数同步内部指针。

```cpp
#include <sstream>

std::stringstream fs{std::ios::in | std::ios::out | std::ios::binary};
fs.write("ABCD", 4);

// 写切读：先 seekg 同步位置
fs.seekg(0, std::ios::beg);
char buf[4]{};
const auto read_pos = fs.tellg();
fs.read(buf, 4);

// 读切写：必须显式 seekp 回到目标偏移
fs.seekp(read_pos);
fs.write("WXYZ", 4);
```

## C vs Modern C++

```cpp
// 反例：读完直接写，未插入定位操作在真实 fstream 上触发 UB
fs.read(buf, 4);
fs.write("WXYZ", 4); // UB！

// 正例：先记录 tellg()，写前显式 seekp() 同步状态
const auto pos = fs.tellg();
fs.read(buf, 4);
fs.seekp(pos);
fs.write("WXYZ", 4);
```

## 常见坑

1. **文本模式下按固定字节偏移 `seekg`**：跨平台换行符翻译会导致读取错位。
2. **双向 `fstream` 读写之间漏掉 `seek`**：产生未定义行为、写错偏移或丢数据。
3. **直接原地修改关键配置文件**：写入中途掉电会留下半截损坏文件；重要文件推荐“写临时文件 + flush/sync + 原子重命名”。

## Embedded 边界与规范

- **掉电安全（Power-loss Safety）**：嵌入式 Flash/LittleFS 上的参数更新应尽量避免原地双向改写；采用双缓冲（A/B 槽）或写新文件再切换指针/重命名，并附带 CRC32 校验。
- **MUST**：读写二进制数据或执行算术偏移 `seekg`/`seekp` 时显式指定 `std::ios::binary`。
- **MUST**：在双向流读/写切换之间显式插入 `seekg`/`seekp` 同步。

## 可编译 Lab

- 主 Lab：[examples/day-112/main.cpp](../examples/day-112/main.cpp)
- 练习：[examples/day-112/exercise-01.cpp](../examples/day-112/exercise-01.cpp)

```bash
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-112/main.cpp -o day112 && ./day112
g++ -std=c++23 -Wall -Wextra -Wconversion -Wpedantic examples/day-112/exercise-01.cpp -o day112-ex01 && ./day112-ex01
```

**练习任务**：说明为什么在更新定长记录文件时，优先记录 `tellg()` 并在写回前 `seekp()`，以及如何避免掉电损坏。

## 自测与设计题

1. 为什么文本模式下用算术字节偏移做 `seekg` 跨平台不可靠？
2. 双向 `std::fstream` 在读操作完成后立刻执行写操作会发生什么？
3. **设计题**：为一个嵌入式设备设计固件配置持久化方案（掉电安全、CRC 校验与恢复策略），说明为何不推荐原地双向 `fstream` 覆盖写入。

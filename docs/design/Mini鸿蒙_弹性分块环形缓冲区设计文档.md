# Mini 鸿蒙（LiteOS-M）弹性分块环形缓冲区详细设计文档（v2.0 极简加固版）

| 文档项 | 内容 |
| :--- | :--- |
| **目标平台** | OpenHarmony Mini（LiteOS-M，无 MMU）+ lwIP + Flash/SD VFS |
| **开发语言** | 嵌入式 C++14（`-std=c++14 -fno-exceptions -fno-rtti`，禁用隐式全局堆分配） |
| **并发模型** | 严格单生产者单消费者（SPSC：单 Socket 收包线程 → 单落盘线程） |
| **内存来源** | 外挂 PSRAM 的 **Modem 共享子内存池**（与系统主堆隔离，各 Modem 子模块共享） |
| **业务场景** | TCP 文本日志流采集落盘（无内存时直接丢新包保系统，双通道记录断层） |
| **参考实现** | [frameworks/openharmony/examples/](file:///home/lujingjing/Project/monorepo/learning/cpp-course/frameworks/openharmony/examples/CMakeLists.txt)（归档包：`frameworks/openharmony/examples.tar.gz`） |
| **文档版本** | v2.0（极简架构收敛 + 全量 P0/P1/P2 隐患加固） |

---

## 1. 背景、目标与设计边界

### 1.1 业务痛点
在 OpenHarmony Mini（LiteOS-M）无 MMU 嵌入式系统中，物理内存必须连续分配。当前 Modem 侧需要约 **1 MB 峰值缓冲** 支撑"TCP Socket 收包 → 缓冲区暂存 → 落盘线程写入 Flash/SD 卡"的 SPSC 流水线，面临三大核心矛盾：

1. **大块连续内存分配极易失败**：Modem PSRAM 子内存池由多个 Modem 子模块共享，长期运行后存在堆碎片，一次性申请 `1 MB` 连续内存极易返回 `NULL`。
2. **共享子池公平性与系统存活权衡**：常驻 1 MB 会挤压同池其他 Modem 子模块（协议栈、信令、AT/数据通道）内存；若突发流量无限扩容或反复扫描堆链表，会饿死同池模块或占满 lwIP `PBUF_POOL`。
3. **传统字节环形缓冲区的落盘低效**：字节环绕回（wrap-around）需拆分两次 `write()`，难以对齐 Flash 页/簇。

### 1.2 核心设计目标（v2.0 极简原则）
- **消除大块连续分配**：以固定离散块（默认 16 KB）替代 1 MB 连续缓冲，最大连续内存需求降低 64 倍；用**侵入式单链表**替代固定槽位指针数组，零额外数组开销、无槽位上限。
- **极简同步原语（1 锁 + 1 二值信号量）**：完全移除冗余的 `sem_free` 计数信号量与 `kDropOldest` 跨端抢占路径，消除 `LOS_ERRNO_SEM_OVERFLOW`（`0xFFFE` 计数溢出）与幽灵唤醒风暴。
- **按需快扩 + 两时间戳滞回慢缩**：基于 `last_busy_ms_` 与 `last_shrink_ms_` 两个时间戳实现 6 行统一缩容判定，通吃低流量回落与纯空闲静默期，消除低水位缩容死区。
- **无内存绝不崩溃、不拖垮共享池**：保留 Modem 子池安全红线 `pool_reserve_bytes`，内置 `200 ms` 扩容失败冷却防止 OOM 下高频 `O(N)` 扫堆锁池；初始化哪怕 0 块也可进入纯泄流保活态并随 PSRAM 释放自动自愈。
- **真 64 字节物理对齐与 Flash 寿命保护**：采用 `LOS_MemAllocAlign(..., 64)` + placement `new` 保证零拷贝区真 64B 对齐（规避 C++14 over-aligned placement-new 未定义行为）；`fsync` 采用"字节 + 时间"双阈值触发，避免低速日志擦穿 Flash。
- **落盘侧统一断层收口**：Socket 泄流丢包与落盘失败丢块统一累计到控制块，由落盘线程在恢复写入正文前统一插入 `[LOG_DROPPED ...]` 标记行。

### 1.3 非目标（Non-Goals）
- 不支持多生产者或多消费者（严格 SPSC 模型）。
- 不支持阻塞背压模式（无可用块且无法扩容时，收包侧非阻塞直接泄流丢弃新包）。
- 不支持抢占覆写已入队最旧块（`kDropOldest` 已在 v2.0 移除，严格保证已入队历史日志按 FIFO 顺序落盘）。
- 不保证 TCP 二进制结构化帧边界完整（本方案面向文本日志流）。

---

## 2. 总体架构与数据流

### 2.1 侵入式链表 + 离散块架构
控制块不持有 1 MB 连续字节数组，也不再维护双 128 槽位指针数组（省去 ~1 KB 静态槽位与绕回取模逻辑），而是直接利用 `ElasticChunk` 64 字节对齐头部的 `next` 指针组成两个侵入式单链表：
- **`free_list_`（LIFO 栈）**：仅维护 `free_head_` 与 `free_count_`，刚释放的热块优先复用，Cache 命中率更高。
- **`ready_queue_`（FIFO 队列）**：维护 `ready_head_`、`ready_tail_` 与 `ready_count_`，保证日志严格按到达顺序落盘。

```mermaid
flowchart LR
    subgraph Net["生产侧 (SocketRxLoop)"]
        SOCK["lwIP TCP Socket\n(SO_RCVTIMEO=250ms)"]
        RX["SocketRxLoop\n(低/等优先级)"]
        DISCARD["静态批量泄流区\ng_discard_buf[1024]"]
    end

    subgraph Ring["ElasticChunkRing (C++14 控制块)"]
        FREE["free_list_ LIFO 栈\n(free_head_, free_count_)"]
        READY["ready_queue_ FIFO 队列\n(ready_head_, ready_tail_)"]
        SYNC["1 LOS_Mux + 1 BinarySem\n+ std::atomic stopped_"]
        STAT["RingStats / 2时间戳缩容\n+ 200ms OOM 冷却"]
    end

    subgraph Pool["外挂 PSRAM: Modem 共享子内存池"]
        MEM["modem_mem_pool\n(安全红线 pool_reserve_bytes)"]
    end

    subgraph Disk["消费侧 (DiskWriteLoop)"]
        WR["DiskWriteLoop\n(高/等优先级)"]
        FS["VFS / Flash / SD Card\n(滚动配额 + 字节/时间双阈值 fsync)"]
    end

    SOCK -->|"recv() 零拷贝直写"| RX
    RX -->|"AcquireWriteChunk()"| FREE
    RX -.->|"free_list_ 空且未在冷却期\n锁外校验余量+最大连续块 -> LOS_MemAllocAlign(64)"| MEM
    RX -.->|"无块可写 -> 批量泄流并 RecordDroppedRx"| DISCARD
    RX -->|"SubmitWriteChunk()\n满块 / 超时250ms / Stop"| READY
    READY -->|"PopReadChunk(shrink_step_ms)"| WR
    WR -->|"TakePendingDrops 写断层行\n+ WriteAll 短写补写"| FS
    WR -->|"RecycleReadChunk() 归还复用"| FREE
    WR -.->|"2时间戳滞回 / 超时 TryShrink()\n锁外析构 + LOS_MemFree"| MEM
```

### 2.2 端到端数据流转时序

```mermaid
sequenceDiagram
    participant Net as "lwIP TCP Socket"
    participant Rx as "SocketRxLoop"
    participant Ring as "ElasticChunkRing"
    participant Pool as "Modem PSRAM Pool"
    participant Wr as "DiskWriteLoop"
    participant FS as "Flash/SD VFS"

    Rx->>Ring: "AcquireWriteChunk() [非阻塞]"
    alt "free_list_ 非空"
        Ring-->>Rx: "弹出 free_head_ (inflight++)"
    else "free_list_ 为空且不在 200ms OOM 冷却期"
        Ring->>Pool: "锁外 LOS_MemInfoGet(modem_pool)"
        alt "totalFreeSize > reserve+need 且 maxFreeNodeSize >= need"
            Ring->>Pool: "锁外 LOS_MemAllocAlign(modem_pool, need, 64)"
            Pool-->>Ring: "64B 对齐地址 -> placement new"
            Ring-->>Rx: "返回新块 (allocated++, last_busy=now)"
        else "触及红线 / 碎片不足 / 分配失败"
            Ring-->>Rx: "nullptr (置位 200ms 冷却, alloc_fail_count++)"
            Rx->>Net: "批量 recv(g_discard_buf, 1024) 泄流"
            Rx->>Ring: "RecordDroppedRx(bytes, pkts)"
        end
    end

    loop "流式拼包直至满块或超时 250ms"
        Rx->>Net: "recv(blk->Data() + blk->len, blk->Remaining())"
        Net-->>Rx: "n bytes (首字节写入记 first_rx_ms)"
    end

    Rx->>Ring: "SubmitWriteChunk(blk)"
    opt "ready_queue_ 由空变非空"
        Ring->>Wr: "LOS_SemPost(sem_ready) [BinarySem]"
    end

    Wr->>Ring: "PopReadChunk(shrink_step_ms)"
    alt "取出待落盘块"
        Ring-->>Wr: "ElasticChunk* blk"
        opt "TakePendingDrops(&drop) 返回 true"
            Wr->>FS: "WriteAll(fd, \"\\n[LOG_DROPPED ...]\\n\")"
        end
        Wr->>FS: "WriteAll(fd, blk->Data(), blk->len)"
        opt "unflushed >= 128KB 或 距上次 fsync >= 15s"
            Wr->>FS: "fsync(fd)"
        end
        Wr->>Ring: "RecycleReadChunk(blk, write_ok)"
        opt "满足2时间戳缩容条件"
            Ring->>Pool: "锁外 ~ElasticChunk() + LOS_MemFree"
        end
    else "等待超时 (纯空闲状态)"
        Ring->>Ring: "TryShrink() 尝试释放 1 块"
        opt "满足2时间戳缩容条件"
            Ring->>Pool: "锁外 ~ElasticChunk() + LOS_MemFree"
        end
    end
```

---

## 3. 嵌入式 C++14 内存布局与数据结构设计

### 3.1 单次合并分配与真 64 字节对齐
1. **消除 C99 柔性数组**：标准 C++14 在 `-Wpedantic` 下禁止 `uint8_t data[];`，改为单次分配 `sizeof(ElasticChunk) + chunk_size` 后执行 placement `new`，并通过 `Data()` 返回紧邻 64 字节头部的载荷地址。
2. **真 64 字节物理地址对齐**：LiteOS-M 普通 `LOS_MemAlloc` 仅保证 4B/8B 对齐，直接对其执行 `struct alignas(64)` 的 placement `new` 属于 C++14 未定义行为（UB）且无法满足 DMA/Cache Line 对齐。因此分配统一调用 **`LOS_MemAllocAlign(modem_mem_pool, sizeof(ElasticChunk) + chunk_size, 64U)`**（LiteOS-M 原生支持通过 `LOS_MemFree` 释放对齐分配节点），并在红线计算中显式计入 `64` 字节对齐填充余量。

```cpp
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>

namespace modem_log {

constexpr uint32_t kChunkAlignment = 64U;
constexpr uint32_t kDefaultChunkSize = 16U * 1024U;          // 16 KB
constexpr uint16_t kDefaultMinChunks = 4U;                   // 64 KB 保底
constexpr uint16_t kDefaultMaxChunks = 64U;                  // 1 MB 上限
constexpr uint32_t kDefaultPoolReserveBytes = 128U * 1024U;  // Modem 子池安全红线
constexpr uint32_t kDefaultShrinkHoldMs = 5000U;             // 缩容前冷却时间
constexpr uint32_t kDefaultShrinkStepMs = 1000U;             // 阶梯缩容间隔
constexpr uint32_t kDefaultAllocCooldownMs = 200U;           // OOM 后跳过扫堆冷却期
constexpr uint32_t kDefaultFlushTimeoutMs = 250U;            // 半满块超时刷盘

enum class ErrorCode : int32_t {
  kOk = 0,
  kInvalidArg = -1,
  kOsError = -2,
  kBusy = -3,
};

// 侵入式链表节点 + 载荷头部：严格 64 字节对齐（适配 32/64 位平台与 DMA/Cache Line）
struct alignas(64) ElasticChunk {
  ElasticChunk* next;    // 侵入式指针：位于 free_list_ 或 ready_queue_
  uint32_t capacity;     // 载荷总容量 (bytes)
  uint32_t len;          // 当前有效字节数 [0, capacity]
  uint32_t seq;          // 单调递增提交序号
  uint32_t first_rx_ms;  // 本块首字节写入时的毫秒时间戳
  uint32_t flags;        // 扩展标记位
  uint8_t reserved[kChunkAlignment - sizeof(ElasticChunk*) - 5U * sizeof(uint32_t)];

  uint8_t* Data() noexcept {
    return reinterpret_cast<uint8_t*>(this) + sizeof(ElasticChunk);
  }
  const uint8_t* Data() const noexcept {
    return reinterpret_cast<const uint8_t*>(this) + sizeof(ElasticChunk);
  }
  uint32_t Remaining() const noexcept {
    return (len < capacity) ? (capacity - len) : 0U;
  }
  void ResetPayload() noexcept {
    next = nullptr;
    len = 0U;
    first_rx_ms = 0U;
    flags = 0U;
  }
};

static_assert(sizeof(ElasticChunk) == kChunkAlignment, "ElasticChunk header must be 64 bytes");

struct RingConfig {
  void* modem_mem_pool = nullptr;           // Modem PSRAM 子内存池句柄（必填）
  uint32_t chunk_size = kDefaultChunkSize;  // 单块有效载荷大小
  uint16_t min_chunks = kDefaultMinChunks;  // 保底常驻块数
  uint16_t max_chunks = kDefaultMaxChunks;  // 弹性上限块数
  uint32_t pool_reserve_bytes = kDefaultPoolReserveBytes;  // Modem 子池预留红线（可为 0）
  uint32_t shrink_hold_ms = kDefaultShrinkHoldMs;          // 距上次高负载/缺块的冷却期
  uint32_t shrink_step_ms = kDefaultShrinkStepMs;          // 阶梯释放最小间隔
  uint32_t alloc_cooldown_ms = kDefaultAllocCooldownMs;    // OOM 扫堆退避冷却
};

struct DropNotice {
  uint64_t rx_bytes = 0U;     // Socket 侧泄流丢弃字节数
  uint32_t rx_pkts = 0U;      // Socket 侧泄流丢弃次数
  uint64_t disk_bytes = 0U;   // 落盘侧失败/熔断丢弃字节数
  uint32_t disk_chunks = 0U;  // 落盘侧失败/熔断丢弃块数

  bool Empty() const noexcept {
    return (rx_bytes == 0U) && (rx_pkts == 0U) && (disk_bytes == 0U) && (disk_chunks == 0U);
  }
};

struct RingStats {
  uint16_t allocated_chunks = 0U;    // 当前已向 Modem 子池申请的总块数（含在途）
  uint16_t peak_chunks = 0U;         // 历史峰值块数
  uint16_t ready_chunks = 0U;        // ready_queue_ 当前块数
  uint16_t free_chunks = 0U;         // free_list_ 当前块数
  uint16_t inflight_chunks = 0U;     // 在途块数（SPSC 下恒在 [0, 2]）
  uint64_t rx_bytes = 0U;            // 成功入队的累计字节数
  uint64_t written_bytes = 0U;       // 成功落盘的累计字节数
  uint64_t dropped_rx_bytes = 0U;    // 累计泄流丢弃字节数
  uint32_t dropped_rx_pkts = 0U;     // 累计泄流丢弃次数
  uint64_t dropped_disk_bytes = 0U;  // 累计落盘丢弃字节数
  uint32_t dropped_chunks = 0U;      // 累计落盘丢弃块数
  uint32_t scale_up_count = 0U;      // 累计扩容次数
  uint32_t scale_down_count = 0U;    // 累计缩容次数
  uint32_t alloc_fail_count = 0U;    // 红线拦截或分配失败次数
  uint32_t write_err_count = 0U;     // 写盘失败次数
};

}  // namespace modem_log
```

### 3.2 极简控制块与守恒不变量
在严格 SPSC 单出口循环约束下，仅保留一个 **10 行 `ScopedMuxLock`** RAII 互斥锁守卫，省去重型移动语义块守卫类；每次持锁退出临界区前断言以下守恒不变量：

> [!IMPORTANT]
> **块守恒不变量（调试期强制断言）**：
> `allocated_chunks_ == free_count_ + ready_count_ + inflight_chunks_`
> 且在严格 SPSC 模型下 `inflight_chunks_ <= 2`（最多 1 块在收包线程拼包，1 块在落盘线程写入）。

---

## 4. 动态扩缩容、OOM 冷却与无内存保活策略

### 4.1 快扩与 Modem 子池保护（含 OOM 冷却退避）
1. **触发条件**：`AcquireWriteChunk()` 在 `free_head_ == nullptr` 且 `allocated_chunks_ < cfg_.max_chunks` 时评估扩容，并立即刷新 `last_busy_ms_ = now`。
2. **OOM 冷却退避（根除高流量扫堆风暴）**：
   - LiteOS-M 的 `LOS_MemInfoGet()` 内部持池锁线性遍历节点（`O(N)`）。
   - 若此前扩容失败（触发红线、碎片不足或 `LOS_MemAllocAlign` 返回 `nullptr`），记录 `last_alloc_fail_ms_ = now` 并置 `alloc_cooling_ = true`。
   - 在 `alloc_cooldown_ms`（默认 `200 ms`）内，当 `free_head_ == nullptr` 时直接返回 `nullptr` 切入静态泄流，**完全跳过 `LOS_MemInfoGet()`**，避免同池其他 Modem 子模块被池锁阻塞。
3. **锁外双条件校验**：
   - 计算 `need_bytes = sizeof(ElasticChunk) + cfg_.chunk_size + kChunkAlignment`。
   - 调用 `LOS_MemInfoGet(cfg_.modem_mem_pool, &status)`，仅当同时满足：
     - `status.totalFreeSize > cfg_.pool_reserve_bytes + need_bytes`
     - `status.maxFreeNodeSize >= need_bytes`
     时，才调用 `LOS_MemAllocAlign(cfg_.modem_mem_pool, sizeof(ElasticChunk) + cfg_.chunk_size, kChunkAlignment)`（注：OpenHarmony `kernel_liteos_m` 使用 `totalFreeSize`/`maxFreeNodeSize` 字段名，若移植至旧版 LiteOS 核，按需适配 `uwTotalFreeSize`/`uwMaxFreeNodeSize`）。

### 4.2 两时间戳滞回慢缩（零死区）
用仅有的两个时间戳 **`last_busy_ms_`**（在 `Init`、每次 `free_head_ == nullptr` 缺块时、以及快扩成功时刷新）与 **`last_shrink_ms_`** 取代传统的 50% 比例状态机：

```cpp
// 锁内执行：连续 shrink_hold_ms 未发生空闲块耗尽，且 free_list_ 有富余块，每隔 shrink_step_ms
// 释放 1 块
if ((allocated_chunks_ > cfg_.min_chunks) && (free_head_ != nullptr) &&
    TimeElapsed(now, last_busy_ms_, cfg_.shrink_hold_ms) &&
    TimeElapsed(now, last_shrink_ms_, cfg_.shrink_step_ms)) {
  to_free = PopFreeLocked();
  --allocated_chunks_;
  --stats_.free_chunks;
  ++stats_.scale_down_count;
  last_shrink_ms_ = now;
}
// 锁外执行：to_free->~ElasticChunk(); LOS_MemFree(cfg_.modem_mem_pool, to_free);
```

- **彻底消除低水位死区**：即使 `min_chunks = 1` 且收包线程持有 1 个空块挂在 `recv()` 上，只要 `free_list_` 里存在多余块（`allocated_chunks_ > min_chunks`），冷却期满后仍能逐块平滑释放回 `min_chunks`。
- **双路径触发**：`RecycleReadChunk()` 归还块时与 `PopReadChunk(shrink_step_ms)` 纯空闲超时唤醒时均调用同一内部缩容函数，无流量时 5 秒后按 1 块/秒自动退回保底水位。
- **32 位时间回绕安全**：所有时长判定统一使用 `(uint32_t)(now_ms - since_ms) >= threshold_ms`。

### 4.3 四级防御与统一断层收口（无内存保系统存活）
1. **L1 初始化 0 块降级与自愈**：`Init()` 创建 `LOS_Mux` 与二值信号量 `sem_ready` 后尽力申请 `min_chunks` 块；若当时 PSRAM 极度紧张只分到 `1 ~ min_chunks-1` 块甚至 **`0` 块**，`Init()` 仍返回 `ErrorCode::kOk`。收包线程先以静态缓冲泄流保活，待 PSRAM 释放后自动触发 `0 → 1` 快扩并无感恢复落盘。仅当内核同步对象创建失败时返回 `ErrorCode::kOsError`，业务层置 `ring_ready = false` 直接运行纯泄流保活循环。
2. **L2 Modem 子池红线 + OOM 冷却拦截**：保护同池其他 Modem 子模块与池锁性能。
3. **L3 批量静态泄流丢包**：拿不到写块时使用 `static uint8_t g_discard_buf[1024]` 执行 `recv()` 泄流（进入泄流后可用 `MSG_DONTWAIT` 连续批量排空最多 8 次），保护 lwIP `PBUF_POOL`，确保心跳/控制/OTA 通道畅通。
4. **L4 统一断层记录**：
   - Socket 泄流调用 `RecordDroppedRx(bytes, pkts)`，落盘失败/熔断调用 `RecycleReadChunk(blk, false)` 累计 `pending_drop_disk_bytes_` / `pending_drop_disk_chunks_`；
   - 落盘线程每次写正常块前调用 `TakePendingDrops(&notice)`，若有断层则先向文件写入：
     ```text
     \n[LOG_DROPPED rx_bytes=65536 rx_pkts=48 disk_bytes=0 disk_chunks=0]\n
     ```
     若写标记自身失败则调用 `RestorePendingDrops(notice)` 回退计数，下一次恢复再写，确保绝不漏报任何丢包区间。

---

## 5. 并发同步、落盘优化与生命周期管理

### 5.1 极简同步原语（1 互斥锁 + 1 二值信号量）
- **`LOS_Mux`**：仅保护链表指针、统计计数与缩容时间戳（微秒级持锁）。严禁持锁调用 `recv`、`write`、`fsync`、`LOS_MemAllocAlign`、`LOS_MemFree`、`LOS_MemInfoGet`、`LOS_SemPend`。
- **二值信号量 `LOS_BinarySemCreate(0, &sem_ready_)`**：
  - 仅在 `SubmitWriteChunk` 将块推入**原本为空**的 `ready_queue_`（`was_empty == true`）或 `Stop()` 时调用 `LOS_SemPost(sem_ready_)`；
  - 完全避免计数信号量在持续消费或唤醒场景下的 `0xFFFE` 溢出风险；
  - `PopReadChunk()` 内部采用 `while` 循环判空，扣除已耗时后按剩余毫秒等待（不足 1 tick 且 `remain > 0` 时向上取整为 1 tick，防止提前空转）。
- **原子停机标志**：`std::atomic<bool> stopped_{false}`，使用 `memory_order_release` / `memory_order_acquire`。

### 5.2 线程优先级与超时刷盘
- `DiskWriteTask` 优先级高于或等于 `SocketRxTask`（LiteOS-M 数值越小优先级越高，如落盘 10、收包 11）。
- Socket 设置 `SO_RCVTIMEO = 250ms`（需确保 lwIP 已启用 `LWIP_SO_RCVTIMEO = 1`，否则改用 `select()`/`poll()`）；满块或 `(uint32_t)(NowMs() - blk->first_rx_ms) >= flush_timeout_ms` 时强制 `SubmitWriteChunk()`。

### 5.3 Flash 寿命保护与存储边界
- **短写循环补写（`WriteAll`）**：处理 `0 < n < remain` 与 `EINTR`，确保完整写完或返回真实错误。
- **字节 + 时间双阈值 `fsync`**：仅当 `unflushed_bytes >= 128 KB` **或** `(unflushed_bytes > 0 && 距上次 fsync >= 15000 ms)` 时才调用 `fsync(fd)`（退出前再补一次最终 `fsync`）。避免低速日志每 250ms 触发一块就把 NOR/NAND Flash 擦穿。
- **满盘 / 介质异常熔断**：连续写失败 `>= 3` 次进入熔断态（每 `5000 ms` 试探 1 块），熔断期间直接归还块并计入 `pending_drop_disk_*`，避免 CPU 空转。
- **日志滚动配额边界（集成建议）**：落盘层应设置单文件配额 `max_file_bytes` 与双文件/多文件轮转（如 `modem.log.0` / `modem.log.1`），在触及分区物理 `ENOSPC` 前主动覆盖最老归档，避免连带影响同分区的 NV/OTA 空间。

### 5.4 Drain 优雅停机与阻塞 `recv()` 协同
1. 外部停机时调用 `ring.Stop()`，同时建议对 `sock_fd` 执行 `shutdown(sock_fd, SHUT_RD)` 立即打断阻塞中的 `recv()`（若未调用 `shutdown`，依赖 `SO_RCVTIMEO = 250ms` 也能在 250ms 内感知 `IsStopped()` 退出）。
2. `SocketRxLoop` 跳出循环后：若手上持有 `cur` 且 `cur->len > 0`，调用 `SubmitWriteChunk(cur)` 提交最后半满日志；若 `cur->len == 0`，调用 `RecycleWriteChunk(cur)` 归还。
3. `DiskWriteLoop` 在 `IsStopped() == true` 时继续排空 `ready_queue_` 直到 `PopReadChunk()` 返回 `nullptr`，执行最终 `fsync` 后退出。
4. 主线程等待两线程均退出后调用 `ring.Deinit()`：校验 `inflight_chunks_ == 0`（否则返回 `ErrorCode::kBusy`），释放链表中全部残留块并销毁 `LOS_Mux` 与 `sem_ready_`。

---

## 6. 核心 C++14 API 契约

```cpp
class ElasticChunkRing {
public:
  ElasticChunkRing() noexcept = default;
  ~ElasticChunkRing() noexcept;  // 若未 Deinit 则防御性清理

  ElasticChunkRing(const ElasticChunkRing&) = delete;
  ElasticChunkRing& operator=(const ElasticChunkRing&) = delete;

  // 主线程：校验配置、创建互斥锁与二值信号量、尽力预分配 min_chunks（允许 0 块降级）
  ErrorCode Init(const RingConfig& cfg) noexcept;

  // 任意线程：原子置位 stopped_ 并 Post 二值信号量唤醒落盘线程
  void Stop() noexcept;

  // 主线程：收包与落盘线程均退出后调用；释放全部残留块与内核对象
  ErrorCode Deinit() noexcept;

  // Socket 线程（单生产者）：非阻塞获取写块；无可用块且不能扩容时返回 nullptr
  ElasticChunk* AcquireWriteChunk() noexcept;

  // Socket 线程：提交已写块到 ready_queue_；若队列由空变非空则唤醒落盘线程
  ErrorCode SubmitWriteChunk(ElasticChunk* chunk) noexcept;

  // Socket 线程：退出时归还空块（len == 0），不触发落盘
  void RecycleWriteChunk(ElasticChunk* chunk) noexcept;

  // 落盘线程（单消费者）：等待并弹出待落盘块；超时时自动 TryShrink()；Drain 完返回 nullptr
  ElasticChunk* PopReadChunk(uint32_t wait_ms) noexcept;

  // 落盘线程：写入完成/失败后归还块，累加失败丢弃计数并评估 2 时间戳缩容
  void RecycleReadChunk(ElasticChunk* chunk, bool write_ok) noexcept;

  // 落盘/监控线程：纯空闲场景按 2 时间戳策略尝试释放 1 块
  bool TryShrink() noexcept;

  // Socket 线程：记录主动泄流丢弃字节与包数
  void RecordDroppedRx(uint32_t bytes, uint32_t pkts) noexcept;

  // 落盘线程：原子取出并清零待写入日志正文的累计断层记录
  bool TakePendingDrops(DropNotice* out) noexcept;

  // 落盘线程：写断层标记本身失败时回退计数，防止丢失告警
  void RestorePendingDrops(const DropNotice& notice) noexcept;

  // 监控线程：线程安全读取统计快照
  ErrorCode GetStats(RingStats* out) const noexcept;

  bool IsStopped() const noexcept;
};
```

---

## 7. 参数调优与验证矩阵

### 7.1 不同 Modem PSRAM 规格推荐参数

| Modem PSRAM 子池场景 | `chunk_size` | `min_chunks` | `max_chunks` | `pool_reserve_bytes` | `alloc_cooldown_ms` |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 紧张共享子池（1 ~ 2 MB） | 8 KB / 16 KB | 2 ~ 4 块 | 16 ~ 32 块 | 128 KB | 200 ms |
| 充裕共享子池（4 MB+） | 16 KB / 32 KB | 4 块 | 64 块（1 ~ 2 MB） | 256 KB | 200 ms |
| 极度碎片化共享子池 | 4 KB / 8 KB | 4 块 | 64 ~ 128 块 | 128 KB | 200 ~ 500 ms |

### 7.2 必测验证矩阵（已全部在参考样例中自动化验证）

| 用例编号 | 验证场景 | 验收标准 |
| :--- | :--- | :--- |
| Case 1 | 64B 对齐与守恒不变量 | `sizeof(ElasticChunk) == 64`、`Data()` 物理地址 64B 对齐、`allocated == free + ready + inflight` |
| Case 2 | 32 位时间戳回绕 | 模拟 `0xFFFFFF00 → 0x00001500`，250ms 超时刷盘与 5000ms/1000ms 缩容准确触发 |
| Case 3 | 0 块启动降级与自愈 | PSRAM 初始无余量时 `Init()` 仍成功；泄流保活后释放 PSRAM，自动扩至 1 块并写入断层标记 |
| Case 4 | 洪峰快扩 + 纯空闲零死区缩容 | 验证 `min_chunks = 1` 与 `min_chunks = 4` 下扩至峰值后彻底停发，5s 后按 1 块/秒缩回 `min_chunks` |
| Case 5 | OOM `alloc_cooldown_ms` 防扫堆 | OOM 态 100ms 内连续 1000 次 `AcquireWriteChunk()` 仅触发 **1 次** `LOS_MemInfoGet()` |
| Case 6 | 内存碎片拦截 | `totalFreeSize` 充足但 `maxFreeNodeSize < need` 时准确拦截扩容，零无效分配与崩溃 |
| Case 7 | 短写补写 + 满盘熔断 + 双通道断层 | 模拟 `write` 500B 短写与连续 `ENOSPC` 熔断，存储恢复后自动续写并在正文写入 `[LOG_DROPPED ...]` |
| Case 8 | 真实双线程 `socketpair` SPSC 压测 | POSIX 双线程持续灌入 >512 KB 文本日志，验证 Drain 停机完整性、断层标记与 `Deinit() == kOk` |

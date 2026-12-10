#pragma once

#include <cstdint>

#if defined(__LITEOS_M__) || defined(OHOS_LITEOS_M)

#include "los_config.h"
#include "los_memory.h"
#include "los_mux.h"
#include "los_sem.h"
#include "los_tick.h"

namespace modem_log {
namespace os {

inline uint32_t NowMs() noexcept {
#ifdef LOSCFG_BASE_CORE_TICK_PER_SECOND
  const uint64_t ticks = static_cast<uint64_t>(LOS_TickCountGet());
  return static_cast<uint32_t>((ticks * 1000ULL) / LOSCFG_BASE_CORE_TICK_PER_SECOND);
#else
  return static_cast<uint32_t>(LOS_Tick2MS(static_cast<UINT32>(LOS_TickCountGet())));
#endif
}

inline uint32_t MsToTicks(uint32_t ms) noexcept {
  if (ms == 0U) {
    return 0U;
  }
  const uint32_t ticks = static_cast<uint32_t>(LOS_MS2Tick(ms));
  return (ticks == 0U) ? 1U : ticks;
}

}  // namespace os
}  // namespace modem_log

#else

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <pthread.h>

// Host POSIX simulation of LiteOS-M kernel primitives used by ElasticChunkRing.
// Allows strict -std=c++14 -fno-exceptions -fno-rtti -Werror + ASan/UBSan testing on Linux.

using UINT8 = uint8_t;
using UINT16 = uint16_t;
using UINT32 = uint32_t;
using UINT64 = uint64_t;
using VOID = void;

#ifndef LOS_OK
#define LOS_OK 0U
#endif
#ifndef LOS_NOK
#define LOS_NOK 1U
#endif
#ifndef LOS_WAIT_FOREVER
#define LOS_WAIT_FOREVER 0xFFFFFFFFU
#endif
#ifndef LOS_ERRNO_SEM_OVERFLOW
#define LOS_ERRNO_SEM_OVERFLOW 0x02000707U
#endif
#ifndef LOS_ERRNO_SEM_TIMEOUT
#define LOS_ERRNO_SEM_TIMEOUT 0x02000706U
#endif
#ifndef LOS_ERRNO_MUX_TIMEOUT
#define LOS_ERRNO_MUX_TIMEOUT 0x02001D07U
#endif

struct LOS_MEM_POOL_STATUS {
  UINT32 totalUsedSize;
  UINT32 totalFreeSize;
  UINT32 maxFreeNodeSize;
  UINT32 usedNodeNum;
  UINT32 freeNodeNum;
  UINT32 usageWaterLine;
};

namespace modem_log {
namespace sim {

constexpr uint32_t kMaxAllocEntries = 512U;
constexpr uint32_t kMaxSimHandles = 64U;

struct AllocEntry {
  void* ptr = nullptr;
  uint32_t size = 0U;
  bool in_use = false;
};

struct SimPsramPool {
  pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
  uint32_t pool_size = 0U;
  uint32_t used_size = 0U;
  uint32_t water_line = 0U;
  uint32_t used_node_num = 0U;
  uint32_t free_node_num = 1U;
  uint32_t forced_max_free_node = 0U;  // 0 = no fragmentation override
  uint32_t info_query_count = 0U;
  uint32_t alloc_count = 0U;
  uint32_t free_count = 0U;
  bool initialized = false;
  AllocEntry entries[kMaxAllocEntries];

  void Reset(uint32_t total_bytes) noexcept {
    pthread_mutex_lock(&lock);
    pool_size = total_bytes;
    used_size = 0U;
    water_line = 0U;
    used_node_num = 0U;
    free_node_num = 1U;
    forced_max_free_node = 0U;
    info_query_count = 0U;
    alloc_count = 0U;
    free_count = 0U;
    initialized = true;
    for (uint32_t i = 0U; i < kMaxAllocEntries; ++i) {
      if (entries[i].in_use && entries[i].ptr != nullptr) {
        std::free(entries[i].ptr);
      }
      entries[i] = AllocEntry{};
    }
    pthread_mutex_unlock(&lock);
  }

  void Destroy() noexcept { Reset(0U); }

  void SetTotalBytes(uint32_t total_bytes) noexcept {
    pthread_mutex_lock(&lock);
    pool_size = total_bytes;
    pthread_mutex_unlock(&lock);
  }

  void SetForcedMaxFreeNode(uint32_t max_free_node) noexcept {
    pthread_mutex_lock(&lock);
    forced_max_free_node = max_free_node;
    free_node_num = (max_free_node > 0U) ? 16U : 1U;
    pthread_mutex_unlock(&lock);
  }

  uint32_t InfoQueryCount() noexcept {
    pthread_mutex_lock(&lock);
    const uint32_t c = info_query_count;
    pthread_mutex_unlock(&lock);
    return c;
  }
};

struct SimMuxSlot {
  pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
  bool used = false;
};

struct SimSemSlot {
  pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
  pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
  bool cond_init = false;
  uint16_t count = 0U;
  uint16_t max_count = 1U;
  bool used = false;
};

inline SimMuxSlot* MuxTable() noexcept {
  static SimMuxSlot table[kMaxSimHandles];
  return table;
}

inline pthread_mutex_t& MuxTableLock() noexcept {
  static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
  return lock;
}

inline SimSemSlot* SemTable() noexcept {
  static SimSemSlot table[kMaxSimHandles];
  return table;
}

inline pthread_mutex_t& SemTableLock() noexcept {
  static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
  return lock;
}

inline std::atomic<bool>& MockClockEnabled() noexcept {
  static std::atomic<bool> enabled{false};
  return enabled;
}

inline std::atomic<uint32_t>& MockClockMs() noexcept {
  static std::atomic<uint32_t> now_ms{0U};
  return now_ms;
}

inline void SetMockNowMs(uint32_t ms) noexcept {
  MockClockMs().store(ms, std::memory_order_release);
  MockClockEnabled().store(true, std::memory_order_release);
}

inline void AdvanceMockNowMs(uint32_t delta_ms) noexcept {
  const uint32_t cur = MockClockMs().load(std::memory_order_acquire);
  MockClockMs().store(static_cast<uint32_t>(cur + delta_ms), std::memory_order_release);
}

inline void UseRealClock() noexcept {
  MockClockEnabled().store(false, std::memory_order_release);
}

inline uint32_t RealNowMs() noexcept {
  struct timespec ts {};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  const uint64_t ms = static_cast<uint64_t>(ts.tv_sec) * 1000ULL +
                      static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
  return static_cast<uint32_t>(ms);
}

inline struct timespec MakeDeadlineMs(uint32_t timeout_ms) noexcept {
  struct timespec ts {};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  const uint64_t add_ns = static_cast<uint64_t>(timeout_ms) * 1000000ULL;
  const uint64_t total_ns = static_cast<uint64_t>(ts.tv_nsec) + add_ns;
  ts.tv_sec += static_cast<time_t>(total_ns / 1000000000ULL);
  ts.tv_nsec = static_cast<long>(total_ns % 1000000000ULL);
  return ts;
}

}  // namespace sim

namespace os {

inline uint32_t NowMs() noexcept {
  if (sim::MockClockEnabled().load(std::memory_order_acquire)) {
    return sim::MockClockMs().load(std::memory_order_acquire);
  }
  return sim::RealNowMs();
}

inline uint32_t MsToTicks(uint32_t ms) noexcept { return ms; }

}  // namespace os
}  // namespace modem_log

inline UINT32 LOS_MemInit(VOID* pool, UINT32 size) noexcept {
  if (pool == nullptr || size == 0U) {
    return LOS_NOK;
  }
  auto* sim_pool = static_cast<modem_log::sim::SimPsramPool*>(pool);
  sim_pool->Reset(size);
  return LOS_OK;
}

inline UINT32 LOS_MemInfoGet(VOID* pool, LOS_MEM_POOL_STATUS* poolStatus) noexcept {
  if (pool == nullptr || poolStatus == nullptr) {
    return LOS_NOK;
  }
  auto* sim_pool = static_cast<modem_log::sim::SimPsramPool*>(pool);
  pthread_mutex_lock(&sim_pool->lock);
  if (!sim_pool->initialized) {
    pthread_mutex_unlock(&sim_pool->lock);
    return LOS_NOK;
  }
  ++sim_pool->info_query_count;
  const uint32_t free_bytes =
      (sim_pool->pool_size > sim_pool->used_size)
          ? (sim_pool->pool_size - sim_pool->used_size)
          : 0U;
  uint32_t max_free = free_bytes;
  if (sim_pool->forced_max_free_node > 0U && sim_pool->forced_max_free_node < max_free) {
    max_free = sim_pool->forced_max_free_node;
  }
  poolStatus->totalUsedSize = sim_pool->used_size;
  poolStatus->totalFreeSize = free_bytes;
  poolStatus->maxFreeNodeSize = max_free;
  poolStatus->usedNodeNum = sim_pool->used_node_num;
  poolStatus->freeNodeNum = sim_pool->free_node_num;
  poolStatus->usageWaterLine = sim_pool->water_line;
  pthread_mutex_unlock(&sim_pool->lock);
  return LOS_OK;
}

inline VOID* LOS_MemAllocAlign(VOID* pool, UINT32 size, UINT32 boundary) noexcept {
  if (pool == nullptr || size == 0U) {
    return nullptr;
  }
  const uint32_t align = (boundary < sizeof(void*)) ? static_cast<uint32_t>(sizeof(void*)) : boundary;
  auto* sim_pool = static_cast<modem_log::sim::SimPsramPool*>(pool);
  pthread_mutex_lock(&sim_pool->lock);
  if (!sim_pool->initialized) {
    pthread_mutex_unlock(&sim_pool->lock);
    return nullptr;
  }
  const uint32_t free_bytes =
      (sim_pool->pool_size > sim_pool->used_size)
          ? (sim_pool->pool_size - sim_pool->used_size)
          : 0U;
  const uint32_t effective_max_free =
      (sim_pool->forced_max_free_node > 0U && sim_pool->forced_max_free_node < free_bytes)
          ? sim_pool->forced_max_free_node
          : free_bytes;
  if (size > effective_max_free) {
    pthread_mutex_unlock(&sim_pool->lock);
    return nullptr;
  }

  int32_t free_slot = -1;
  for (uint32_t i = 0U; i < modem_log::sim::kMaxAllocEntries; ++i) {
    if (!sim_pool->entries[i].in_use) {
      free_slot = static_cast<int32_t>(i);
      break;
    }
  }
  if (free_slot < 0) {
    pthread_mutex_unlock(&sim_pool->lock);
    return nullptr;
  }

  void* raw = nullptr;
  if (posix_memalign(&raw, align, size) != 0 || raw == nullptr) {
    pthread_mutex_unlock(&sim_pool->lock);
    return nullptr;
  }

  sim_pool->entries[free_slot].ptr = raw;
  sim_pool->entries[free_slot].size = size;
  sim_pool->entries[free_slot].in_use = true;
  sim_pool->used_size += size;
  if (sim_pool->used_size > sim_pool->water_line) {
    sim_pool->water_line = sim_pool->used_size;
  }
  ++sim_pool->used_node_num;
  ++sim_pool->alloc_count;
  pthread_mutex_unlock(&sim_pool->lock);
  return raw;
}

inline VOID* LOS_MemAlloc(VOID* pool, UINT32 size) noexcept {
  return LOS_MemAllocAlign(pool, size, static_cast<UINT32>(sizeof(void*)));
}

inline UINT32 LOS_MemFree(VOID* pool, VOID* ptr) noexcept {
  if (pool == nullptr || ptr == nullptr) {
    return LOS_NOK;
  }
  auto* sim_pool = static_cast<modem_log::sim::SimPsramPool*>(pool);
  pthread_mutex_lock(&sim_pool->lock);
  for (uint32_t i = 0U; i < modem_log::sim::kMaxAllocEntries; ++i) {
    if (sim_pool->entries[i].in_use && sim_pool->entries[i].ptr == ptr) {
      sim_pool->used_size -= sim_pool->entries[i].size;
      --sim_pool->used_node_num;
      ++sim_pool->free_count;
      sim_pool->entries[i] = modem_log::sim::AllocEntry{};
      pthread_mutex_unlock(&sim_pool->lock);
      std::free(ptr);
      return LOS_OK;
    }
  }
  pthread_mutex_unlock(&sim_pool->lock);
  return LOS_NOK;
}

inline UINT32 LOS_MuxCreate(UINT32* muxHandle) noexcept {
  if (muxHandle == nullptr) {
    return LOS_NOK;
  }
  pthread_mutex_lock(&modem_log::sim::MuxTableLock());
  auto* table = modem_log::sim::MuxTable();
  for (uint32_t i = 0U; i < modem_log::sim::kMaxSimHandles; ++i) {
    if (!table[i].used) {
      pthread_mutex_init(&table[i].mtx, nullptr);
      table[i].used = true;
      *muxHandle = i + 1U;
      pthread_mutex_unlock(&modem_log::sim::MuxTableLock());
      return LOS_OK;
    }
  }
  pthread_mutex_unlock(&modem_log::sim::MuxTableLock());
  return LOS_NOK;
}

inline UINT32 LOS_MuxDelete(UINT32 muxHandle) noexcept {
  if (muxHandle == 0U || muxHandle > modem_log::sim::kMaxSimHandles) {
    return LOS_NOK;
  }
  pthread_mutex_lock(&modem_log::sim::MuxTableLock());
  auto* slot = &modem_log::sim::MuxTable()[muxHandle - 1U];
  if (!slot->used) {
    pthread_mutex_unlock(&modem_log::sim::MuxTableLock());
    return LOS_NOK;
  }
  pthread_mutex_destroy(&slot->mtx);
  slot->used = false;
  pthread_mutex_unlock(&modem_log::sim::MuxTableLock());
  return LOS_OK;
}

inline UINT32 LOS_MuxPend(UINT32 muxHandle, UINT32 timeout) noexcept {
  if (muxHandle == 0U || muxHandle > modem_log::sim::kMaxSimHandles) {
    return LOS_NOK;
  }
  auto* slot = &modem_log::sim::MuxTable()[muxHandle - 1U];
  if (timeout == LOS_WAIT_FOREVER) {
    return (pthread_mutex_lock(&slot->mtx) == 0) ? LOS_OK : LOS_NOK;
  }
  if (timeout == 0U) {
    return (pthread_mutex_trylock(&slot->mtx) == 0) ? LOS_OK : LOS_ERRNO_MUX_TIMEOUT;
  }
  const struct timespec ts = modem_log::sim::MakeDeadlineMs(timeout);
  const int rc = pthread_mutex_timedlock(&slot->mtx, &ts);
  return (rc == 0) ? LOS_OK : LOS_ERRNO_MUX_TIMEOUT;
}

inline UINT32 LOS_MuxPost(UINT32 muxHandle) noexcept {
  if (muxHandle == 0U || muxHandle > modem_log::sim::kMaxSimHandles) {
    return LOS_NOK;
  }
  auto* slot = &modem_log::sim::MuxTable()[muxHandle - 1U];
  return (pthread_mutex_unlock(&slot->mtx) == 0) ? LOS_OK : LOS_NOK;
}

inline UINT32 LOS_BinarySemCreate(UINT16 count, UINT32* semHandle) noexcept {
  if (semHandle == nullptr || count > 1U) {
    return LOS_NOK;
  }
  pthread_mutex_lock(&modem_log::sim::SemTableLock());
  auto* table = modem_log::sim::SemTable();
  for (uint32_t i = 0U; i < modem_log::sim::kMaxSimHandles; ++i) {
    if (!table[i].used) {
      pthread_mutex_init(&table[i].mtx, nullptr);
      pthread_condattr_t attr;
      pthread_condattr_init(&attr);
      pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
      pthread_cond_init(&table[i].cond, &attr);
      pthread_condattr_destroy(&attr);
      table[i].cond_init = true;
      table[i].count = count;
      table[i].max_count = 1U;
      table[i].used = true;
      *semHandle = i + 1U;
      pthread_mutex_unlock(&modem_log::sim::SemTableLock());
      return LOS_OK;
    }
  }
  pthread_mutex_unlock(&modem_log::sim::SemTableLock());
  return LOS_NOK;
}

inline UINT32 LOS_SemDelete(UINT32 semHandle) noexcept {
  if (semHandle == 0U || semHandle > modem_log::sim::kMaxSimHandles) {
    return LOS_NOK;
  }
  pthread_mutex_lock(&modem_log::sim::SemTableLock());
  auto* slot = &modem_log::sim::SemTable()[semHandle - 1U];
  if (!slot->used) {
    pthread_mutex_unlock(&modem_log::sim::SemTableLock());
    return LOS_NOK;
  }
  if (slot->cond_init) {
    pthread_cond_destroy(&slot->cond);
    slot->cond_init = false;
  }
  pthread_mutex_destroy(&slot->mtx);
  slot->used = false;
  pthread_mutex_unlock(&modem_log::sim::SemTableLock());
  return LOS_OK;
}

inline UINT32 LOS_SemPend(UINT32 semHandle, UINT32 timeout) noexcept {
  if (semHandle == 0U || semHandle > modem_log::sim::kMaxSimHandles) {
    return LOS_NOK;
  }
  auto* slot = &modem_log::sim::SemTable()[semHandle - 1U];
  pthread_mutex_lock(&slot->mtx);
  if (timeout == 0U) {
    if (slot->count > 0U) {
      --slot->count;
      pthread_mutex_unlock(&slot->mtx);
      return LOS_OK;
    }
    pthread_mutex_unlock(&slot->mtx);
    return LOS_ERRNO_SEM_TIMEOUT;
  }
  if (timeout == LOS_WAIT_FOREVER) {
    while (slot->count == 0U) {
      pthread_cond_wait(&slot->cond, &slot->mtx);
    }
    --slot->count;
    pthread_mutex_unlock(&slot->mtx);
    return LOS_OK;
  }
  const struct timespec deadline = modem_log::sim::MakeDeadlineMs(timeout);
  while (slot->count == 0U) {
    const int rc = pthread_cond_timedwait(&slot->cond, &slot->mtx, &deadline);
    if (rc == ETIMEDOUT && slot->count == 0U) {
      pthread_mutex_unlock(&slot->mtx);
      return LOS_ERRNO_SEM_TIMEOUT;
    }
  }
  --slot->count;
  pthread_mutex_unlock(&slot->mtx);
  return LOS_OK;
}

inline UINT32 LOS_SemPost(UINT32 semHandle) noexcept {
  if (semHandle == 0U || semHandle > modem_log::sim::kMaxSimHandles) {
    return LOS_NOK;
  }
  auto* slot = &modem_log::sim::SemTable()[semHandle - 1U];
  pthread_mutex_lock(&slot->mtx);
  if (slot->count >= slot->max_count) {
    pthread_mutex_unlock(&slot->mtx);
    return LOS_ERRNO_SEM_OVERFLOW;
  }
  ++slot->count;
  pthread_cond_signal(&slot->cond);
  pthread_mutex_unlock(&slot->mtx);
  return LOS_OK;
}

#endif  // __LITEOS_M__

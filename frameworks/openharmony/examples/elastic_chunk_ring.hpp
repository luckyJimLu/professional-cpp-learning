#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>

#include "los_adapter.hpp"

namespace modem_log {

constexpr uint32_t kChunkAlignment = 64U;
constexpr uint32_t kDefaultChunkSize = 16U * 1024U;
constexpr uint16_t kDefaultMinChunks = 4U;
constexpr uint16_t kDefaultMaxChunks = 64U;
constexpr uint32_t kDefaultPoolReserveBytes = 128U * 1024U;
constexpr uint32_t kDefaultShrinkHoldMs = 5000U;
constexpr uint32_t kDefaultShrinkStepMs = 1000U;
constexpr uint32_t kDefaultAllocCooldownMs = 200U;
constexpr uint32_t kDefaultFlushTimeoutMs = 250U;

enum class ErrorCode : int32_t {
  kOk = 0,
  kInvalidArg = -1,
  kOsError = -2,
  kBusy = -3,
};

inline bool TimeElapsed(uint32_t now_ms, uint32_t since_ms, uint32_t threshold_ms) noexcept {
  return static_cast<uint32_t>(now_ms - since_ms) >= threshold_ms;
}

// Intrusive list node + 64-byte aligned payload header.
struct alignas(64) ElasticChunk {
  ElasticChunk* next;
  uint32_t capacity;
  uint32_t len;
  uint32_t seq;
  uint32_t first_rx_ms;
  uint32_t flags;
  uint8_t reserved[kChunkAlignment - sizeof(ElasticChunk*) - 5U * sizeof(uint32_t)];

  uint8_t* Data() noexcept {
    return reinterpret_cast<uint8_t*>(this) + sizeof(ElasticChunk);
  }
  const uint8_t* Data() const noexcept {
    return reinterpret_cast<const uint8_t*>(this) + sizeof(ElasticChunk);
  }
  uint32_t Remaining() const noexcept { return (len < capacity) ? (capacity - len) : 0U; }
  void ResetPayload() noexcept {
    next = nullptr;
    len = 0U;
    first_rx_ms = 0U;
    flags = 0U;
  }
};

static_assert(sizeof(ElasticChunk) == kChunkAlignment,
              "ElasticChunk header must be exactly 64 bytes");

struct RingConfig {
  void* modem_mem_pool = nullptr;
  uint32_t chunk_size = kDefaultChunkSize;
  uint16_t min_chunks = kDefaultMinChunks;
  uint16_t max_chunks = kDefaultMaxChunks;
  uint32_t pool_reserve_bytes = kDefaultPoolReserveBytes;
  uint32_t shrink_hold_ms = kDefaultShrinkHoldMs;
  uint32_t shrink_step_ms = kDefaultShrinkStepMs;
  uint32_t alloc_cooldown_ms = kDefaultAllocCooldownMs;
};

struct DropNotice {
  uint64_t rx_bytes = 0U;
  uint32_t rx_pkts = 0U;
  uint64_t disk_bytes = 0U;
  uint32_t disk_chunks = 0U;

  bool Empty() const noexcept {
    return (rx_bytes == 0U) && (rx_pkts == 0U) && (disk_bytes == 0U) && (disk_chunks == 0U);
  }
};

struct RingStats {
  uint16_t allocated_chunks = 0U;
  uint16_t peak_chunks = 0U;
  uint16_t ready_chunks = 0U;
  uint16_t free_chunks = 0U;
  uint16_t inflight_chunks = 0U;
  uint64_t rx_bytes = 0U;
  uint64_t written_bytes = 0U;
  uint64_t dropped_rx_bytes = 0U;
  uint32_t dropped_rx_pkts = 0U;
  uint64_t dropped_disk_bytes = 0U;
  uint32_t dropped_chunks = 0U;
  uint32_t scale_up_count = 0U;
  uint32_t scale_down_count = 0U;
  uint32_t alloc_fail_count = 0U;
  uint32_t write_err_count = 0U;
};

// Lightweight RAII mutex guard for LiteOS-M LOS_Mux.
class ScopedMuxLock {
 public:
  explicit ScopedMuxLock(UINT32 mux_handle) noexcept
      : mux_handle_(mux_handle),
        locked_(LOS_MuxPend(mux_handle_, LOS_WAIT_FOREVER) == LOS_OK) {}
  ~ScopedMuxLock() noexcept {
    if (locked_) {
      (void)LOS_MuxPost(mux_handle_);
    }
  }

  ScopedMuxLock(const ScopedMuxLock&) = delete;
  ScopedMuxLock& operator=(const ScopedMuxLock&) = delete;

  bool IsLocked() const noexcept { return locked_; }

 private:
  UINT32 mux_handle_;
  bool locked_;
};

// Strict SPSC elastic chunk ring using intrusive lists + 1 mutex + 1 binary semaphore.
class ElasticChunkRing {
 public:
  ElasticChunkRing() noexcept = default;
  ~ElasticChunkRing() noexcept;

  ElasticChunkRing(const ElasticChunkRing&) = delete;
  ElasticChunkRing& operator=(const ElasticChunkRing&) = delete;

  ErrorCode Init(const RingConfig& cfg) noexcept;
  void Stop() noexcept;
  ErrorCode Deinit() noexcept;

  // Single producer (SocketRxLoop): non-blocking acquire, scale-up when empty.
  ElasticChunk* AcquireWriteChunk() noexcept;
  ErrorCode SubmitWriteChunk(ElasticChunk* chunk) noexcept;
  void RecycleWriteChunk(ElasticChunk* chunk) noexcept;

  // Single consumer (DiskWriteLoop): waits for ready chunk, shrinks on idle timeout.
  ElasticChunk* PopReadChunk(uint32_t wait_ms) noexcept;
  void RecycleReadChunk(ElasticChunk* chunk, bool write_ok) noexcept;

  // Attempts to release 1 surplus free chunk per 2-timestamp hysteresis rules.
  bool TryShrink() noexcept;

  // Unified discontinuity tracking across socket drain and disk failure.
  void RecordDroppedRx(uint32_t bytes, uint32_t pkts) noexcept;
  bool TakePendingDrops(DropNotice* out) noexcept;
  void RestorePendingDrops(const DropNotice& notice) noexcept;

  ErrorCode GetStats(RingStats* out) const noexcept;
  bool IsStopped() const noexcept { return stopped_.load(std::memory_order_acquire); }

 private:
  ElasticChunk* AllocChunkFromPool() noexcept;
  void FreeChunkToPool(ElasticChunk* chunk) noexcept;

  void PushFreeLocked(ElasticChunk* chunk) noexcept;
  ElasticChunk* PopFreeLocked() noexcept;
  void PushReadyLocked(ElasticChunk* chunk) noexcept;
  ElasticChunk* PopReadyLocked() noexcept;
  ElasticChunk* TryPopShrinkLocked(uint32_t now_ms) noexcept;
  void VerifyInvariantLocked() const noexcept;

  RingConfig cfg_{};

  ElasticChunk* free_head_ = nullptr;
  uint16_t free_count_ = 0U;

  ElasticChunk* ready_head_ = nullptr;
  ElasticChunk* ready_tail_ = nullptr;
  uint16_t ready_count_ = 0U;

  uint16_t allocated_chunks_ = 0U;
  uint16_t inflight_chunks_ = 0U;

  UINT32 lock_ = 0U;
  UINT32 sem_ready_ = 0U;
  bool lock_created_ = false;
  bool sem_created_ = false;
  bool initialized_ = false;

  std::atomic<bool> stopped_{false};

  uint32_t next_seq_ = 0U;
  uint32_t last_busy_ms_ = 0U;
  uint32_t last_shrink_ms_ = 0U;
  uint32_t last_alloc_fail_ms_ = 0U;
  bool alloc_cooling_ = false;

  uint64_t pending_drop_rx_bytes_ = 0U;
  uint32_t pending_drop_rx_pkts_ = 0U;
  uint64_t pending_drop_disk_bytes_ = 0U;
  uint32_t pending_drop_disk_chunks_ = 0U;

  RingStats stats_{};
};

}  // namespace modem_log

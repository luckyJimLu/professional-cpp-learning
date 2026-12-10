#include "elastic_chunk_ring.hpp"

#include <cassert>

namespace modem_log {

ElasticChunkRing::~ElasticChunkRing() noexcept {
  if (initialized_) {
    Stop();
    (void)Deinit();
  }
}

ErrorCode ElasticChunkRing::Init(const RingConfig& cfg) noexcept {
  if (initialized_) {
    return ErrorCode::kBusy;
  }
  if (cfg.modem_mem_pool == nullptr || cfg.chunk_size == 0U || cfg.min_chunks == 0U ||
      cfg.max_chunks < cfg.min_chunks) {
    return ErrorCode::kInvalidArg;
  }

  cfg_ = cfg;
  free_head_ = nullptr;
  free_count_ = 0U;
  ready_head_ = nullptr;
  ready_tail_ = nullptr;
  ready_count_ = 0U;
  allocated_chunks_ = 0U;
  inflight_chunks_ = 0U;
  lock_ = 0U;
  sem_ready_ = 0U;
  lock_created_ = false;
  sem_created_ = false;
  stopped_.store(false, std::memory_order_release);
  next_seq_ = 0U;

  const uint32_t now = os::NowMs();
  last_busy_ms_ = now;
  last_shrink_ms_ = now;
  last_alloc_fail_ms_ = now;
  alloc_cooling_ = false;

  pending_drop_rx_bytes_ = 0U;
  pending_drop_rx_pkts_ = 0U;
  pending_drop_disk_bytes_ = 0U;
  pending_drop_disk_chunks_ = 0U;
  stats_ = RingStats{};

  if (LOS_MuxCreate(&lock_) != LOS_OK) {
    return ErrorCode::kOsError;
  }
  lock_created_ = true;

  if (LOS_BinarySemCreate(0U, &sem_ready_) != LOS_OK) {
    (void)LOS_MuxDelete(lock_);
    lock_created_ = false;
    lock_ = 0U;
    return ErrorCode::kOsError;
  }
  sem_created_ = true;

  // Best-effort pre-allocation of min_chunks; 0-chunk boot degradation is valid.
  for (uint16_t i = 0U; i < cfg_.min_chunks; ++i) {
    ElasticChunk* chunk = AllocChunkFromPool();
    if (chunk == nullptr) {
      ++stats_.alloc_fail_count;
      break;
    }
    PushFreeLocked(chunk);
    ++allocated_chunks_;
  }

  stats_.allocated_chunks = allocated_chunks_;
  stats_.peak_chunks = allocated_chunks_;
  stats_.free_chunks = free_count_;
  stats_.ready_chunks = ready_count_;
  stats_.inflight_chunks = inflight_chunks_;

  initialized_ = true;
  VerifyInvariantLocked();
  return ErrorCode::kOk;
}

void ElasticChunkRing::Stop() noexcept {
  stopped_.store(true, std::memory_order_release);
  if (sem_created_) {
    (void)LOS_SemPost(sem_ready_);
  }
}

ErrorCode ElasticChunkRing::Deinit() noexcept {
  if (!initialized_) {
    return ErrorCode::kOk;
  }

  ElasticChunk* free_chain = nullptr;
  ElasticChunk* ready_chain = nullptr;
  {
    ScopedMuxLock guard(lock_);
    if (!guard.IsLocked()) {
      return ErrorCode::kOsError;
    }
    if (inflight_chunks_ != 0U) {
      return ErrorCode::kBusy;
    }
    free_chain = free_head_;
    ready_chain = ready_head_;
    free_head_ = nullptr;
    free_count_ = 0U;
    ready_head_ = nullptr;
    ready_tail_ = nullptr;
    ready_count_ = 0U;
    allocated_chunks_ = 0U;
    initialized_ = false;
  }

  while (free_chain != nullptr) {
    ElasticChunk* next = free_chain->next;
    FreeChunkToPool(free_chain);
    free_chain = next;
  }
  while (ready_chain != nullptr) {
    ElasticChunk* next = ready_chain->next;
    FreeChunkToPool(ready_chain);
    ready_chain = next;
  }

  if (sem_created_) {
    (void)LOS_SemDelete(sem_ready_);
    sem_created_ = false;
    sem_ready_ = 0U;
  }
  if (lock_created_) {
    (void)LOS_MuxDelete(lock_);
    lock_created_ = false;
    lock_ = 0U;
  }
  return ErrorCode::kOk;
}

ElasticChunk* ElasticChunkRing::AcquireWriteChunk() noexcept {
  if (!initialized_ || IsStopped()) {
    return nullptr;
  }

  const uint32_t now = os::NowMs();
  {
    ScopedMuxLock guard(lock_);
    if (!guard.IsLocked() || IsStopped()) {
      return nullptr;
    }

    if (free_head_ != nullptr) {
      ElasticChunk* chunk = PopFreeLocked();
      ++inflight_chunks_;
      stats_.free_chunks = free_count_;
      stats_.inflight_chunks = inflight_chunks_;
      if (free_head_ == nullptr) {
        last_busy_ms_ = now;
      }
      VerifyInvariantLocked();
      return chunk;
    }

    // Free list exhausted: mark pool busy to reset shrink hysteresis.
    last_busy_ms_ = now;

    if (allocated_chunks_ >= cfg_.max_chunks) {
      VerifyInvariantLocked();
      return nullptr;
    }

    if (alloc_cooling_) {
      if (!TimeElapsed(now, last_alloc_fail_ms_, cfg_.alloc_cooldown_ms)) {
        VerifyInvariantLocked();
        return nullptr;
      }
      alloc_cooling_ = false;
    }
  }

  // Scale-up path strictly outside mutex.
  ElasticChunk* new_chunk = AllocChunkFromPool();

  {
    ScopedMuxLock guard(lock_);
    if (!guard.IsLocked()) {
      if (new_chunk != nullptr) {
        FreeChunkToPool(new_chunk);
      }
      return nullptr;
    }

    if (new_chunk != nullptr) {
      if (IsStopped() || allocated_chunks_ >= cfg_.max_chunks) {
        VerifyInvariantLocked();
        new_chunk->next = nullptr;
      } else {
        ++allocated_chunks_;
        ++inflight_chunks_;
        ++stats_.scale_up_count;
        stats_.allocated_chunks = allocated_chunks_;
        if (allocated_chunks_ > stats_.peak_chunks) {
          stats_.peak_chunks = allocated_chunks_;
        }
        stats_.inflight_chunks = inflight_chunks_;
        last_busy_ms_ = os::NowMs();
        alloc_cooling_ = false;
        VerifyInvariantLocked();
        return new_chunk;
      }
    } else {
      ++stats_.alloc_fail_count;
      last_alloc_fail_ms_ = os::NowMs();
      alloc_cooling_ = true;
      VerifyInvariantLocked();
      return nullptr;
    }
  }

  FreeChunkToPool(new_chunk);
  return nullptr;
}

ErrorCode ElasticChunkRing::SubmitWriteChunk(ElasticChunk* chunk) noexcept {
  if (!initialized_ || chunk == nullptr || chunk->len == 0U || chunk->len > chunk->capacity) {
    return ErrorCode::kInvalidArg;
  }

  bool was_empty = false;
  {
    ScopedMuxLock guard(lock_);
    if (!guard.IsLocked()) {
      return ErrorCode::kOsError;
    }
    chunk->seq = ++next_seq_;
    was_empty = (ready_count_ == 0U);
    PushReadyLocked(chunk);
    if (inflight_chunks_ > 0U) {
      --inflight_chunks_;
    }
    stats_.rx_bytes += chunk->len;
    stats_.ready_chunks = ready_count_;
    stats_.inflight_chunks = inflight_chunks_;
    VerifyInvariantLocked();
  }

  if (was_empty) {
    (void)LOS_SemPost(sem_ready_);
  }
  return ErrorCode::kOk;
}

void ElasticChunkRing::RecycleWriteChunk(ElasticChunk* chunk) noexcept {
  if (!initialized_ || chunk == nullptr) {
    return;
  }

  ScopedMuxLock guard(lock_);
  if (!guard.IsLocked()) {
    return;
  }
  chunk->ResetPayload();
  PushFreeLocked(chunk);
  if (inflight_chunks_ > 0U) {
    --inflight_chunks_;
  }
  stats_.free_chunks = free_count_;
  stats_.inflight_chunks = inflight_chunks_;
  VerifyInvariantLocked();
}

ElasticChunk* ElasticChunkRing::PopReadChunk(uint32_t wait_ms) noexcept {
  if (!initialized_) {
    return nullptr;
  }

  const uint32_t start_ms = os::NowMs();

  for (;;) {
    {
      ScopedMuxLock guard(lock_);
      if (!guard.IsLocked()) {
        return nullptr;
      }
      if (ready_head_ != nullptr) {
        ElasticChunk* chunk = PopReadyLocked();
        ++inflight_chunks_;
        stats_.ready_chunks = ready_count_;
        stats_.inflight_chunks = inflight_chunks_;
        VerifyInvariantLocked();
        return chunk;
      }
      if (IsStopped()) {
        VerifyInvariantLocked();
        return nullptr;
      }
    }

    uint32_t pend_ticks = LOS_WAIT_FOREVER;
    if (wait_ms != LOS_WAIT_FOREVER) {
      const uint32_t elapsed = static_cast<uint32_t>(os::NowMs() - start_ms);
      if (wait_ms == 0U || elapsed >= wait_ms) {
        (void)TryShrink();
        return nullptr;
      }
      pend_ticks = os::MsToTicks(wait_ms - elapsed);
    }

    const UINT32 sem_ret = LOS_SemPend(sem_ready_, pend_ticks);
    if (sem_ret == LOS_ERRNO_SEM_TIMEOUT) {
      (void)TryShrink();
      return nullptr;
    }
    if (sem_ret != LOS_OK) {
      return nullptr;
    }
  }
}

void ElasticChunkRing::RecycleReadChunk(ElasticChunk* chunk, bool write_ok) noexcept {
  if (!initialized_ || chunk == nullptr) {
    return;
  }

  ElasticChunk* to_free = nullptr;
  {
    ScopedMuxLock guard(lock_);
    if (!guard.IsLocked()) {
      return;
    }

    if (write_ok) {
      stats_.written_bytes += chunk->len;
    } else {
      ++stats_.write_err_count;
      ++stats_.dropped_chunks;
      stats_.dropped_disk_bytes += chunk->len;
      pending_drop_disk_bytes_ += chunk->len;
      ++pending_drop_disk_chunks_;
    }

    chunk->ResetPayload();
    PushFreeLocked(chunk);
    if (inflight_chunks_ > 0U) {
      --inflight_chunks_;
    }
    stats_.free_chunks = free_count_;
    stats_.inflight_chunks = inflight_chunks_;

    to_free = TryPopShrinkLocked(os::NowMs());
    VerifyInvariantLocked();
  }

  if (to_free != nullptr) {
    FreeChunkToPool(to_free);
  }
}

bool ElasticChunkRing::TryShrink() noexcept {
  if (!initialized_) {
    return false;
  }

  ElasticChunk* to_free = nullptr;
  {
    ScopedMuxLock guard(lock_);
    if (!guard.IsLocked()) {
      return false;
    }
    to_free = TryPopShrinkLocked(os::NowMs());
    VerifyInvariantLocked();
  }

  if (to_free != nullptr) {
    FreeChunkToPool(to_free);
    return true;
  }
  return false;
}

void ElasticChunkRing::RecordDroppedRx(uint32_t bytes, uint32_t pkts) noexcept {
  if (!initialized_) {
    return;
  }
  ScopedMuxLock guard(lock_);
  if (!guard.IsLocked()) {
    return;
  }
  stats_.dropped_rx_bytes += bytes;
  stats_.dropped_rx_pkts += pkts;
  pending_drop_rx_bytes_ += bytes;
  pending_drop_rx_pkts_ += pkts;
}

bool ElasticChunkRing::TakePendingDrops(DropNotice* out) noexcept {
  if (!initialized_ || out == nullptr) {
    return false;
  }
  ScopedMuxLock guard(lock_);
  if (!guard.IsLocked()) {
    return false;
  }
  out->rx_bytes = pending_drop_rx_bytes_;
  out->rx_pkts = pending_drop_rx_pkts_;
  out->disk_bytes = pending_drop_disk_bytes_;
  out->disk_chunks = pending_drop_disk_chunks_;

  if (out->Empty()) {
    return false;
  }
  pending_drop_rx_bytes_ = 0U;
  pending_drop_rx_pkts_ = 0U;
  pending_drop_disk_bytes_ = 0U;
  pending_drop_disk_chunks_ = 0U;
  return true;
}

void ElasticChunkRing::RestorePendingDrops(const DropNotice& notice) noexcept {
  if (!initialized_ || notice.Empty()) {
    return;
  }
  ScopedMuxLock guard(lock_);
  if (!guard.IsLocked()) {
    return;
  }
  pending_drop_rx_bytes_ += notice.rx_bytes;
  pending_drop_rx_pkts_ += notice.rx_pkts;
  pending_drop_disk_bytes_ += notice.disk_bytes;
  pending_drop_disk_chunks_ += notice.disk_chunks;
}

ErrorCode ElasticChunkRing::GetStats(RingStats* out) const noexcept {
  if (!initialized_ || out == nullptr) {
    return ErrorCode::kInvalidArg;
  }
  ScopedMuxLock guard(lock_);
  if (!guard.IsLocked()) {
    return ErrorCode::kOsError;
  }
  *out = stats_;
  return ErrorCode::kOk;
}

ElasticChunk* ElasticChunkRing::AllocChunkFromPool() noexcept {
  const uint32_t alloc_size = static_cast<uint32_t>(sizeof(ElasticChunk)) + cfg_.chunk_size;
  const uint64_t need_with_align =
      static_cast<uint64_t>(alloc_size) + static_cast<uint64_t>(kChunkAlignment);
  const uint64_t min_free_required =
      static_cast<uint64_t>(cfg_.pool_reserve_bytes) + need_with_align;

  LOS_MEM_POOL_STATUS pool_status{};
  if (LOS_MemInfoGet(cfg_.modem_mem_pool, &pool_status) != LOS_OK) {
    return nullptr;
  }
  if (static_cast<uint64_t>(pool_status.totalFreeSize) <= min_free_required ||
      static_cast<uint64_t>(pool_status.maxFreeNodeSize) < need_with_align) {
    return nullptr;
  }

  void* raw = LOS_MemAllocAlign(cfg_.modem_mem_pool, alloc_size, kChunkAlignment);
  if (raw == nullptr) {
    return nullptr;
  }

  ElasticChunk* chunk = ::new (raw) ElasticChunk{};
  chunk->next = nullptr;
  chunk->capacity = cfg_.chunk_size;
  chunk->len = 0U;
  chunk->seq = 0U;
  chunk->first_rx_ms = 0U;
  chunk->flags = 0U;
  return chunk;
}

void ElasticChunkRing::FreeChunkToPool(ElasticChunk* chunk) noexcept {
  if (chunk == nullptr) {
    return;
  }
  chunk->~ElasticChunk();
  (void)LOS_MemFree(cfg_.modem_mem_pool, chunk);
}

void ElasticChunkRing::PushFreeLocked(ElasticChunk* chunk) noexcept {
  chunk->next = free_head_;
  free_head_ = chunk;
  ++free_count_;
}

ElasticChunk* ElasticChunkRing::PopFreeLocked() noexcept {
  ElasticChunk* chunk = free_head_;
  if (chunk != nullptr) {
    free_head_ = chunk->next;
    chunk->next = nullptr;
    --free_count_;
  }
  return chunk;
}

void ElasticChunkRing::PushReadyLocked(ElasticChunk* chunk) noexcept {
  chunk->next = nullptr;
  if (ready_tail_ == nullptr) {
    ready_head_ = chunk;
    ready_tail_ = chunk;
  } else {
    ready_tail_->next = chunk;
    ready_tail_ = chunk;
  }
  ++ready_count_;
}

ElasticChunk* ElasticChunkRing::PopReadyLocked() noexcept {
  ElasticChunk* chunk = ready_head_;
  if (chunk != nullptr) {
    ready_head_ = chunk->next;
    if (ready_head_ == nullptr) {
      ready_tail_ = nullptr;
    }
    chunk->next = nullptr;
    --ready_count_;
  }
  return chunk;
}

ElasticChunk* ElasticChunkRing::TryPopShrinkLocked(uint32_t now_ms) noexcept {
  if (allocated_chunks_ > cfg_.min_chunks && free_head_ != nullptr &&
      TimeElapsed(now_ms, last_busy_ms_, cfg_.shrink_hold_ms) &&
      TimeElapsed(now_ms, last_shrink_ms_, cfg_.shrink_step_ms)) {
    ElasticChunk* to_free = PopFreeLocked();
    --allocated_chunks_;
    --stats_.free_chunks;
    stats_.allocated_chunks = allocated_chunks_;
    ++stats_.scale_down_count;
    last_shrink_ms_ = now_ms;
    return to_free;
  }
  return nullptr;
}

void ElasticChunkRing::VerifyInvariantLocked() const noexcept {
  const uint32_t total = static_cast<uint32_t>(free_count_) +
                         static_cast<uint32_t>(ready_count_) +
                         static_cast<uint32_t>(inflight_chunks_);
  assert(total == static_cast<uint32_t>(allocated_chunks_));
  assert(inflight_chunks_ <= 2U);
  (void)total;
}

}  // namespace modem_log

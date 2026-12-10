#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <sys/types.h>

#include "elastic_chunk_ring.hpp"

namespace modem_log {

struct PipelineConfig {
  uint32_t flush_timeout_ms = kDefaultFlushTimeoutMs;
  uint32_t shrink_step_ms = kDefaultShrinkStepMs;
  uint32_t fsync_bytes_threshold = 128U * 1024U;
  uint32_t fsync_interval_ms = 15000U;
  uint32_t write_fail_burst_limit = 3U;
  uint32_t write_retry_interval_ms = 5000U;
};

// Optional I/O hooks for fault injection (short writes, ENOSPC, slow flash).
// Leave nullptr in production to use standard lwIP/POSIX recv, write, fsync.
struct PipelineIoOps {
  ssize_t (*recv_fn)(int fd, void* buf, size_t len, int flags, void* user_ctx) = nullptr;
  ssize_t (*write_fn)(int fd, const void* buf, size_t len, void* user_ctx) = nullptr;
  int (*fsync_fn)(int fd, void* user_ctx) = nullptr;
  void* user_ctx = nullptr;
};

struct PipelineContext {
  ElasticChunkRing ring;
  PipelineConfig cfg{};
  PipelineIoOps io{};
  int sock_fd = -1;
  int file_fd = -1;
  bool ring_ready = false;
  std::atomic<bool> force_stop{false};
  uint64_t fallback_dropped_bytes = 0U;
  uint32_t fallback_dropped_pkts = 0U;
};

void SocketRxLoop(PipelineContext* ctx) noexcept;
void DiskWriteLoop(PipelineContext* ctx) noexcept;

}  // namespace modem_log

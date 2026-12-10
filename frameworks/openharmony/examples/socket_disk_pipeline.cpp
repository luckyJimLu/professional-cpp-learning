#include "socket_disk_pipeline.hpp"

#include <cerrno>
#include <cstdio>

#if defined(__LITEOS_M__) || defined(OHOS_LITEOS_M)
#include "lwip/sockets.h"
#else
#include <sys/socket.h>
#endif
#include <unistd.h>

namespace modem_log {
namespace {

constexpr uint32_t kDiscardBufSize = 1024U;
constexpr uint32_t kMaxBatchDrainReads = 8U;

ssize_t DoRecv(const PipelineContext* ctx, void* buf, size_t len, int flags) noexcept {
  if (ctx->io.recv_fn != nullptr) {
    return ctx->io.recv_fn(ctx->sock_fd, buf, len, flags, ctx->io.user_ctx);
  }
  return ::recv(ctx->sock_fd, buf, len, flags);
}

ssize_t DoWrite(const PipelineContext* ctx, const void* buf, size_t len) noexcept {
  if (ctx->io.write_fn != nullptr) {
    return ctx->io.write_fn(ctx->file_fd, buf, len, ctx->io.user_ctx);
  }
  return ::write(ctx->file_fd, buf, len);
}

int DoFsync(const PipelineContext* ctx) noexcept {
  if (ctx->io.fsync_fn != nullptr) {
    return ctx->io.fsync_fn(ctx->file_fd, ctx->io.user_ctx);
  }
  return ::fsync(ctx->file_fd);
}

bool WriteAll(const PipelineContext* ctx, const uint8_t* data, size_t len) noexcept {
  size_t offset = 0U;
  while (offset < len) {
    const ssize_t n = DoWrite(ctx, data + offset, len - offset);
    if (n > 0) {
      offset += static_cast<size_t>(n);
      continue;
    }
    if (n < 0 && errno == EINTR) {
      continue;
    }
    return false;
  }
  return true;
}

// Returns 1 to continue loop, 0 on peer EOF, -1 on fatal socket error.
int DrainAndDropSocket(PipelineContext* ctx) noexcept {
  static uint8_t g_discard_buf[kDiscardBufSize];

  uint32_t batch_bytes = 0U;
  uint32_t batch_pkts = 0U;
  int result = 1;

  for (uint32_t i = 0U; i < kMaxBatchDrainReads; ++i) {
    const int flags = (i == 0U) ? 0 : MSG_DONTWAIT;
    const ssize_t n = DoRecv(ctx, g_discard_buf, sizeof(g_discard_buf), flags);
    if (n > 0) {
      batch_bytes += static_cast<uint32_t>(n);
      ++batch_pkts;
      continue;
    }
    if (n == 0) {
      result = 0;
      break;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
      result = 1;
      break;
    }
    result = -1;
    break;
  }

  if (batch_bytes > 0U) {
    if (ctx->ring_ready) {
      ctx->ring.RecordDroppedRx(batch_bytes, batch_pkts);
    } else {
      ctx->fallback_dropped_bytes += batch_bytes;
      ctx->fallback_dropped_pkts += batch_pkts;
    }
  }
  return result;
}

bool ShouldStopRx(const PipelineContext* ctx) noexcept {
  if (ctx->force_stop.load(std::memory_order_acquire)) {
    return true;
  }
  return ctx->ring_ready && ctx->ring.IsStopped();
}

}  // namespace

void SocketRxLoop(PipelineContext* ctx) noexcept {
  if (ctx == nullptr) {
    return;
  }

  ElasticChunk* cur = nullptr;

  while (!ShouldStopRx(ctx)) {
    if (cur == nullptr) {
      cur = ctx->ring_ready ? ctx->ring.AcquireWriteChunk() : nullptr;
      if (cur == nullptr) {
        if (DrainAndDropSocket(ctx) <= 0) {
          break;
        }
        continue;
      }
    }

    const ssize_t n = DoRecv(ctx, cur->Data() + cur->len, cur->Remaining(), 0);
    if (n > 0) {
      if (cur->len == 0U) {
        cur->first_rx_ms = os::NowMs();
      }
      cur->len += static_cast<uint32_t>(n);
    } else if (n == 0) {
      break;
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
      break;
    }

    const bool is_full = (cur->Remaining() == 0U);
    const bool is_timeout =
        (cur->len > 0U) &&
        TimeElapsed(os::NowMs(), cur->first_rx_ms, ctx->cfg.flush_timeout_ms);
    if (is_full || is_timeout) {
      if (ctx->ring.SubmitWriteChunk(cur) == ErrorCode::kOk) {
        cur = nullptr;
      }
    }
  }

  // Drain exit: submit partial chunk if non-empty, otherwise return empty chunk.
  if (cur != nullptr) {
    if (cur->len > 0U) {
      (void)ctx->ring.SubmitWriteChunk(cur);
    } else {
      ctx->ring.RecycleWriteChunk(cur);
    }
    cur = nullptr;
  }
}

void DiskWriteLoop(PipelineContext* ctx) noexcept {
  if (ctx == nullptr || !ctx->ring_ready) {
    return;
  }

  uint32_t unflushed_bytes = 0U;
  uint32_t last_fsync_ms = os::NowMs();
  uint32_t consecutive_err = 0U;
  bool circuit_open = false;
  uint32_t last_probe_ms = 0U;

  for (;;) {
    ElasticChunk* blk = ctx->ring.PopReadChunk(ctx->cfg.shrink_step_ms);
    if (blk == nullptr) {
      const uint32_t now = os::NowMs();
      if (unflushed_bytes > 0U &&
          TimeElapsed(now, last_fsync_ms, ctx->cfg.fsync_interval_ms)) {
        if (DoFsync(ctx) == 0) {
          unflushed_bytes = 0U;
          last_fsync_ms = now;
        }
      }
      if (ctx->ring.IsStopped()) {
        break;
      }
      continue;
    }

    const uint32_t now = os::NowMs();
    if (circuit_open && !TimeElapsed(now, last_probe_ms, ctx->cfg.write_retry_interval_ms)) {
      ctx->ring.RecycleReadChunk(blk, false);
      continue;
    }
    if (circuit_open) {
      last_probe_ms = now;
    }

    DropNotice notice{};
    const bool has_notice = ctx->ring.TakePendingDrops(&notice);
    if (has_notice) {
      char marker[128];
      const int m = std::snprintf(
          marker, sizeof(marker),
          "\n[LOG_DROPPED rx_bytes=%llu rx_pkts=%u disk_bytes=%llu disk_chunks=%u]\n",
          static_cast<unsigned long long>(notice.rx_bytes), notice.rx_pkts,
          static_cast<unsigned long long>(notice.disk_bytes), notice.disk_chunks);
      if (m > 0 && static_cast<size_t>(m) < sizeof(marker)) {
        if (!WriteAll(ctx, reinterpret_cast<const uint8_t*>(marker), static_cast<size_t>(m))) {
          ctx->ring.RestorePendingDrops(notice);
          ctx->ring.RecycleReadChunk(blk, false);
          if (++consecutive_err >= ctx->cfg.write_fail_burst_limit) {
            circuit_open = true;
            last_probe_ms = now;
          }
          continue;
        }
        unflushed_bytes += static_cast<uint32_t>(m);
      }
    }

    if (WriteAll(ctx, blk->Data(), blk->len)) {
      unflushed_bytes += blk->len;
      ctx->ring.RecycleReadChunk(blk, true);
      consecutive_err = 0U;
      circuit_open = false;

      const uint32_t post_now = os::NowMs();
      if (unflushed_bytes >= ctx->cfg.fsync_bytes_threshold ||
          TimeElapsed(post_now, last_fsync_ms, ctx->cfg.fsync_interval_ms)) {
        if (DoFsync(ctx) == 0) {
          unflushed_bytes = 0U;
          last_fsync_ms = post_now;
        }
      }
    } else {
      ctx->ring.RecycleReadChunk(blk, false);
      if (++consecutive_err >= ctx->cfg.write_fail_burst_limit) {
        circuit_open = true;
        last_probe_ms = now;
      }
    }
  }

  if (unflushed_bytes > 0U) {
    (void)DoFsync(ctx);
  }
}

}  // namespace modem_log

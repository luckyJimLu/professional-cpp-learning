#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "elastic_chunk_ring.hpp"
#include "socket_disk_pipeline.hpp"

namespace {

using modem_log::DropNotice;
using modem_log::ElasticChunk;
using modem_log::ElasticChunkRing;
using modem_log::ErrorCode;
using modem_log::PipelineConfig;
using modem_log::PipelineContext;
using modem_log::RingConfig;
using modem_log::RingStats;
using modem_log::TimeElapsed;
using modem_log::sim::AdvanceMockNowMs;
using modem_log::sim::SetMockNowMs;
using modem_log::sim::SimPsramPool;
using modem_log::sim::UseRealClock;

#define CHECK_TRUE(cond)                                                          \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__, #cond); \
      std::abort();                                                               \
    }                                                                             \
  } while (false)

void TestAlignmentAndInvariant() {
  SimPsramPool pool;
  CHECK_TRUE(LOS_MemInit(&pool, 512U * 1024U) == LOS_OK);

  RingConfig cfg;
  cfg.modem_mem_pool = &pool;
  cfg.chunk_size = 16U * 1024U;
  cfg.min_chunks = 2U;
  cfg.max_chunks = 8U;
  cfg.pool_reserve_bytes = 64U * 1024U;

  ElasticChunkRing ring;
  CHECK_TRUE(ring.Init(cfg) == ErrorCode::kOk);

  RingStats stats{};
  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.allocated_chunks == 2U);
  CHECK_TRUE(stats.free_chunks == 2U);
  CHECK_TRUE(stats.inflight_chunks == 0U);

  ElasticChunk* blk = ring.AcquireWriteChunk();
  CHECK_TRUE(blk != nullptr);
  CHECK_TRUE((reinterpret_cast<uintptr_t>(blk) % 64U) == 0U);
  CHECK_TRUE((reinterpret_cast<uintptr_t>(blk->Data()) % 64U) == 0U);

  const char msg[] = "align-check\n";
  std::memcpy(blk->Data(), msg, sizeof(msg) - 1U);
  blk->len = sizeof(msg) - 1U;
  CHECK_TRUE(ring.SubmitWriteChunk(blk) == ErrorCode::kOk);

  ElasticChunk* rd = ring.PopReadChunk(0U);
  CHECK_TRUE(rd == blk);
  CHECK_TRUE(rd->len == sizeof(msg) - 1U);
  CHECK_TRUE(std::memcmp(rd->Data(), msg, sizeof(msg) - 1U) == 0);
  ring.RecycleReadChunk(rd, true);

  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.written_bytes == sizeof(msg) - 1U);
  CHECK_TRUE(stats.inflight_chunks == 0U);

  ring.Stop();
  CHECK_TRUE(ring.Deinit() == ErrorCode::kOk);
  CHECK_TRUE(pool.used_size == 0U);
  pool.Destroy();
}

void TestTimestampWrapAround() {
  CHECK_TRUE(!TimeElapsed(0xFFFFFFF0U, 0xFFFFFF00U, 500U));
  CHECK_TRUE(TimeElapsed(0x00000100U, 0xFFFFFF00U, 500U));

  SetMockNowMs(0xFFFFFF00U);
  SimPsramPool pool;
  CHECK_TRUE(LOS_MemInit(&pool, 512U * 1024U) == LOS_OK);

  RingConfig cfg;
  cfg.modem_mem_pool = &pool;
  cfg.chunk_size = 4096U;
  cfg.min_chunks = 1U;
  cfg.max_chunks = 4U;
  cfg.pool_reserve_bytes = 32U * 1024U;
  cfg.shrink_hold_ms = 5000U;
  cfg.shrink_step_ms = 1000U;

  ElasticChunkRing ring;
  CHECK_TRUE(ring.Init(cfg) == ErrorCode::kOk);

  AdvanceMockNowMs(128U);  // now = 0xFFFFFF80
  ElasticChunk* c1 = ring.AcquireWriteChunk();
  ElasticChunk* c2 = ring.AcquireWriteChunk();
  CHECK_TRUE(c1 != nullptr && c2 != nullptr);

  RingStats stats{};
  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.allocated_chunks == 2U);

  ring.RecycleWriteChunk(c1);
  ring.RecycleWriteChunk(c2);

  // Advance across 32-bit wrap-around: 0xFFFFFF80 + 5008ms = 0x00001310
  AdvanceMockNowMs(5008U);
  CHECK_TRUE(ring.PopReadChunk(5U) == nullptr);

  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.allocated_chunks == 1U);
  CHECK_TRUE(stats.scale_down_count == 1U);

  ring.Stop();
  CHECK_TRUE(ring.Deinit() == ErrorCode::kOk);
  pool.Destroy();
  UseRealClock();
}

void TestZeroChunkBootDegradationAndSelfHeal() {
  SetMockNowMs(1000U);
  SimPsramPool pool;
  // Pool size equals reserve -> 0 chunks can be allocated at boot.
  CHECK_TRUE(LOS_MemInit(&pool, 64U * 1024U) == LOS_OK);

  RingConfig cfg;
  cfg.modem_mem_pool = &pool;
  cfg.chunk_size = 8192U;
  cfg.min_chunks = 4U;
  cfg.max_chunks = 8U;
  cfg.pool_reserve_bytes = 64U * 1024U;
  cfg.alloc_cooldown_ms = 200U;

  ElasticChunkRing ring;
  CHECK_TRUE(ring.Init(cfg) == ErrorCode::kOk);

  RingStats stats{};
  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.allocated_chunks == 0U);

  // Degraded to 0 chunks: non-blocking acquire returns nullptr, rx drains safely.
  CHECK_TRUE(ring.AcquireWriteChunk() == nullptr);
  ring.RecordDroppedRx(2048U, 2U);

  // Free PSRAM becomes available; wait past 200ms cooldown and self-heal to 1 chunk.
  pool.SetTotalBytes(256U * 1024U);
  AdvanceMockNowMs(250U);

  ElasticChunk* blk = ring.AcquireWriteChunk();
  CHECK_TRUE(blk != nullptr);
  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.allocated_chunks == 1U);

  DropNotice notice{};
  CHECK_TRUE(ring.TakePendingDrops(&notice));
  CHECK_TRUE(notice.rx_bytes == 2048U);
  CHECK_TRUE(notice.rx_pkts == 2U);

  ring.RecycleWriteChunk(blk);
  ring.Stop();
  CHECK_TRUE(ring.Deinit() == ErrorCode::kOk);
  pool.Destroy();
  UseRealClock();
}

void TestBurstScaleUpAndPureIdleShrink() {
  for (uint16_t min_c : {uint16_t{1U}, uint16_t{4U}}) {
    SetMockNowMs(10000U);
    SimPsramPool pool;
    CHECK_TRUE(LOS_MemInit(&pool, 512U * 1024U) == LOS_OK);

    RingConfig cfg;
    cfg.modem_mem_pool = &pool;
    cfg.chunk_size = 4096U;
    cfg.min_chunks = min_c;
    cfg.max_chunks = 8U;
    cfg.pool_reserve_bytes = 32U * 1024U;
    cfg.shrink_hold_ms = 5000U;
    cfg.shrink_step_ms = 1000U;

    ElasticChunkRing ring;
    CHECK_TRUE(ring.Init(cfg) == ErrorCode::kOk);

    // Hold 1st chunk while submitting 7 more so all 8 chunks exist simultaneously.
    ElasticChunk* first = ring.AcquireWriteChunk();
    CHECK_TRUE(first != nullptr);
    for (int i = 0; i < 7; ++i) {
      ElasticChunk* c = ring.AcquireWriteChunk();
      CHECK_TRUE(c != nullptr);
      c->Data()[0] = static_cast<uint8_t>('A' + i);
      c->len = 1U;
      CHECK_TRUE(ring.SubmitWriteChunk(c) == ErrorCode::kOk);
    }
    ring.RecycleWriteChunk(first);

    RingStats stats{};
    CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
    CHECK_TRUE(stats.allocated_chunks == 8U);
    CHECK_TRUE(stats.peak_chunks == 8U);

    // Drain all ready chunks.
    for (;;) {
      ElasticChunk* r = ring.PopReadChunk(0U);
      if (r == nullptr) {
        break;
      }
      ring.RecycleReadChunk(r, true);
    }

    // Even if SocketRxLoop holds 1 empty chunk while idle, min_chunks=1 has zero dead-zone!
    ElasticChunk* held_idle = ring.AcquireWriteChunk();
    CHECK_TRUE(held_idle != nullptr);

    // At +4000ms (< 5000ms hold): no shrink yet.
    AdvanceMockNowMs(4000U);
    CHECK_TRUE(ring.PopReadChunk(2U) == nullptr);
    CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
    CHECK_TRUE(stats.allocated_chunks == 8U);

    // At +5000ms and every +1000ms step: smoothly drops 1 chunk per step down to min_chunks.
    AdvanceMockNowMs(1000U);
    for (uint16_t expected = 7U; expected >= min_c; --expected) {
      if (expected < 7U) {
        AdvanceMockNowMs(1000U);
      }
      CHECK_TRUE(ring.PopReadChunk(2U) == nullptr);
      CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
      CHECK_TRUE(stats.allocated_chunks == expected);
      if (expected == min_c) {
        break;
      }
    }

    ring.RecycleWriteChunk(held_idle);
    ring.Stop();
    CHECK_TRUE(ring.Deinit() == ErrorCode::kOk);
    pool.Destroy();
  }
  UseRealClock();
}

void TestOomHeapWalkCooldown() {
  SetMockNowMs(20000U);
  SimPsramPool pool;
  CHECK_TRUE(LOS_MemInit(&pool, 64U * 1024U) == LOS_OK);

  RingConfig cfg;
  cfg.modem_mem_pool = &pool;
  cfg.chunk_size = 8192U;
  cfg.min_chunks = 1U;
  cfg.max_chunks = 4U;
  cfg.pool_reserve_bytes = 64U * 1024U;
  cfg.alloc_cooldown_ms = 200U;

  ElasticChunkRing ring;
  CHECK_TRUE(ring.Init(cfg) == ErrorCode::kOk);

  const uint32_t base_queries = pool.InfoQueryCount();
  for (int i = 0; i < 1000; ++i) {
    CHECK_TRUE(ring.AcquireWriteChunk() == nullptr);
    if ((i % 100) == 0) {
      AdvanceMockNowMs(10U);  // Total elapsed: 100ms < 200ms cooldown
    }
  }
  const uint32_t queries_during_storm = pool.InfoQueryCount() - base_queries;
  CHECK_TRUE(queries_during_storm == 1U);

  // Past 200ms cooldown, exactly 1 more query is permitted.
  AdvanceMockNowMs(150U);
  CHECK_TRUE(ring.AcquireWriteChunk() == nullptr);
  CHECK_TRUE((pool.InfoQueryCount() - base_queries) == 2U);

  ring.Stop();
  CHECK_TRUE(ring.Deinit() == ErrorCode::kOk);
  pool.Destroy();
  UseRealClock();
}

void TestFragmentedPoolIntercept() {
  SimPsramPool pool;
  CHECK_TRUE(LOS_MemInit(&pool, 512U * 1024U) == LOS_OK);
  // 512 KB total free, but largest contiguous block is only 8 KB (< 16 KB chunk).
  pool.SetForcedMaxFreeNode(8192U);

  RingConfig cfg;
  cfg.modem_mem_pool = &pool;
  cfg.chunk_size = 16U * 1024U;
  cfg.min_chunks = 2U;
  cfg.max_chunks = 8U;
  cfg.pool_reserve_bytes = 64U * 1024U;

  ElasticChunkRing ring;
  CHECK_TRUE(ring.Init(cfg) == ErrorCode::kOk);
  CHECK_TRUE(ring.AcquireWriteChunk() == nullptr);

  RingStats stats{};
  CHECK_TRUE(ring.GetStats(&stats) == ErrorCode::kOk);
  CHECK_TRUE(stats.allocated_chunks == 0U);
  CHECK_TRUE(stats.alloc_fail_count >= 1U);
  CHECK_TRUE(pool.alloc_count == 0U);

  ring.Stop();
  CHECK_TRUE(ring.Deinit() == ErrorCode::kOk);
  pool.Destroy();
}

struct MockDiskState {
  pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
  std::string written;
  bool fail_writes = false;
  uint32_t write_calls = 0U;
  uint32_t fsync_calls = 0U;
  size_t max_write_step = 500U;

  size_t WrittenSize() noexcept {
    pthread_mutex_lock(&mtx);
    const size_t sz = written.size();
    pthread_mutex_unlock(&mtx);
    return sz;
  }
  void SetFailWrites(bool v) noexcept {
    pthread_mutex_lock(&mtx);
    fail_writes = v;
    pthread_mutex_unlock(&mtx);
  }
  uint32_t WriteCalls() noexcept {
    pthread_mutex_lock(&mtx);
    const uint32_t c = write_calls;
    pthread_mutex_unlock(&mtx);
    return c;
  }
};

ssize_t MockWriteFn(int /*fd*/, const void* buf, size_t len, void* user_ctx) {
  auto* st = static_cast<MockDiskState*>(user_ctx);
  pthread_mutex_lock(&st->mtx);
  ++st->write_calls;
  if (st->fail_writes) {
    pthread_mutex_unlock(&st->mtx);
    errno = ENOSPC;
    return -1;
  }
  const size_t n = (len > st->max_write_step) ? st->max_write_step : len;
  st->written.append(static_cast<const char*>(buf), n);
  pthread_mutex_unlock(&st->mtx);
  return static_cast<ssize_t>(n);
}

int MockFsyncFn(int /*fd*/, void* user_ctx) {
  auto* st = static_cast<MockDiskState*>(user_ctx);
  pthread_mutex_lock(&st->mtx);
  ++st->fsync_calls;
  pthread_mutex_unlock(&st->mtx);
  return 0;
}

void* DiskWorkerEntry(void* arg) {
  modem_log::DiskWriteLoop(static_cast<PipelineContext*>(arg));
  return nullptr;
}

void TestShortWriteAndCircuitBreaker() {
  SetMockNowMs(50000U);
  SimPsramPool pool;
  CHECK_TRUE(LOS_MemInit(&pool, 256U * 1024U) == LOS_OK);

  PipelineContext ctx;
  RingConfig rcfg;
  rcfg.modem_mem_pool = &pool;
  rcfg.chunk_size = 4096U;
  rcfg.min_chunks = 2U;
  rcfg.max_chunks = 4U;
  rcfg.pool_reserve_bytes = 32U * 1024U;
  CHECK_TRUE(ctx.ring.Init(rcfg) == ErrorCode::kOk);
  ctx.ring_ready = true;
  ctx.cfg.shrink_step_ms = 10U;
  ctx.cfg.write_fail_burst_limit = 3U;
  ctx.cfg.write_retry_interval_ms = 5000U;
  ctx.cfg.fsync_bytes_threshold = 4096U;

  MockDiskState disk;
  ctx.io.write_fn = &MockWriteFn;
  ctx.io.fsync_fn = &MockFsyncFn;
  ctx.io.user_ctx = &disk;

  // 1) Short-write full recovery of 4096 bytes.
  {
    ElasticChunk* c = ctx.ring.AcquireWriteChunk();
    CHECK_TRUE(c != nullptr);
    std::memset(c->Data(), 'X', 4096U);
    c->len = 4096U;
    CHECK_TRUE(ctx.ring.SubmitWriteChunk(c) == ErrorCode::kOk);
  }

  // 2) Inject ENOSPC for 5 chunks -> 3 failures open circuit, next 2 skip write().
  pthread_t disk_tid{};
  CHECK_TRUE(pthread_create(&disk_tid, nullptr, &DiskWorkerEntry, &ctx) == 0);

  // Wait for first chunk to succeed.
  while (disk.WrittenSize() < 4096U) {
    usleep(1000U);
  }
  CHECK_TRUE(disk.WriteCalls() >= 9U);  // 4096 / 500 = 9 short writes

  disk.SetFailWrites(true);
  const uint32_t calls_before_oom = disk.WriteCalls();
  for (int i = 0; i < 5; ++i) {
    ElasticChunk* c = ctx.ring.AcquireWriteChunk();
    CHECK_TRUE(c != nullptr);
    std::memset(c->Data(), 'Y', 100U);
    c->len = 100U;
    CHECK_TRUE(ctx.ring.SubmitWriteChunk(c) == ErrorCode::kOk);
    usleep(3000U);
  }
  // Wait for disk thread to drain all 5 failing chunks.
  RingStats st{};
  for (int retry = 0; retry < 50; ++retry) {
    CHECK_TRUE(ctx.ring.GetStats(&st) == ErrorCode::kOk);
    if (st.dropped_chunks == 5U) {
      break;
    }
    usleep(2000U);
  }
  CHECK_TRUE(st.dropped_chunks == 5U);
  CHECK_TRUE((disk.WriteCalls() - calls_before_oom) == 3U);  // Last 2 skipped by breaker!

  // Advance past retry interval & restore disk -> next chunk emits LOG_DROPPED + payload.
  disk.SetFailWrites(false);
  AdvanceMockNowMs(5500U);
  {
    ElasticChunk* c = ctx.ring.AcquireWriteChunk();
    CHECK_TRUE(c != nullptr);
    const char ok_msg[] = "DISK_RECOVERED\n";
    std::memcpy(c->Data(), ok_msg, sizeof(ok_msg) - 1U);
    c->len = sizeof(ok_msg) - 1U;
    CHECK_TRUE(ctx.ring.SubmitWriteChunk(c) == ErrorCode::kOk);
  }

  ctx.ring.Stop();
  pthread_join(disk_tid, nullptr);

  CHECK_TRUE(disk.written.find("[LOG_DROPPED rx_bytes=0 rx_pkts=0 disk_bytes=500 disk_chunks=5]") !=
             std::string::npos);
  CHECK_TRUE(disk.written.find("DISK_RECOVERED\n") != std::string::npos);
  CHECK_TRUE(ctx.ring.Deinit() == ErrorCode::kOk);
  pool.Destroy();
  UseRealClock();
}

void* RxWorkerEntry(void* arg) {
  modem_log::SocketRxLoop(static_cast<PipelineContext*>(arg));
  return nullptr;
}

void TestTwoThreadSocketPairSpsc() {
  UseRealClock();
  SimPsramPool pool;
  // Tight pool (160 KB, reserve 96 KB -> ~64 KB usable -> up to ~15 chunks of 4 KB).
  CHECK_TRUE(LOS_MemInit(&pool, 160U * 1024U) == LOS_OK);

  int sv[2] = {-1, -1};
  CHECK_TRUE(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);

  struct timeval tv {};
  tv.tv_sec = 0;
  tv.tv_usec = 50000;  // 50 ms SO_RCVTIMEO for responsive test flush
  CHECK_TRUE(setsockopt(sv[1], SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == 0);

  char path_tpl[] = "/tmp/ohos_elastic_ring_XXXXXX";
  const int file_fd = mkstemp(path_tpl);
  CHECK_TRUE(file_fd >= 0);

  PipelineContext ctx;
  RingConfig rcfg;
  rcfg.modem_mem_pool = &pool;
  rcfg.chunk_size = 4096U;
  rcfg.min_chunks = 2U;
  rcfg.max_chunks = 16U;
  rcfg.pool_reserve_bytes = 96U * 1024U;
  rcfg.shrink_hold_ms = 5000U;
  rcfg.shrink_step_ms = 1000U;
  rcfg.alloc_cooldown_ms = 50U;
  CHECK_TRUE(ctx.ring.Init(rcfg) == ErrorCode::kOk);

  ctx.ring_ready = true;
  ctx.sock_fd = sv[1];
  ctx.file_fd = file_fd;
  ctx.cfg.flush_timeout_ms = 50U;
  ctx.cfg.shrink_step_ms = 100U;
  ctx.cfg.fsync_bytes_threshold = 64U * 1024U;

  pthread_t rx_tid{};
  pthread_t wr_tid{};
  CHECK_TRUE(pthread_create(&wr_tid, nullptr, &DiskWorkerEntry, &ctx) == 0);
  CHECK_TRUE(pthread_create(&rx_tid, nullptr, &RxWorkerEntry, &ctx) == 0);

  // Stream ~600 KB of text logs over socketpair.
  char line[128];
  constexpr uint32_t kTotalLines = 10000U;
  for (uint32_t i = 0U; i < kTotalLines; ++i) {
    const int n = std::snprintf(line, sizeof(line),
                                "LINE %06u: modem_tx_rx_payload_0123456789abcdef\n", i);
    CHECK_TRUE(n > 0);
    size_t off = 0U;
    const size_t total = static_cast<size_t>(n);
    while (off < total) {
      const ssize_t w = ::send(sv[0], line + off, total - off, 0);
      if (w > 0) {
        off += static_cast<size_t>(w);
      }
    }
  }
  // Close sender side to trigger graceful Drain exit on SocketRxLoop.
  ::close(sv[0]);
  pthread_join(rx_tid, nullptr);

  // Signal DiskWriteLoop to drain remaining ready chunks and exit.
  ctx.ring.Stop();
  pthread_join(wr_tid, nullptr);

  RingStats st{};
  CHECK_TRUE(ctx.ring.GetStats(&st) == ErrorCode::kOk);
  CHECK_TRUE(st.written_bytes > 0U);
  CHECK_TRUE(st.scale_up_count > 0U);
  CHECK_TRUE(st.inflight_chunks == 0U);

  // Read back persisted file to verify content & drop consistency.
  CHECK_TRUE(::lseek(file_fd, 0, SEEK_SET) == 0);
  std::string disk_content;
  char rbuf[4096];
  for (;;) {
    const ssize_t r = ::read(file_fd, rbuf, sizeof(rbuf));
    if (r > 0) {
      disk_content.append(rbuf, static_cast<size_t>(r));
    } else {
      break;
    }
  }
  CHECK_TRUE(disk_content.find("LINE 000000:") != std::string::npos);
  if (st.dropped_rx_bytes > 0U) {
    CHECK_TRUE(disk_content.find("[LOG_DROPPED rx_bytes=") != std::string::npos);
  } else {
    CHECK_TRUE(disk_content.find("LINE 009999:") != std::string::npos);
  }

  ::close(sv[1]);
  ::close(file_fd);
  ::unlink(path_tpl);
  CHECK_TRUE(ctx.ring.Deinit() == ErrorCode::kOk);
  CHECK_TRUE(pool.used_size == 0U);
  pool.Destroy();
}

}  // namespace

int main() {
  TestAlignmentAndInvariant();
  std::printf("[PASS] Case 1: 64B alignment & SPSC conservation invariant\n");

  TestTimestampWrapAround();
  std::printf("[PASS] Case 2: 32-bit timestamp wrap-around\n");

  TestZeroChunkBootDegradationAndSelfHeal();
  std::printf("[PASS] Case 3: 0-chunk boot degradation & self-healing\n");

  TestBurstScaleUpAndPureIdleShrink();
  std::printf("[PASS] Case 4: Burst fast scale-up & pure-idle shrink (no dead zone)\n");

  TestOomHeapWalkCooldown();
  std::printf("[PASS] Case 5: OOM heap-walk cooldown protection\n");

  TestFragmentedPoolIntercept();
  std::printf("[PASS] Case 6: Fragmented PSRAM pool interception\n");

  TestShortWriteAndCircuitBreaker();
  std::printf("[PASS] Case 7: Short-write recovery & ENOSPC circuit breaker\n");

  TestTwoThreadSocketPairSpsc();
  std::printf("[PASS] Case 8: Real 2-thread socketpair SPSC pipeline & Drain shutdown\n");

  return 0;
}

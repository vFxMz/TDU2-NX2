// Switch 2 homebrew: a fault cannot be resumed from. The handler leaves the
// registers and the call chain in crash.txt, as offsets into the program, for
// addr2line on the ELF of the same build.
#include <pthread.h>
#include <switch.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <sys/time.h>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>

extern "C" {
alignas(16) u8 __nx_exception_stack[0x4000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);

void __libnx_exception_handler(ThreadExceptionDump* dump) {
  FILE* file = std::fopen("/switch/TDU2-NX2/crash.txt", "w");
  if (!file) return;
  // Offsets are from this function: its address in the ELF plus an offset is the
  // address to give addr2line.
  const u64 base = reinterpret_cast<u64>(&__libnx_exception_handler);
  std::fprintf(file, "error 0x%x anchor 0x%llx\n", dump->error_desc,
               static_cast<unsigned long long>(base));
  std::fprintf(file, "pc 0x%llx (+0x%llx)\n", static_cast<unsigned long long>(dump->pc.x),
               static_cast<unsigned long long>(dump->pc.x - base));
  std::fprintf(file, "lr 0x%llx (+0x%llx)\n", static_cast<unsigned long long>(dump->lr.x),
               static_cast<unsigned long long>(dump->lr.x - base));
  std::fprintf(file, "far 0x%llx\nsp 0x%llx\n", static_cast<unsigned long long>(dump->far.x),
               static_cast<unsigned long long>(dump->sp.x));
  for (int i = 0; i < 29; ++i) {
    std::fprintf(file, "x%d 0x%llx\n", i, static_cast<unsigned long long>(dump->cpu_gprs[i].x));
  }
  std::fflush(file);
  const u64* frame = reinterpret_cast<const u64*>(dump->fp.x);
  for (int i = 0; i < 32 && frame && !(reinterpret_cast<u64>(frame) & 7); ++i) {
    MemoryInfo info;
    u32 page;
    if (R_FAILED(svcQueryMemory(&info, &page, reinterpret_cast<u64>(frame))) ||
        !(info.perm & Perm_R)) {
      break;
    }
    std::fprintf(file, "frame +0x%llx\n", static_cast<unsigned long long>(frame[1] - base));
    frame = reinterpret_cast<const u64*>(frame[0]);
  }
  std::fclose(file);
}

// An exit the program did not mean to take (abort, exit, a fatal from libnx) is
// no fault: the exception handler never sees it. link_arm.py wraps the three, and
// the callers go to crash.txt like a fault's.
#ifdef TDU2_PGO_GEN
#include <sys/stat.h>
// The recording build: libgcov's counts go to /switch/TDU2-NX2/pgo every few minutes and at exit
// (the HOME button kills the program without one).
extern "C" {
void __gcov_dump();
void __gcov_reset();
FILE* __real_fopen(const char* path, const char* mode);
// The names carry the build machine's backslash, which the SD card does not take.
FILE* __wrap_fopen(const char* path, const char* mode) {
  if (!__builtin_strstr(path, ".gcda")) return __real_fopen(path, mode);
  char fixed[FS_MAX_PATH];
  std::snprintf(fixed, sizeof(fixed), "%s", path);
  for (char* c = fixed; *c; ++c)
    if (*c == '\\') *c = '/';
  return __real_fopen(fixed, mode);
}
}
static void SaveProfile(const char* why) {
  static Mutex mutex;
  static int saves;
  mutexLock(&mutex);
  mkdir("/switch/TDU2-NX2/pgo", 0777);
  const u64 start = armGetSystemTick();
  __gcov_dump();
  __gcov_reset();
  if (std::FILE* log = std::fopen("/switch/TDU2-NX2/pgo.txt", "a")) {
    std::fprintf(log, "save %d (%s), %.1f s\n", ++saves, why,
                 armTicksToNs(armGetSystemTick() - start) / 1e9);
    std::fclose(log);
  }
  mutexUnlock(&mutex);
}
static void ProfileSaver(void*) {
  for (;;) {
    svcSleepThread(150'000'000'000ull);
    SaveProfile("timer");
  }
}
#endif

static void WriteExit(const char* what, unsigned long long value) {
  FILE* file = std::fopen("/switch/TDU2-NX2/crash.txt", "a");
  if (!file) return;
  const u64 base = reinterpret_cast<u64>(&__libnx_exception_handler);
  std::fprintf(file, "%s 0x%llx anchor 0x%llx\n", what, value, static_cast<unsigned long long>(base));
  const u64* frame = static_cast<const u64*>(__builtin_frame_address(0));
  for (int i = 0; i < 32 && frame && !(reinterpret_cast<u64>(frame) & 7); ++i) {
    MemoryInfo info;
    u32 page;
    if (R_FAILED(svcQueryMemory(&info, &page, reinterpret_cast<u64>(frame))) ||
        !(info.perm & Perm_R)) {
      break;
    }
    std::fprintf(file, "frame +0x%llx\n", static_cast<unsigned long long>(frame[1] - base));
    frame = reinterpret_cast<const u64*>(frame[0]);
  }
  std::fclose(file);
}

[[noreturn]] void __real_exit(int);
[[noreturn]] void __wrap_exit(int code) {
  WriteExit("exit", static_cast<unsigned>(code));
#ifdef TDU2_PGO_GEN
  SaveProfile("exit");
#endif
  __real_exit(code);
}
[[noreturn]] void __real_abort();
[[noreturn]] void __wrap_abort() {
  WriteExit("abort", 0);
  __real_abort();
}
[[noreturn]] void __real_diagAbortWithResult(Result);
[[noreturn]] void __wrap_diagAbortWithResult(Result result) {
  WriteExit("libnx fatal", result);
  __real_diagAbortWithResult(result);
}

Result __real_threadCreate(Thread*, ThreadFunc, void*, void*, size_t, int, int);
}

// Sampling profiler: every 2 ms the busiest threads are stopped for a moment and their program
// counter is noted. Every 10 s the counts go to profile.txt, to be named with addr2line on the
// ELF of the same build. Off unless env.txt has TDU2_SAMPLER=1.
unsigned long long g_sampler_writes;

namespace sampler {

constexpr int kMaxThreads = 256;
constexpr int kTop = 5;
constexpr int kSamples = 5000;  // per thread and window

Handle g_handles[kMaxThreads];
u64 g_ticks[kMaxThreads];
u32 g_count;
u64 g_pc[kTop][kSamples];
u64 g_lr[kTop][kSamples];

void Add(Handle handle) {
  const u32 i = __atomic_fetch_add(&g_count, 1, __ATOMIC_RELAXED);
  if (i < kMaxThreads) __atomic_store_n(&g_handles[i], handle, __ATOMIC_RELEASE);
}

void WriteCounts(FILE* file, const char* kind, u64* values, int n) {
  std::sort(values, values + n);
  for (int i = 0, j = 0; i < n; i = j) {
    while (j < n && values[j] == values[i]) ++j;
    std::fprintf(file, "%s %llx %d\n", kind, static_cast<unsigned long long>(values[i]), j - i);
  }
}

void Loop(void*) {
  svcSleepThread(5'000'000'000LL);
  const char* setting = std::getenv("TDU2_SAMPLER");
  if (!setting || setting[0] == '0') return;
  FILE* file = std::fopen("/switch/TDU2-NX2/profile.txt", "w");
  if (!file) return;
  std::fprintf(file, "anchor %llx\n",
               static_cast<unsigned long long>(reinterpret_cast<u64>(&__libnx_exception_handler)));
  const u64 start = armGetSystemTick();
  u64 last = start;
  for (;;) {
    // The busiest threads since the last window.
    const u64 now = armGetSystemTick();
    const double elapsed = double(now - last);
    last = now;
    Handle top[kTop] = {};
    double share[kTop] = {};
    const u32 count = std::min<u32>(__atomic_load_n(&g_count, __ATOMIC_ACQUIRE), kMaxThreads);
    for (u32 i = 0; i < count; ++i) {
      const Handle handle = __atomic_load_n(&g_handles[i], __ATOMIC_ACQUIRE);
      u64 ticks = 0;
      if (!handle || R_FAILED(svcGetInfo(&ticks, InfoType_ThreadTickCount, handle, UINT64_MAX))) {
        continue;
      }
      double used = ticks > g_ticks[i] ? 100.0 * double(ticks - g_ticks[i]) / elapsed : 0;
      g_ticks[i] = ticks;
      Handle candidate = handle;
      for (int k = 0; k < kTop; ++k) {
        if (used > share[k]) {
          std::swap(used, share[k]);
          std::swap(candidate, top[k]);
        }
      }
    }
    int taken[kTop] = {};
    for (int s = 0; s < kSamples; ++s) {
      svcSleepThread(2'000'000);
      for (int k = 0; k < kTop; ++k) {
        if (!top[k] || share[k] < 5) continue;
        // Nothing may lock or allocate while the thread is stopped: it may hold that lock.
        if (R_FAILED(svcSetThreadActivity(top[k], ThreadActivity_Paused))) continue;
        ThreadContext context;
        const Result got = svcGetThreadContext3(&context, top[k]);
        svcSetThreadActivity(top[k], ThreadActivity_Runnable);
        if (R_SUCCEEDED(got)) {
          g_pc[k][taken[k]] = context.pc.x;
          g_lr[k][taken[k]] = context.lr;
          ++taken[k];
        }
      }
    }
    std::fprintf(file, "window %llu\n",
                 static_cast<unsigned long long>(armTicksToNs(armGetSystemTick() - start) / 1000000000));
    for (int k = 0; k < kTop; ++k) {
      if (!taken[k]) continue;
      std::fprintf(file, "thread %x share %.0f samples %d\n", top[k], share[k], taken[k]);
      WriteCounts(file, "pc", g_pc[k], taken[k]);
      WriteCounts(file, "lr", g_lr[k], taken[k]);
    }
    std::fflush(file);
    __atomic_fetch_add(&g_sampler_writes, 1ull, __ATOMIC_RELAXED);
  }
}

}  // namespace sampler

// Stutter log: every frame longer than TDU2_STUTTER_MS (env.txt; off by default) gets a
// line in stutter.txt with what happened during it. Lines are written every 5 s by their own thread.
extern "C" void tdu2_thread_ticks(void (*)(const char*, unsigned, unsigned long long, void*), void*);
extern "C" ssize_t __real_pread(int, void*, size_t, off_t);
namespace stutter {
u64 g_reads, g_read_bytes, g_read_ticks, g_read_max, g_textures, g_texture_ns;
// Time the renderer spent blocked since the last frame: GPU fences, acquire, present.
u64 g_wait_ns[3];
// The longest fence wait of the frame: who asked (source line), how many submissions it waited
// for and how many were in flight. And the longest GPU time of the frames finished meanwhile.
u64 g_fence_longest, g_fence_site, g_fence_awaited, g_fence_in_flight, g_gpu_ns;
Mutex g_mutex;
std::string g_text;
struct Frame {
  std::unordered_map<unsigned, u64> before;
  std::vector<std::pair<u64, std::string>> used;
};
u64 Take(u64& value) { return __atomic_exchange_n(&value, 0, __ATOMIC_RELAXED); }
void Visit(const char* name, unsigned handle, unsigned long long ticks, void* context) {
  Frame& frame = *static_cast<Frame*>(context);
  u64& before = frame.before[handle];
  if (before && ticks > before) frame.used.emplace_back(ticks - before, name);
  before = ticks;
}
void WallTime(char (&out)[16]) {
  timeval wall;
  gettimeofday(&wall, nullptr);
  const time_t seconds = wall.tv_sec;
  tm local;
  localtime_r(&seconds, &local);
  std::snprintf(out, sizeof(out), "%02d:%02d:%02d.%03d", local.tm_hour % 100, local.tm_min % 100,
                local.tm_sec % 100, static_cast<int>(wall.tv_usec / 1000) % 1000);
}
void Writer(void*) {
  std::string note;  // the previous write, told in the next one
  for (;;) {
    svcSleepThread(5'000'000'000LL);
    std::string text;
    mutexLock(&g_mutex);
    text.swap(g_text);
    mutexUnlock(&g_mutex);
    if (text.empty()) continue;
    text.insert(0, note);
    char at[16];
    WallTime(at);
    const u64 start = armGetSystemTick();
    if (std::FILE* file = std::fopen("/switch/TDU2-NX2/stutter.txt", "a")) {
      std::fwrite(text.data(), 1, text.size(), file);
      std::fclose(file);
    }
    char line[96];
    std::snprintf(line, sizeof(line), "%s writer %zu bytes %.1f ms\n", at, text.size(),
                  armTicksToNs(armGetSystemTick() - start) / 1e6);
    note = line;
  }
}
}  // namespace stutter

extern "C" void tdu2_stutter_wait(int kind, unsigned long long ns) {
  __atomic_fetch_add(&stutter::g_wait_ns[kind], ns, __ATOMIC_RELAXED);
}

// Both come from the GPU thread only.
extern "C" void tdu2_stutter_fence(int site, unsigned long long ns, unsigned awaited,
                                   unsigned in_flight) {
  using namespace stutter;
  tdu2_stutter_wait(0, ns);
  if (ns > g_fence_longest) {
    g_fence_longest = ns;
    g_fence_site = site;
    g_fence_awaited = awaited;
    g_fence_in_flight = in_flight;
  }
}
extern "C" void tdu2_stutter_gpu(unsigned long long ns) {
  if (ns > stutter::g_gpu_ns) stutter::g_gpu_ns = ns;
}

extern "C" ssize_t __wrap_pread(int file, void* buffer, size_t size, off_t offset) {
  const u64 start = armGetSystemTick();
  const ssize_t got = __real_pread(file, buffer, size, offset);
  const u64 ticks = armGetSystemTick() - start;
  __atomic_fetch_add(&stutter::g_reads, 1, __ATOMIC_RELAXED);
  __atomic_fetch_add(&stutter::g_read_bytes, got > 0 ? got : 0, __ATOMIC_RELAXED);
  __atomic_fetch_add(&stutter::g_read_ticks, ticks, __ATOMIC_RELAXED);
  if (ticks > __atomic_load_n(&stutter::g_read_max, __ATOMIC_RELAXED)) {
    __atomic_store_n(&stutter::g_read_max, ticks, __ATOMIC_RELAXED);
  }
  return got;
}
extern "C" void tdu2_stutter_texture(unsigned long long ns) {
  __atomic_fetch_add(&stutter::g_textures, 1, __ATOMIC_RELAXED);
  __atomic_fetch_add(&stutter::g_texture_ns, ns, __ATOMIC_RELAXED);
}
// Called once a frame, by the thread that presents.
extern "C" void tdu2_stutter_frame() {
  using namespace stutter;
  static const double threshold = [] {
    const char* value = std::getenv("TDU2_STUTTER_MS");
    return value ? std::atof(value) : 0.0;
  }();
  if (threshold <= 0) return;
  static Frame frame;
  static u64 last, number;
  const u64 now = armGetSystemTick();
  const double ms = last ? armTicksToNs(now - last) / 1e6 : 0;
  last = now;
  ++number;
  frame.used.clear();
  tdu2_thread_ticks(Visit, &frame);
  const u64 reads = Take(g_reads), bytes = Take(g_read_bytes), ticks = Take(g_read_ticks),
            longest = Take(g_read_max), textures = Take(g_textures), texture_ns = Take(g_texture_ns);
  static bool started;
  if (!started) {
    started = true;
    static Thread writer;
    if (R_SUCCEEDED(__real_threadCreate(&writer, Writer, nullptr, nullptr, 0x20000, 0x2C, -2))) {
      u64 all = 0;
      if (R_SUCCEEDED(svcGetInfo(&all, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0))) {
        svcSetThreadCoreMask(writer.handle, -1, static_cast<u32>(all));
      }
      threadStart(&writer);
    }
  }
  const u64 fence = Take(g_wait_ns[0]), acquire = Take(g_wait_ns[1]), present = Take(g_wait_ns[2]);
  const u64 longest_wait = Take(g_fence_longest), site = Take(g_fence_site),
            awaited = Take(g_fence_awaited), in_flight = Take(g_fence_in_flight),
            gpu = Take(g_gpu_ns);
  // Every 150th frame is written too, to compare the slow ones with.
  const bool sample = number % 150 == 0;
  if (ms < threshold && !sample) return;
  timeval wall;
  gettimeofday(&wall, nullptr);
  const time_t seconds = wall.tv_sec;
  tm local;
  localtime_r(&seconds, &local);
  char line[448];
  std::snprintf(line, sizeof(line),
                "%02d:%02d:%02d.%03d frame %llu %.0f ms | read %llu %.2f MB %.1f ms max %.1f | "
                "textures %llu %.1f ms | wait fence %.1f acquire %.1f present %.1f ms%s |",
                local.tm_hour, local.tm_min, local.tm_sec, static_cast<int>(wall.tv_usec / 1000),
                static_cast<unsigned long long>(number), ms,
                static_cast<unsigned long long>(reads), bytes / 1048576.0, armTicksToNs(ticks) / 1e6,
                armTicksToNs(longest) / 1e6, static_cast<unsigned long long>(textures),
                texture_ns / 1e6, fence / 1e6, acquire / 1e6, present / 1e6,
                ms < threshold ? " sample" : "");
  std::string text = line;
  std::snprintf(line, sizeof(line), " gpu %.1f ms fence-site %llu %.1f ms %llu of %llu |",
                gpu / 1e6, static_cast<unsigned long long>(site), longest_wait / 1e6,
                static_cast<unsigned long long>(awaited),
                static_cast<unsigned long long>(in_flight));
  text += line;
  std::sort(frame.used.rbegin(), frame.used.rend());
  for (size_t i = 0; i < frame.used.size() && i < 7; ++i) {
    std::snprintf(line, sizeof(line), " %s=%.0f", frame.used[i].second.c_str(),
                  armTicksToNs(frame.used[i].first) / 1e6);
    text += line;
  }
  text += '\n';
  mutexLock(&g_mutex);
  if (g_text.size() < 0x40000) g_text += text;
  mutexUnlock(&g_mutex);
}

// For the overlay: CPU time of the threads made so far, and the memory the process holds.
extern "C" uint64_t tdu2_process_cpu_us() {
  static u64 last[sampler::kMaxThreads];
  u64 total = 0;
  const u32 count = std::min<u32>(__atomic_load_n(&sampler::g_count, __ATOMIC_ACQUIRE),
                                  sampler::kMaxThreads);
  for (u32 i = 0; i < count; ++i) {
    const Handle handle = __atomic_load_n(&sampler::g_handles[i], __ATOMIC_ACQUIRE);
    u64 ticks = 0;
    // A thread that has ended keeps what it had used.
    if (handle && R_SUCCEEDED(svcGetInfo(&ticks, InfoType_ThreadTickCount, handle, UINT64_MAX))) {
      last[i] = ticks;
    }
    total += last[i];
  }
  return armTicksToNs(total) / 1000;
}
extern "C" uint64_t tdu2_process_memory_bytes() {
  u64 used = 0;
  svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
  return used;
}

extern "C" {
// libnx answers ENOSYS to pthread_detach, which std::thread::detach throws on:
// the first detached thread ends the program. The thread runs on as it is; only
// its memory is not given back when it ends.
int __wrap_pthread_detach(pthread_t) {
  return 0;
}

// Threads made without a size get 128 KiB, little for the renderer's workers
// (link_arm.py wraps threadCreate).
Result __real_threadCreate(Thread*, ThreadFunc, void*, void*, size_t, int, int);
Result __wrap_threadCreate(Thread* thread, ThreadFunc entry, void* argument, void* stack,
                           size_t stack_size, int priority, int core) {
  if (!stack && stack_size < 0x100000) stack_size = 0x100000;
  const Result result =
      __real_threadCreate(thread, entry, argument, stack, stack_size, priority, core);
  if (R_SUCCEEDED(result)) {
    static Thread profiler;
    static u32 started;
    if (!__atomic_exchange_n(&started, 1, __ATOMIC_RELAXED)) {
#ifdef TDU2_PGO_GEN
      // Records counts instead of sampling.
      sampler::Add(envGetMainThreadHandle());
      if (R_SUCCEEDED(__real_threadCreate(&profiler, ProfileSaver, nullptr, nullptr, 0x100000, 0x2C, -2))) {
        u64 all = 0;
        if (R_SUCCEEDED(svcGetInfo(&all, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0))) {
          svcSetThreadCoreMask(profiler.handle, -1, static_cast<u32>(all));
        }
        threadStart(&profiler);
      }
#else
      sampler::Add(envGetMainThreadHandle());
      u64 allowed = 0;
      if (R_SUCCEEDED(__real_threadCreate(&profiler, sampler::Loop, nullptr, nullptr, 0x20000, 0x2B, -2))) {
        if (R_SUCCEEDED(svcGetInfo(&allowed, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0))) {
          svcSetThreadCoreMask(profiler.handle, -1, static_cast<u32>(allowed));
        }
        threadStart(&profiler);
      }
#endif
    }
    sampler::Add(thread->handle);
  }
  // A thread made for "the default core" stays on it, so they would all share
  // one. Let the kernel place it on any core the process owns; guest threads
  // are pinned to theirs afterwards.
  u64 cores = 0;
  if (R_SUCCEEDED(result) && core == -2 &&
      R_SUCCEEDED(svcGetInfo(&cores, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0))) {
    svcSetThreadCoreMask(thread->handle, -1, static_cast<u32>(cores));
  }
  return result;
}
}


// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdlib.h>
#include <sys/sysinfo.h>

#include <cstdint>

namespace idroid {

// The memory the guest is told the phone has: the host's, less a reserve for Android and the
// app itself. A guest that sizes its caches, its jetsam limits and its VM to the whole phone
// pushes an 8 GB phone into continuous reclaim: measured on the OPPO A72 (PDYM20, 7.7 GB) with
// iOS 27.2.1 booted, MemFree was 151 MB, 1.2 GB of swap was in use, and kswapd0 and
// shrink_slabd together held 20-28% of a core, which is time every guest process waits for.
// IDROID_GUEST_MEM_MB (bytes/1 MiB, in ikernel's own environment) overrides the result.
inline uint64_t guest_mem_total() {
  struct sysinfo si;
  uint64_t total = sysinfo(&si) == 0 ? static_cast<uint64_t>(si.totalram) * si.mem_unit : 2ull << 30;
  constexpr uint64_t kReserve = 2ull << 30;   // Android, the app and its native code
  constexpr uint64_t kFloor = 2ull << 30;     // below this a guest has no room to boot
  uint64_t mem = total > kReserve + kFloor ? total - kReserve : total;
  if (const char* mb = getenv("IDROID_GUEST_MEM_MB")) {
    long long v = atoll(mb);
    if (v > 0) mem = static_cast<uint64_t>(v) << 20;
  }
  return mem;
}

}  // namespace idroid
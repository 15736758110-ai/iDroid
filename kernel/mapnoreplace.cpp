// SPDX-License-Identifier: GPL-3.0-or-later

#include "mapnoreplace.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

// In bionic's headers since API 29; the kernels ikernel runs on may still be older
// than the flag itself, which is why the fallback below exists.
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

namespace idroid::vm {
namespace {

// True when [addr, addr + len) meets an existing mapping, or when /proc/self/maps
// cannot be read: a range that cannot be checked counts as taken.
bool range_taken(uintptr_t addr, size_t len) {
  const uintptr_t end = addr + len;
  int fd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
  if (fd < 0) return true;
  char buf[4096];
  size_t have = 0;
  bool taken = false;
  while (!taken) {
    ssize_t n = read(fd, buf + have, sizeof(buf) - have - 1);
    if (n <= 0) break;
    have += static_cast<size_t>(n);
    buf[have] = 0;
    char* line = buf;
    for (char* nl; (nl = strchr(line, '\n')) != nullptr; line = nl + 1) {
      *nl = 0;
      unsigned long long lo = 0, hi = 0;
      if (sscanf(line, "%llx-%llx", &lo, &hi) == 2 &&
          lo < static_cast<unsigned long long>(end) &&
          hi > static_cast<unsigned long long>(addr)) {
        taken = true;
        break;
      }
    }
    if (taken) break;
    have = strlen(line);  // an unfinished line waits for the next read
    memmove(buf, line, have);
    if (have >= sizeof(buf) - 1) return true;  // no line breaks: cannot tell
  }
  close(fd);
  return taken;
}

// -1 until the first call decides whether the kernel honours the flag.
int g_honours_flag = -1;

}  // namespace

void* map_noreplace(uintptr_t addr, size_t len, int prot, int flags) {
  if (len == 0) {
    errno = EINVAL;
    return MAP_FAILED;
  }
  void* want = reinterpret_cast<void*>(addr);
  if (g_honours_flag != 0) {
    void* r = mmap(want, len, prot, flags | MAP_FIXED_NOREPLACE, -1, 0);
    if (r == want) {
      g_honours_flag = 1;
      return r;
    }
    if (r != MAP_FAILED) {
      // The kernel ignored the flag and placed the mapping elsewhere. That memory is
      // ours only because of the hint, so give it back and take the checked path.
      munmap(r, len);
      g_honours_flag = 0;
    } else if (errno == EEXIST) {
      g_honours_flag = 1;
      return MAP_FAILED;
    } else {
      g_honours_flag = 0;  // EINVAL and the like: let the checked path report it
    }
  }
  if (range_taken(addr, len)) {
    errno = EEXIST;
    return MAP_FAILED;
  }
  void* r = mmap(want, len, prot, flags | MAP_FIXED, -1, 0);
  if (r != want) {
    if (r != MAP_FAILED) munmap(r, len);
    if (errno == 0) errno = EEXIST;
    return MAP_FAILED;
  }
  return r;
}

}  // namespace idroid::vm
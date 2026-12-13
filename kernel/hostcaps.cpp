// SPDX-License-Identifier: GPL-3.0-or-later

#include "hostcaps.h"

#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>

#include "log.h"

#if __has_include(<linux/seccomp.h>)
#include <linux/seccomp.h>
#define IDROID_HAVE_SECCOMP_HEADER 1
#endif
#if __has_include(<linux/membarrier.h>)
#include <linux/membarrier.h>
#define IDROID_HAVE_MEMBARRIER_HEADER 1
#endif

namespace idroid {
namespace hostcaps {
namespace {

// ENOSYS is the one errno that says the kernel has no such call. Any other error means it
// has the call and rejected these arguments, which is all a probe asks.
Answer answered(long rc) {
  if (rc >= 0) return Answer::kYes;
  return errno == ENOSYS ? Answer::kNo : Answer::kYes;
}

// PR_PAC_SET_ENABLED_KEYS: 60 on every kernel that has it, and not in every header.
constexpr int kPrPacSetEnabledKeys = 60;

Answer probe_seccomp_user_notif() {
#ifdef __NR_seccomp
#if defined(IDROID_HAVE_SECCOMP_HEADER) && defined(SECCOMP_GET_NOTIF_SIZES)
  seccomp_notif_sizes sizes{};
  return answered(syscall(__NR_seccomp, SECCOMP_GET_NOTIF_SIZES, 0, &sizes));
#else
  return Answer::kUnknown;
#endif
#else
  return Answer::kUnknown;
#endif
}

Answer probe_clone3() {
#ifdef __NR_clone3
  // A null argument block: EFAULT where the call exists, ENOSYS where it does not. Nothing
  // is created either way.
  return answered(syscall(__NR_clone3, nullptr, 0));
#else
  return Answer::kUnknown;
#endif
}

Answer probe_pidfd_getfd() {
#ifdef __NR_pidfd_getfd
  // -1 is no process and 0 is no descriptor: EBADF where the call exists.
  return answered(syscall(__NR_pidfd_getfd, -1, 0, 0));
#else
  return Answer::kUnknown;
#endif
}

Answer probe_pac_prctl() {
#if defined(__aarch64__)
  // No key is selected, so this process's key state does not change. EINVAL is what a
  // 5.13 kernel on a processor without PAuth returns as well, so it cannot tell "no such
  // prctl" from "no such keys": the only honest answer there is unknown.
  if (prctl(kPrPacSetEnabledKeys, 0, 0, 0, 0) == 0) return Answer::kYes;
  return errno == EINVAL ? Answer::kUnknown : Answer::kYes;
#else
  return Answer::kUnknown;
#endif
}

Answer probe_memfd_create() {
#ifdef __NR_memfd_create
  const long fd = syscall(__NR_memfd_create, "idroid-hostcaps", 0);
  if (fd >= 0) {
    close(static_cast<int>(fd));
    return Answer::kYes;
  }
  return errno == ENOSYS ? Answer::kNo : Answer::kYes;
#else
  return Answer::kUnknown;
#endif
}

Answer probe_userfaultfd() {
#ifdef __NR_userfaultfd
  const long fd = syscall(__NR_userfaultfd, 0);
  if (fd >= 0) {
    close(static_cast<int>(fd));
    return Answer::kYes;
  }
  // EPERM: the call is there and the kernel refuses it to this process
  // (vm.unprivileged_userfaultfd), which the boot path has to answer for itself.
  return errno == ENOSYS ? Answer::kNo : Answer::kYes;
#else
  return Answer::kUnknown;
#endif
}

Answer probe_membarrier() {
#ifdef __NR_membarrier
#if defined(IDROID_HAVE_MEMBARRIER_HEADER)
  return answered(syscall(__NR_membarrier, MEMBARRIER_CMD_QUERY, 0));
#else
  return Answer::kUnknown;
#endif
#else
  return Answer::kUnknown;
#endif
}

Answer probe_one(Cap c) {
  switch (c) {
    case kSeccompUserNotif: return probe_seccomp_user_notif();
    case kClone3: return probe_clone3();
    case kPidfdGetfd: return probe_pidfd_getfd();
    case kPacPrctl: return probe_pac_prctl();
    case kMemfdCreate: return probe_memfd_create();
    case kUserfaultfd: return probe_userfaultfd();
    case kMembarrier: return probe_membarrier();
    default: return Answer::kUnknown;
  }
}

void read_release(Report& r) {
  struct utsname u{};
  if (uname(&u) != 0) return;
  // "5.10.198-android12" and "4.14.186+" both start major.minor.
  int major = 0, minor = 0;
  if (sscanf(u.release, "%d.%d", &major, &minor) == 2) {
    r.release_major = major;
    r.release_minor = minor;
  }
}

Report& report() {
  static Report r;
  static bool done = false;
  if (!done) {
    done = true;
    read_release(r);
    for (int i = 0; i < kCount; ++i) {
      r.cap[i] = probe_one(static_cast<Cap>(i));
      if (r.cap[i] == Answer::kYes) ++r.yes;
    }
  }
  return r;
}

}  // namespace

const char* name(Cap c) {
  switch (c) {
    case kSeccompUserNotif: return "seccomp user notification";
    case kClone3: return "clone3";
    case kPidfdGetfd: return "pidfd_getfd";
    case kPacPrctl: return "PR_PAC_SET_ENABLED_KEYS";
    case kMemfdCreate: return "memfd_create";
    case kUserfaultfd: return "userfaultfd";
    case kMembarrier: return "membarrier";
    default: return "?";
  }
}

const char* describe(Answer a) {
  switch (a) {
    case Answer::kYes: return "present";
    case Answer::kNo: return "absent (ENOSYS)";
    case Answer::kUnknown: return "unknown";
  }
  return "?";
}

const Report& probe() {
  const Report& r = report();
  static bool logged = false;
  if (!logged) {
    logged = true;
    logf("hostcaps: Linux %d.%d, %d of %d interfaces present\n", r.release_major,
         r.release_minor, r.yes, static_cast<int>(kCount));
    for (int i = 0; i < kCount; ++i) {
      logf("hostcaps:   %-28s %s\n", name(static_cast<Cap>(i)),
           describe(r.cap[i]));
    }
  }
  return r;
}

Answer answer(Cap c) {
  if (c < 0 || c >= kCount) return Answer::kUnknown;
  return report().cap[c];
}

bool allYes(const Cap* caps, int n) {
  if (n <= 0) return true;
  const Report& r = report();
  for (int i = 0; i < n; ++i) {
    if (caps[i] < 0 || caps[i] >= kCount) return false;
    if (r.cap[caps[i]] != Answer::kYes) return false;
  }
  return true;
}

}  // namespace hostcaps
}  // namespace idroid

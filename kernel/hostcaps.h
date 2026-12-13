// SPDX-License-Identifier: GPL-3.0-or-later

// What the host Linux kernel answers, asked at run time instead of read off the release
// string. The guide decides from `uname` whether a device may run iOS at all (5.13, or
// 5.10 where the processor has no pointer authentication); ikernel needs the same
// knowledge to say *which* interface a boot would miss, on a kernel such as 4.14 whose
// release number alone does not say.
#pragma once

#include <cstdint>

namespace idroid {
namespace hostcaps {

// One per host interface the boot path depends on.
enum Cap : int {
  kSeccompUserNotif,  // 5.0   a guest svc is answered from user space
  kClone3,            // 5.3   a thread is started with a native stack
  kPidfdGetfd,        // 5.6   a guest descriptor is handed to another process
  kPacPrctl,          // 5.13  PR_PAC_SET_ENABLED_KEYS turns the pointer keys off
  kMemfdCreate,       // 3.17  the shared arena's backing objects
  kUserfaultfd,      // 4.11  a guest page is faulted in by the kernel
  kMembarrier,        // 4.3   threads are woken across cores without a signal
  kCount
};

enum class Answer : uint8_t {
  kYes,      // the call answered, or answered with something other than ENOSYS
  kNo,       // the kernel does not have the call at all (ENOSYS)
  kUnknown,  // the kernel refused the probe without saying whether it has the call
};

struct Report {
  int release_major = 0;
  int release_minor = 0;
  Answer cap[kCount] = {};
  int yes = 0;
};

const char* name(Cap c);
const char* describe(Answer a);

// Probes every interface once, logs one line per answer, and keeps the result.
const Report& probe();

// One interface's answer, probing on first use.
Answer answer(Cap c);

// True where every listed interface answered: what a check of the boot path's own needs
// looks like, rather than a check of the kernel's version.
bool allYes(const Cap* caps, int n);

}  // namespace hostcaps
}  // namespace idroid

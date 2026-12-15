// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstdint>

namespace idroid::vm {

/**
 * mmap at exactly `addr`, refusing to replace anything already mapped there:
 * on success returns the mapping (equal to addr), otherwise MAP_FAILED with
 * errno set (EEXIST when the range is occupied).
 *
 * MAP_FIXED_NOREPLACE arrived in Linux 4.17. Older kernels ignore the flag and
 * treat addr as a hint, so the range is checked against /proc/self/maps first
 * there and mapped with MAP_FIXED only once it is known to be free.
 *
 * `flags` is the mapping's own flags (MAP_PRIVATE|MAP_ANONYMOUS|...), without
 * MAP_FIXED or MAP_FIXED_NOREPLACE, which this adds.
 */
void* map_noreplace(uintptr_t addr, size_t len, int prot, int flags);

}  // namespace idroid::vm
/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef CONSOLE_CHUNK_H
#define CONSOLE_CHUNK_H

#include <stddef.h>
#include <stdint.h>

static inline size_t console_chunk_size(const uint8_t *bytes, size_t length,
                                        size_t limit) {
  if (length <= limit) {
    return length;
  }
  size_t end = limit;
  while (end > 0 && (bytes[end] & 0xc0) == 0x80) {
    --end;
  }
  return end ? end : limit;
}

#endif

/* Included only when building musl strnlen for m68k. On NEXTSTEP 3.3
   native memchr misses the terminator when the count exceeds INT_MAX.
   SPDX-License-Identifier: 0BSD */
#include <limits.h>
#include <string.h>

static inline void *ns33_strnlen_memchr(const void *p, int c, size_t n)
{
  const unsigned char *s = p;
  if (n <= INT_MAX) return memchr(p, c, n);
  while (n--) {
    if (*s == (unsigned char)c) return (void *)s;
    s++;
  }
  return 0;
}
#define memchr ns33_strnlen_memchr

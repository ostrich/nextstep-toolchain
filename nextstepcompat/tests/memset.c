/* Exercise both the string.h declaration and the addressable function.
   SPDX-License-Identifier: 0BSD */
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void *(*volatile fill)(void *, int, size_t) = memset;

int main(void)
{
  static const int values[] = {-5, -1, -257, INT_MIN, 0, 1, 128, 255,
                               256, 0x1234, INT_MAX};
  static const size_t lengths[] = {0, 1, 2, 3, 4, 5, 7, 8, 10, 15, 16,
                                    17, 31, 32, 63, 64, 129, 256};
  unsigned char data[280];
  unsigned call, v, off, n, checks = 0;
  size_t i;
  for (call = 0; call < 2; ++call)
    for (v = 0; v < sizeof values / sizeof *values; ++v)
      for (off = 8; off < 16; ++off)
        for (n = 0; n < sizeof lengths / sizeof *lengths; ++n) {
          size_t len = lengths[n];
          unsigned char *dst = data + off;
          int value = values[v];
          void *result;
          for (i = 0; i < sizeof data; ++i)
            data[i] = 0xa5;
          result = call ? fill(dst, value, len) : memset(dst, value, len);
          if (result != dst) {
            printf("wrong return call=%u off=%u n=%u\n", call, off, (unsigned)len);
            return 1;
          }
          for (i = 0; i < sizeof data; ++i) {
            unsigned char want = i >= off && i < off + len ?
                                 (unsigned char)value : 0xa5;
            if (data[i] != want) {
              printf("call=%u value=%d off=%u n=%u byte=%u got=%u want=%u\n",
                     call, value, off, (unsigned)len, (unsigned)i,
                     (unsigned)data[i], (unsigned)want);
              return 1;
            }
          }
          ++checks;
        }
  printf("memset PASS %u fills\n", checks);
  return 0;
}

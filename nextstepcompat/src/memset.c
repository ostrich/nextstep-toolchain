/* Normalize the fill byte before libsys replicates it across a word.
   SPDX-License-Identifier: 0BSD */
#include <stddef.h>

/* Bind explicitly to the system entry even when <string.h> redirects
   callers. Keep the same shared branch table layout for all slices. */
extern void *native_fill(void *, int, size_t) __asm__("_memset");

void *ns33_memset(void *dst, int value, size_t count)
{
  return native_fill(dst, (unsigned char)value, count);
}

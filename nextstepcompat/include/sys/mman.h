/* POSIX mappings on top of the original NeXT VM interfaces.
   SPDX-License-Identifier: 0BSD */
#ifndef NEXTSTEPCOMPAT_SYS_MMAN_H
#define NEXTSTEPCOMPAT_SYS_MMAN_H
#include <sys/types.h>
#include <stddef.h>
#include_next <sys/mman.h>
#define PROT_NONE 0
#define MS_ASYNC 0x01
#define MS_INVALIDATE 0x02
#define MS_SYNC 0x10
#define POSIX_MADV_NORMAL MADV_NORMAL
#define POSIX_MADV_RANDOM MADV_RANDOM
#define POSIX_MADV_SEQUENTIAL MADV_SEQUENTIAL
#define POSIX_MADV_WILLNEED MADV_WILLNEED
#define POSIX_MADV_DONTNEED MADV_DONTNEED
#define MAP_FAILED ((void *)-1)
#define MAP_FILE 0
#define MAP_FIXED 0x10
#define MAP_ANON 0x1000
#define MAP_ANONYMOUS MAP_ANON
#ifdef __cplusplus
extern "C" {
#endif
/* libsys mmap expects a preallocated region and returns a status code. */
void *mmap(void *, size_t, int, int, int, off_t) __asm__("_ns33_mmap");
int munmap(void *, size_t) __asm__("_ns33_munmap");
int mprotect(void *, size_t, int) __asm__("_ns33_mprotect");
int msync(void *, size_t, int) __asm__("_ns33_msync");
int posix_madvise(void *, size_t, int);
int madvise(void *, size_t, int) __asm__("_ns33_madvise");
#ifdef __cplusplus
}
#endif
#endif

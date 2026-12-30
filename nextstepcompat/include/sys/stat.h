/* POSIX FIFO constructor missing from the native library.
   SPDX-License-Identifier: 0BSD */
#ifndef NEXTSTEPCOMPAT_SYS_STAT_H
#define NEXTSTEPCOMPAT_SYS_STAT_H
#include <sys/types.h>
#include_next <sys/stat.h>
#ifndef S_ISLNK
#define S_ISLNK(mode) (((mode) & _S_IFMT) == _S_IFLNK)
#endif
#ifndef S_ISSOCK
#define S_ISSOCK(mode) (((mode) & _S_IFMT) == _S_IFSOCK)
#endif
#ifdef __cplusplus
extern "C" {
#endif
int mkdir(const char *, mode_t) __asm__("_ns33_mkdir");
int mkfifo(const char *, mode_t);
int fchmod(int, mode_t) __asm__("_ns33_fchmod");
int mknod(const char *, mode_t, dev_t) __asm__("_ns33_mknod");
#ifdef __cplusplus
}
#endif
#endif

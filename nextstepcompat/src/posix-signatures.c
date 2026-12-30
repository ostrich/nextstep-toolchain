/* Bridge narrow POSIX types to the original libsys argument widths.
   SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>
#include <errno.h>

extern int native_gethostname(char *, int) __asm__("_gethostname");
extern int native_fchown(int, int, int) __asm__("_fchown");
extern int native_fchmod(int, int) __asm__("_fchmod");
extern int native_mknod(const char *, int, int) __asm__("_mknod");

int ns33_gethostname(char *buf, size_t size)
{
  if (size > INT_MAX) { errno = EINVAL; return -1; }
  return native_gethostname(buf, (int) size);
}

int ns33_fchown(int fd, uid_t user, gid_t group)
{
  return native_fchown(fd, user, group);
}

int ns33_fchmod(int fd, mode_t mode)
{
  return native_fchmod(fd, mode);
}

int ns33_mknod(const char *path, mode_t mode, dev_t device)
{
  return native_mknod(path, mode, device);
}

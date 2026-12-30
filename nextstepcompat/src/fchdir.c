/* Optional descriptor-based cwd change on extended NeXT kernels.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <mach/mach.h>
#include <mach/host_info.h>
#include <string.h>
#include <errno.h>

extern int syscall(int, ...);

int fchdir(int fd)
{
  kernel_version_t version;
  /* Slot 13 raises SIGSYS on the original kernels. Only call it on a
     kernel advertising this exact ABI. Avoid process-wide signal handlers
     and avoid reconstructing a path from the directory descriptor. */
  if (host_kernel_version(host_self(), version) != KERN_SUCCESS) {
    errno = EIO;
    return -1;
  }
  version[sizeof version - 1] = 0;
  if (!strstr(version, "; ns(fchdir=0013):")) {
    errno = ENOSYS;
    return -1;
  }
  return syscall(13, fd);
}

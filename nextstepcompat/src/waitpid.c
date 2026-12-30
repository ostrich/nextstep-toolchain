/* Child selection for NEXTSTEP's two native wait interfaces.
   SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <syscall.h>
#include <limits.h>
#include <errno.h>

extern int syscall(int, ...);

pid_t waitpid(pid_t pid, int *status, int options)
{
  int word = 0;
  pid_t result;
  if (options & ~(WNOHANG | WUNTRACED)) {
    errno = EINVAL;
    return -1;
  }
  if (pid == 0 || pid < -1) {
    pid_t group;
    /* pid_t is int on the supported NeXT ABIs. */
    if (pid == INT_MIN) { errno = ESRCH; return -1; }
    group = pid ? -pid : getpgrp();
    if (group < 0) return -1;
    result = syscall(SYS_waitpgrp, group, &word, options);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    /* Exited children have a native 16-bit status in the first two
       bytes. A stop is a full int of the form (signal << 8) | 0x7f. */
    if (result > 0 && (word & 0xffff00ffU) != 0x7f)
      word = (unsigned)word >> 16;
#endif
  } else {
    /* Native zero selects any child. Blocking wait4 can restart even
       when the handler was installed without SA_RESTART. */
    result = wait4(pid == -1 ? 0 : pid, &word, options, 0);
  }
  /* Both native interfaces can touch the status on a zero return. */
  /* The Intel group path can return unrelated data above the two
     status bytes. Preserve the native encoding consumed by W* macros. */
  if (result > 0 && status) *status = word & 0xffff;
  return result;
}

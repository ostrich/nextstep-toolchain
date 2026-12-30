/* The SDK declares setsid but libsys lacks its entry point.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <syscall.h>
extern int syscall(int, ...);

pid_t setsid(void)
{
  return syscall(SYS_setsid);
}

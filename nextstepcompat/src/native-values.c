/* Correct two legacy return values. SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <unistd.h>
#include <signal.h>

/* HPPA can negate positive inputs, including LONG_MAX. The magnitude of
   LONG_MIN is outside the result range of ISO C labs. */
long ns33_labs(long value)
{
  return value < 0 ? (long)(0UL - (unsigned long)value) : value;
}

/* On SPARC native raise can return the delivered signal number. NeXT
   signals target the process, including when a signal is blocked. */
int ns33_raise(int signo)
{
  return kill(getpid(), signo);
}

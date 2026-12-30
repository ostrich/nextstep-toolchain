# Native child-wait investigation

NextStepCompat exports waitpid in shared minor 23 and in the static
compatibility library. The POSIX SDK already declares the function.

## Verified kernels

The optimized probes pass on NEXTSTEP 3.3 Intel, NeXT 68k, HPPA and SPARC and
Intel OPENSTEP. These are native-interface observations, not a POSIX
conformance pass.

- Native wait4 accepts positive child PIDs and returns the normal status word.
- Native setpgrp(0, getpid()) creates the child group used by the probes.
  Passing zero as the group ID is not the POSIX setpgid shorthand for its PID.
- Native selector zero means any child, rather than the caller's process group.
- Negative selectors, including -1, fail with ECHILD even with a matching live
  child. POSIX -1 must therefore be translated, not forwarded.
- With WNOHANG and no ready child, the kernel can overwrite the status argument.
  An adapter must use a private status word and copy it only on positive return.
- Both wait3 and wait4 return child status rather than EINTR despite observed
  signal delivery, with either setting of SA_RESTART. The sender sleeps between
  signal delivery and exit. These probes do not pinpoint when the kernel runs
  the handler relative to resuming the wait.

The existing POSIX signal regression separately completes 167 checks with zero
failures on the same OPENSTEP guest, including interrupted and restarted
reads. This distinguishes native wait behavior from a general signal-adapter
failure.

## Installed adapter

The POSIX profile of the SDK's syscall.h defines SYS_waitpgrp. Its arguments
are the positive group ID, a status pointer and options. The adapter uses
the SDK constant and the existing syscall entry, without hard-coded traps.

| Requested child | Native call |
| --- | --- |
| Positive PID | wait4 with that PID |
| -1 | wait4 with selector zero |
| 0 | SYS_waitpgrp with getpgrp() |
| Less than -1 | SYS_waitpgrp with the absolute group ID |

The minimum signed PID fails with ESRCH before negation. Unknown option
bits fail with EINVAL. WNOHANG and WUNTRACED are supported. WCONTINUED is
unavailable. The adapter always supplies private status storage. On a
positive result it copies just the two status bytes consumed by the SDK
macros if the caller requested status. A zero return or error leaves
the caller's status untouched.

For an exited child, SYS_waitpgrp places those bytes at the start of
its four-byte output buffer. Intel uses the low half. The three
big-endian targets use the high half. The remaining bytes can vary
even for a successful exit. For example, exit code 37 produced 0x25000000
on HPPA and SPARC and 0x25001013 on m68k. A stopped child instead
produced a full integer of the form (signal << 8) | 0x7f on all three.
The adapter preserves that stop encoding and normalizes group exits
before returning a status. The native wait4 path needs no byte shift.

## Interruption and qualification

On stock Intel OPENSTEP 4.2 a caught signal interrupts the group wait with EINTR
when SA_RESTART is clear. With SA_RESTART set the group wait resumed.
Both direct SYS_wait4 and libsys wait4 returned child status in both modes.
Blocking waits for positive PIDs and -1 inherit this limitation. The
adapter never installs a temporary process-wide signal handler, consumes
unrelated children or substitutes a sleep loop.

Use tests/build-wait-tests.py with a fresh installation and optionally
--shared. The default tests cover group isolation, both group selectors,
explicit and any-child waits, nonblocking status preservation, stop and
continue, null status, normal and signal exits, and group interruption.
Run the installed waitpid-test with --strict-pid to exercise the additional
interruption requirement for a particular PID. This check currently fails
on stock Intel OPENSTEP. A child alarm bounds the failure. Keep this check
separate from the group interruption result.

The static and shared group tests passed on NEXTSTEP 3.3 m68k, HPPA
and SPARC and in the Intel OPENSTEP 4.2 test lab. They check normal
and zero exits, signal termination, stop and continue, group isolation,
nonblocking status preservation and both settings of SA_RESTART.
The native wait3 and wait4 probes still observed restart in both modes
on the three NEXTSTEP 3.3 kernels. These results do not qualify other
kernel versions or concurrent waits from multiple threads.

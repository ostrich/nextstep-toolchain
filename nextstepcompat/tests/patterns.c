/* Run with a fresh writable UFS directory as the only argument.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <limits.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <errno.h>
#include <glob.h>
#include <fnmatch.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(e) do { ++checks; if (!(e)) { \
  printf("FAIL %d %s errno=%d\n", __LINE__, #e, errno); return 1; } } while (0)

static int advice(void)
{
  const int modes[] = { POSIX_MADV_NORMAL, POSIX_MADV_RANDOM,
    POSIX_MADV_SEQUENTIAL, POSIX_MADV_WILLNEED, POSIX_MADV_DONTNEED };
  size_t n = getpagesize();
  unsigned char *p = mmap(0, n*3, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANON, -1, 0);
  CHECK(p != MAP_FAILED);
  p[0] = 51;
  p[n*2-1] = 79;
  for (int i = 0; i < 5; i++) {
    errno = EDOM;
    CHECK(posix_madvise(p, n+1, modes[i]) == 0 && errno == EDOM);
    CHECK(p[0] == 51 && p[n*2-1] == 79);
  }
  errno = EDOM;
  CHECK(posix_madvise(p, 1, -1) == EINVAL && errno == EDOM);
  CHECK(posix_madvise(p+1, n, modes[0]) == EINVAL && errno == EDOM);
  CHECK(posix_madvise(p, 0, modes[0]) == EINVAL && errno == EDOM);
  CHECK(posix_madvise(p, (size_t)-1, modes[0]) == ENOMEM && errno == EDOM);
  CHECK(!munmap(p+n, n));
  errno = EDOM;
  CHECK(posix_madvise(p, 3*n, modes[4]) == ENOMEM && errno == EDOM);
  CHECK(!munmap(p, n));
  CHECK(!munmap(p+2*n, n));
  return 0;
}

static int emit(int fd, const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  int result = vdprintf(fd, format, ap);
  va_end(ap);
  return result;
}

static int descriptors(void)
{
  int fds[2], n = -1;
  char buf[64], block[4100];
  const char expected[] = "X\0Y:0042|ok/7|1.25!";
  CHECK(!pipe(fds));
  CHECK(dprintf(fds[1], "X%cY:%04d%n", 0, 42, &n) == 8 && n == 8);
  CHECK(emit(fds[1], "|%2$s/%1$d", 7, "ok") == 5);
  CHECK(emit(fds[1], "|%.2Lf", 1.25L) == 5);
  CHECK(write(fds[1], "!", 1) == 1 && !close(fds[1]));
  CHECK(read(fds[0], buf, sizeof buf) == sizeof expected - 1);
  CHECK(!memcmp(buf, expected, sizeof expected - 1));
  CHECK(!close(fds[0]));
  errno = 0;
  CHECK(emit(fds[1], "closed") == -1 && errno == EBADF);
  int fd = open("output", O_CREAT | O_EXCL | O_RDWR, 0600);
  CHECK(fd >= 0);
  CHECK(dprintf(fd, "%s", "") == 0);
  CHECK(dprintf(fd, "%04097d%n%s", 6, &n, "end") == sizeof block && n == 4097);
  CHECK(lseek(fd, 0, SEEK_SET) == 0);
  CHECK(read(fd, block, sizeof block) == sizeof block);
  size_t i = 0;
  while (i < 4096 && block[i] == '0') i++;
  CHECK(i == 4096 && !memcmp(block + i, "6end", 4));
  CHECK(!close(fd));
  fd = open("output", O_RDONLY);
  CHECK(fd >= 0);
  errno = 0;
  CHECK(dprintf(fd, "%2048d", 3) == -1 && errno == EBADF);
  CHECK(!close(fd) && !unlink("output"));
  return 0;
}

static int errors, stop;
static int on_error(const char *path, int err)
{
  if (err == ENOENT && !strcmp(path, "missing/")) errors++;
  else errors = -100;
  return stop;
}

static int touch(const char *name)
{
  int fd = open(name, O_CREAT | O_EXCL | O_WRONLY, 0600);
  return fd < 0 ? -1 : close(fd);
}

static int paths(void)
{
  glob_t g;
  CHECK(!mkdir("dir", 0700));
  CHECK(!touch("dir/z.c") && !touch("dir/a.c") && !touch("dir/.h.c"));
  CHECK(!touch("literal*") && !touch("literal\\x"));
  CHECK(!symlink("dir", "link") && !symlink("absent", "lost"));
  CHECK(glob("*/[az].?", GLOB_ERR, 0, &g) == 0);
  CHECK(g.gl_pathc == 4 && g.gl_offs == 0 && !g.gl_pathv[4]);
  CHECK(!strcmp(g.gl_pathv[0], "dir/a.c") && !strcmp(g.gl_pathv[1], "dir/z.c"));
  CHECK(!strcmp(g.gl_pathv[2], "link/a.c") && !strcmp(g.gl_pathv[3], "link/z.c"));
  globfree(&g);
  CHECK(glob("dir/*.c", GLOB_PERIOD, 0, &g) == 0 && g.gl_pathc == 3);
  CHECK(!strcmp(g.gl_pathv[0], "dir/.h.c"));
  globfree(&g);
  CHECK(glob("dir/*.c", GLOB_NOSORT, 0, &g) == 0 && g.gl_pathc == 2);
  CHECK(strcmp(g.gl_pathv[0], g.gl_pathv[1]) && !g.gl_pathv[2]);
  globfree(&g);
  CHECK(glob("literal\\*", 0, 0, &g) == 0 && g.gl_pathc == 1);
  CHECK(!strcmp(g.gl_pathv[0], "literal*"));
  globfree(&g);
  CHECK(glob("literal\\*", GLOB_NOESCAPE, 0, &g) == 0 && g.gl_pathc == 1);
  CHECK(!strcmp(g.gl_pathv[0], "literal\\x"));
  globfree(&g);
  CHECK(glob("*/", GLOB_ERR, 0, &g) == 0 && g.gl_pathc == 2);
  CHECK(!strcmp(g.gl_pathv[0], "dir/") && !strcmp(g.gl_pathv[1], "link/"));
  globfree(&g);
  g.gl_offs = 2;
  CHECK(glob("l???", GLOB_MARK | GLOB_DOOFFS, 0, &g) == 0 && g.gl_pathc == 2);
  CHECK(!g.gl_pathv[0] && !g.gl_pathv[1] && !g.gl_pathv[4]);
  CHECK(!strcmp(g.gl_pathv[2], "link/") && !strcmp(g.gl_pathv[3], "lost"));
  char *first = g.gl_pathv[2];
  CHECK(!glob("dir/*.c", GLOB_DOOFFS | GLOB_APPEND, 0, &g));
  CHECK(g.gl_offs == 2 && g.gl_pathc == 4 && !g.gl_pathv[6]);
  CHECK(g.gl_pathv[2] == first && !strcmp(g.gl_pathv[4], "dir/a.c"));
  CHECK(glob("no?", GLOB_DOOFFS | GLOB_APPEND, 0, &g) == GLOB_NOMATCH);
  CHECK(g.gl_pathc == 4 && !strcmp(g.gl_pathv[5], "dir/z.c"));
  globfree(&g);
  CHECK(!g.gl_pathv && !g.gl_pathc);
  CHECK(glob("lost", 0, 0, &g) == 0 && g.gl_pathc == 1);
  globfree(&g);
  CHECK(glob("nomatch*", GLOB_NOCHECK, 0, &g) == 0 && g.gl_pathc == 1);
  CHECK(!strcmp(g.gl_pathv[0], "nomatch*"));
  globfree(&g);
  CHECK(glob("missing/*", 0, on_error, &g) == GLOB_NOMATCH && errors == 1);
  globfree(&g);
  CHECK(glob("missing/*", GLOB_ERR, on_error, &g) == GLOB_ABORTED && errors == 2);
  globfree(&g);
  stop = 1;
  CHECK(glob("missing/*", GLOB_NOCHECK, on_error, &g) == GLOB_ABORTED && errors == 3);
  CHECK(!g.gl_pathc);
  globfree(&g);
  g.gl_offs = (size_t)-1;
  CHECK(glob("dir", GLOB_DOOFFS, 0, &g) == GLOB_NOSPACE);
  globfree(&g);
  CHECK(!unlink("link") && !unlink("lost"));
  CHECK(!unlink("literal*") && !unlink("literal\\x"));
  CHECK(!unlink("dir/a.c") && !unlink("dir/z.c") && !unlink("dir/.h.c"));
  CHECK(!rmdir("dir"));
  return 0;
}

int main(int argc, char **argv)
{
  if (argc != 2 || chdir(argv[1])) return 2;
  const char *dir = strrchr(argv[0], '/');
  dir = dir ? dir+1 : argv[0];
  CHECK(!mkdir(dir, 0700) && !chdir(dir));
  CHECK(fnmatch("\\", "\\", 0) == FNM_NOMATCH);
  CHECK(fnmatch("*\\", "a\\", 0) == FNM_NOMATCH);
  CHECK(fnmatch("\\\\", "\\", 0) == 0);
  CHECK(fnmatch("\\", "\\", FNM_NOESCAPE) == 0);
  CHECK(fnmatch("a/\\", "a/\\", FNM_PATHNAME) == FNM_NOMATCH);
  {
    long (*volatile magnitude)(long) = labs;
    sigset_t one, old, pending;
    CHECK(magnitude(0) == 0);
    CHECK(magnitude(1) == 1 && magnitude(-1) == 1);
    CHECK(magnitude(LONG_MAX) == LONG_MAX);
    CHECK(magnitude(-LONG_MAX) == LONG_MAX);
    CHECK(!sigemptyset(&one) && !sigaddset(&one, SIGUSR2));
    CHECK(!sigprocmask(SIG_BLOCK, &one, &old));
    CHECK(raise(SIGUSR2) == 0);
    CHECK(!sigpending(&pending) && sigismember(&pending, SIGUSR2) == 1);
    CHECK(signal(SIGUSR2, SIG_IGN) != SIG_ERR);
    CHECK(!sigprocmask(SIG_SETMASK, &old, 0));
  }
  int status = advice();
  status |= descriptors();
  status |= paths();
  CHECK(!chdir(".."));
  if (status) return 1;
  CHECK(!rmdir(dir));
  printf("advice, descriptor output and glob checks=%d failures=0\n", checks);
  return 0;
}

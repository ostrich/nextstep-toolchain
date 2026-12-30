/* Run as root with arguments DIR FILE LOCKED on an extended kernel.
   DIR contains a regular FILE and a mode-000 directory LOCKED.
   Without arguments verify the fallback on a stock kernel.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>

static int checks, failures;
#define CHECK(test) do { ++checks; if (!(test)) { ++failures; \
  printf("FAIL %d %s errno=%d\n", __LINE__, #test, errno); } } while (0)
#define ERROR(test, code) do { errno = 0; CHECK((test) && errno == (code)); } while (0)

static int here(const char *path)
{
  struct stat cwd, want;
  return !stat(".", &cwd) && !stat(path, &want) &&
         cwd.st_ino == want.st_ino && cwd.st_dev == want.st_dev;
}

static void extended(char **args)
{
  int dir = open(args[1], O_RDONLY);
  int file = open(args[2], O_RDONLY);
  int locked = open(args[3], O_RDONLY);
  int root = open("/", O_RDONLY);
  CHECK(dir >= 0 && file >= 0 && locked >= 0 && root >= 0);
  if (dir < 0 || file < 0 || locked < 0 || root < 0) return;
  CHECK(!chdir("/") && here("/"));
  ERROR(fchdir(-1) == -1, EBADF);
  ERROR(fchdir(file) == -1, ENOTDIR);
  CHECK(here("/"));
  for (int i = 0; i < 128; ++i) {
    CHECK(!fchdir(dir) && !fchdir(dir) && here(args[1]));
    CHECK(!fchdir(root) && here("/"));
  }
  CHECK(!close(file));
  ERROR(fchdir(file) == -1, EBADF);
  fflush(stdout);
  pid_t child = fork();
  if (!child) {
    if (setuid(1234) || geteuid() != 1234) _exit(1);
    errno = 0;
    if (fchdir(locked) != -1 || errno != EACCES || !here("/")) _exit(2);
    if (fchdir(dir) || !here(args[1])) _exit(3);
    _exit(0);
  }
  int status;
  CHECK(child > 0 && waitpid(child, &status, 0) == child &&
        WIFEXITED(status) && WEXITSTATUS(status) == 0);
  CHECK(here("/"));
  CHECK(!fchdir(dir) && !close(dir) && here(args[1]));
  CHECK(!chdir("..") && here("/"));
  CHECK(!chdir(args[1]) && here(args[1]));
  CHECK(!fchdir(root) && here("/"));
  CHECK(!close(locked) && !close(root));
}

int main(int argc, char **argv)
{
  if (argc == 1) {
    int fd = open(".", O_RDONLY);
    CHECK(fd >= 0);
    ERROR(fchdir(fd) == -1, ENOSYS);
    CHECK(!close(fd));
  } else if (argc == 4) extended(argv);
  else return 2;
  printf("fchdir %s checks=%d failures=%d\n", argc == 1 ? "stock" : "extended",
         checks, failures);
  return failures != 0;
}

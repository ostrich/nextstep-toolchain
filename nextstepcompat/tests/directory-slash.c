/* Pass a fresh writable directory on the guest filesystem.
   SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <limits.h>
#include <errno.h>

#define CHECK(x) do { if (!(x)) { int e = errno; \
  printf("FAIL line %d errno=%d\n", __LINE__, e); return 1; } ++checks; } while (0)

int main(int argc, char **argv)
{
  int checks = 0, fd;
  struct stat st;
  char large[PATH_MAX + 2];
  int (*volatile create)(const char *, mode_t) = mkdir;
  int (*volatile remove_dir)(const char *) = rmdir;
  const char *dir = strrchr(argv[0], '/');
  dir = dir ? dir + 1 : argv[0];
  if (argc != 2 || chdir(argv[1])) return 2;
  CHECK(mkdir(dir, 0700) == 0);
  CHECK(chdir(dir) == 0);
  CHECK(create("one/", 0700) == 0);
  CHECK(stat("one", &st) == 0 && S_ISDIR(st.st_mode));
  CHECK(mkdir("one///", 0700) == -1 && errno == EEXIST);
  CHECK(mkdir("one//two///", 0700) == 0);
  CHECK(rmdir("one/") == -1);
  CHECK(rmdir("one//two//") == 0);
  CHECK(remove_dir("one/") == 0);
  CHECK(mkdir("absent/child/", 0700) == -1 && errno == ENOENT);
  CHECK(mkdir("", 0700) == -1);
  CHECK(mkdir("///", 0700) == -1);
  fd = open("file", O_CREAT | O_EXCL | O_WRONLY, 0600);
  CHECK(fd >= 0 && close(fd) == 0);
  CHECK(mkdir("file/", 0700) == -1);
  CHECK(rmdir("file//") == -1);
  CHECK(stat("file", &st) == 0 && S_ISREG(st.st_mode));
  CHECK(unlink("file") == 0);
  CHECK(mkdir("target", 0700) == 0);
  CHECK(symlink("target", "link") == 0);
  CHECK(rmdir("link/") == -1);
  CHECK(lstat("link", &st) == 0 && S_ISLNK(st.st_mode));
  CHECK(unlink("link") == 0 && rmdir("target") == 0);
  memset(large, '/', sizeof large);
  large[0] = 'q';
  large[sizeof large - 1] = 0;
  CHECK(mkdir(large, 0700) == -1 && errno == ENAMETOOLONG);
  CHECK(rmdir(large) == -1 && errno == ENAMETOOLONG);
  CHECK(stat("q", &st) == -1 && errno == ENOENT);
  CHECK(chdir("..") == 0 && rmdir(dir) == 0);
  printf("directory slash PASS %d checks\n", checks);
  return 0;
}

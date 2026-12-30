/* Pass a fresh writable directory on a local UFS volume.
   Optional second argument enables the kernel fchdir test.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(test) do { ++checks; if (!(test)) { \
  printf("FAIL %d %s errno=%d\n", __LINE__, #test, errno); return 1; } } while (0)

int main(int argc, char **argv)
{
  size_t n = getpagesize();
  int rw = PROT_READ | PROT_WRITE;
  struct stat expected, actual;
  CHECK(argc >= 2 && !chdir(argv[1]));
  int fd = open("pages", O_CREAT | O_EXCL | O_RDWR, 0600);
  CHECK(fd >= 0);
  CHECK(lseek(fd, 2*n-1, SEEK_SET) == 2*n-1 && write(fd, "A", 1) == 1);
  unsigned char *a = mmap(0, n, rw, MAP_SHARED, fd, n);
  unsigned char *b = mmap(0, n, PROT_READ, MAP_SHARED, fd, n);
  CHECK(a != MAP_FAILED && b != MAP_FAILED);
  CHECK(!close(fd));
  CHECK(a[n-1] == 'A' && b[n-1] == 'A');
  a[n-1] = 'B';
  CHECK(b[n-1] == 'B');
  CHECK(!munmap(a, n) && !munmap(b, n));
  fd = open("pages", O_RDONLY);
  char value;
  CHECK(fd >= 0 && lseek(fd, 2*n-1, SEEK_SET) == 2*n-1);
  CHECK(read(fd, &value, 1) == 1 && value == 'B');
  CHECK(!close(fd) && !unlink("pages"));
  if (argc > 2) {
    CHECK(!mkdir("before", 0700));
    fd = open("before", O_RDONLY);
    CHECK(fd >= 0 && !fstat(fd, &expected));
    CHECK(!rename("before", "after") && !mkdir("before", 0700));
    CHECK(!fchdir(fd) && !close(fd));
    CHECK(!stat(".", &actual) && expected.st_ino == actual.st_ino &&
          expected.st_dev == actual.st_dev);
    CHECK(!chdir("..") && !rmdir("before") && !rmdir("after"));
  }
  printf("writable file checks=%d failures=0\n", checks);
  return 0;
}

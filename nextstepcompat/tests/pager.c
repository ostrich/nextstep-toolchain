/* Pass a fresh writable UFS directory. Use one test process at a time.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>

static int checks;
#define CHECK(e) do { ++checks; if (!(e)) { \
  printf("FAIL %d %s errno=%d\n", __LINE__, #e, errno); return 1; } } while (0)
#define ERROR(call, code) do { errno = 0; CHECK((call) == -1 && errno == (code)); } while (0)

static int hints(unsigned char *p, size_t n)
{
  const int advice[] = { MADV_RANDOM, MADV_SEQUENTIAL, MADV_WILLNEED,
                         MADV_DONTNEED, MADV_NORMAL };
  unsigned char first = p[0], last = p[n-1];
  for (int i = 0; i < 5; ++i) {
    CHECK(!madvise(p, n-1, advice[i]));
    CHECK(p[0] == first && p[n-1] == last);
  }
  return 0;
}

static int anonymous(size_t n, int type)
{
  int rw = PROT_READ | PROT_WRITE;
  unsigned char *p = mmap(0, n*3, rw, MAP_ANON | type, -1, 0);
  CHECK(p != MAP_FAILED);
  p[0] = 9;
  p[n-1] = 31;
  CHECK(!hints(p, n));
  CHECK(!msync(p, 1, MS_SYNC));
  CHECK(!msync(p, 2*n+1, MS_ASYNC));
  CHECK(p[0] == 9 && p[n-1] == 31);
  ERROR(msync(p, n, 0), EINVAL);
  ERROR(msync(p, n, MS_ASYNC | MS_SYNC), EINVAL);
  ERROR(msync(p, n, MS_SYNC | 0x4000), EINVAL);
  ERROR(msync(p, n, MS_INVALIDATE | MS_SYNC), ENOTSUP);
  ERROR(msync(p+1, n, MS_SYNC), EINVAL);
  ERROR(msync(p, 0, MS_SYNC), EINVAL);
  ERROR(msync(p, (size_t)-1, MS_SYNC), ENOMEM);
  ERROR(madvise(p, n, -1), EINVAL);
  ERROR(madvise(p+1, n, MADV_NORMAL), EINVAL);
  ERROR(madvise(p, 0, MADV_NORMAL), EINVAL);
  ERROR(madvise(p, (size_t)-1, MADV_RANDOM), ENOMEM);
  CHECK(!mprotect(p+n, n, PROT_NONE));
  CHECK(!madvise(p, n*3, MADV_WILLNEED));
  CHECK(!msync(p, n*3, MS_SYNC));
  CHECK(!munmap(p+n, 1));
  ERROR(msync(p, 2*n+1, MS_SYNC), ENOMEM);
  ERROR(madvise(p, 3*n, MADV_DONTNEED), ENOMEM);
  CHECK(!munmap(p, n));
  CHECK(!munmap(p+2*n, n));
  return 0;
}

static int files(size_t n)
{
  int rw = PROT_READ | PROT_WRITE;
  int fd = open("sync-pages", O_CREAT | O_EXCL | O_RDWR, 0600);
  CHECK(fd >= 0);
  CHECK(lseek(fd, 3*n-1, SEEK_SET) == 3*n-1 && write(fd, "F", 1) == 1);
  unsigned char *p = mmap(0, 3*n, rw, MAP_SHARED, fd, 0);
  unsigned char *q = mmap(0, n, rw, MAP_PRIVATE, fd, 2*n);
  CHECK(p != MAP_FAILED && q != MAP_FAILED);
  CHECK(!close(fd));
  CHECK(q[n-1] == 'F');
  q[n-1] = 'P';
  CHECK(!msync(q, n, MS_SYNC));
  CHECK(!hints(q, n));
  CHECK(q[n-1] == 'P' && p[3*n-1] == 'F');
  CHECK(!munmap(q, n));
  p[0] = 'X';
  p[n-1] = 'T';
  CHECK(!hints(p, n));
  CHECK(!mprotect(p+n, n, PROT_READ));
  CHECK(!msync(p, n+1, MS_SYNC));
  CHECK(!munmap(p+n, n));
  ERROR(msync(p, 3*n, MS_SYNC), ENOMEM);
  ERROR(madvise(p, 3*n, MADV_NORMAL), ENOMEM);
  unsigned char *middle = mmap(p+n, n, rw, MAP_ANONYMOUS | MAP_SHARED, -1, 0);
  CHECK(middle != MAP_FAILED);
  middle[0] = 'H';
  CHECK(!msync(middle, n, MS_SYNC) && middle[0] == 'H');
  if (middle == p+n && msync(p, 3*n, MS_SYNC)) return 1;
  CHECK(!munmap(middle, n));
  fflush(stdout);
  pid_t child = fork();
  if (!child) {
    p[3*n-1] = 'C';
    _exit(msync(p+2*n, n, MS_SYNC) ? 1 : 0);
  }
  int status;
  CHECK(child > 0 && waitpid(child, &status, 0) == child &&
        WIFEXITED(status) && WEXITSTATUS(status) == 0);
  CHECK(p[3*n-1] == 'C');
  CHECK(!msync(p+2*n, n, MS_ASYNC));
  CHECK(!munmap(p, n) && !munmap(p+2*n, n));
  fd = open("sync-pages", O_RDONLY);
  char value;
  CHECK(fd >= 0 && read(fd, &value, 1) == 1 && value == 'X');
  CHECK(lseek(fd, 3*n-1, SEEK_SET) == 3*n-1 && read(fd, &value, 1) == 1 && value == 'C');
  p = mmap(0, n, PROT_READ, MAP_SHARED, fd, 0);
  CHECK(p != MAP_FAILED && !close(fd));
  CHECK(!msync(p, n, MS_SYNC) && p[0] == 'X');
  CHECK(!munmap(p, n) && !unlink("sync-pages"));
  return 0;
}

int main(int argc, char **argv)
{
  size_t n = getpagesize();
  CHECK(argc == 2 && !chdir(argv[1]));
  CHECK(!anonymous(n, MAP_PRIVATE));
  CHECK(!anonymous(n, MAP_SHARED));
  CHECK(!files(n));
  printf("pager checks=%d failures=0\n", checks);
  return 0;
}

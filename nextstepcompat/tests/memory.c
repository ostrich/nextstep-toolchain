/* Runtime checks. Invoke with a readable path in argv[0].
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <mach/mach.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(test) do { ++checks; if (!(test)) { ++failures; \
  printf("FAIL %d %s errno=%d\n", __LINE__, #test, errno); } } while (0)
#define ERROR(test, code) do { errno = 0; CHECK((test) && errno == (code)); } while (0)

/* Return the protection of the mapping covering this byte. vm_region can
   also return the next mapping after a hole. Distinguish that case. */
static int protection(vm_address_t addr)
{
    vm_address_t start=addr;
    vm_prot_t prot=0, maximum=0;
    vm_inherit_t inherit;
    vm_size_t len=0;
    vm_offset_t offset;
    boolean_t shared;
    memory_object_name_t object=0;
    kern_return_t r=vm_region(task_self(),&start,&len,&prot,&maximum,
                              &inherit,&shared,&object,&offset);
    if (r==KERN_NO_SPACE || r==KERN_INVALID_ADDRESS) return -1;
    if (r!=KERN_SUCCESS) return -2;
    if (object) port_deallocate(task_self(),object);
    return start<=addr && addr-start<len ? (int)prot : -1;
}

static int exited(pid_t child)
{
  int status;
  return child > 0 && waitpid(child, &status, 0) == child &&
         WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void sessions(void)
{
  pid_t group = getpgrp(), child = fork();
  if (!child) {
    if (setsid() != getpid() || getpgrp() != getpid()) _exit(1);
    errno = 0;
    _exit(setsid() == -1 && errno == EPERM ? 0 : 2);
  }
  CHECK(exited(child));
  CHECK(group == getpgrp());
}

static void anonymous(size_t n)
{
  int rw = PROT_READ | PROT_WRITE, priv = MAP_ANONYMOUS | MAP_PRIVATE;
  unsigned char *p = mmap(0, 2*n+1, rw, priv, -1, 0);
  unsigned char *s = mmap(0, n, rw, MAP_ANON | MAP_SHARED, -1, 0);
  CHECK(p != MAP_FAILED && s != MAP_FAILED);
  if (p == MAP_FAILED || s == MAP_FAILED) return;
  CHECK(!((vm_address_t)p % n) && !p[0] && !p[2*n]);
  p[0] = 3;
  s[0] = 4;
  fflush(stdout);
  pid_t child = fork();
  if (!child) {
    if (p[0] != 3 || s[0] != 4) _exit(1);
    p[0] = 11;
    s[0] = 12;
    _exit(0);
  }
  CHECK(exited(child));
  CHECK(p[0] == 3 && s[0] == 12);
  CHECK(!munmap(s, n));
  CHECK(!mprotect(p, 1, PROT_READ));
  CHECK(protection((vm_address_t)p) == PROT_READ && p[0] == 3);
  CHECK(!mprotect(p, n, PROT_NONE));
  CHECK(protection((vm_address_t)p) == PROT_NONE);
  CHECK(!mprotect(p, n, rw));
  CHECK(protection((vm_address_t)p) == rw && p[0] == 3);
  ERROR(mprotect(p+1, n, rw) == -1, EINVAL);
  ERROR(mprotect(p, n, 8) == -1, EINVAL);
  ERROR(munmap(p+1, n) == -1, EINVAL);
  ERROR(munmap(p, 0) == -1, EINVAL);
  ERROR(mmap(p, n, rw, priv | MAP_FIXED, -1, 0) == MAP_FAILED, ENOTSUP);
  CHECK(!munmap(p+n, 1));
  CHECK(protection((vm_address_t)p+n) == -1);
  ERROR(mprotect(p+n, n, rw) == -1, ENOMEM);
  ERROR(mprotect(p, 3*n, PROT_READ) == -1, ENOMEM);
  CHECK(protection((vm_address_t)p) == rw);
  CHECK(p[0] == 3 && p[2*n] == 0);
  CHECK(!munmap(p, n) && !munmap(p+2*n, 1));
  CHECK(protection((vm_address_t)p) == -1);
  ERROR(mmap(0, 0, rw, priv, -1, 0) == MAP_FAILED, EINVAL);
  ERROR(mmap(0, (size_t)-1, rw, priv, -1, 0) == MAP_FAILED, ENOMEM);
  ERROR(mmap(0, n, rw, priv | MAP_SHARED, -1, 0) == MAP_FAILED, EINVAL);
  ERROR(mmap(0, n, rw, MAP_ANON, -1, 0) == MAP_FAILED, EINVAL);
}

static void files(const char *path, size_t n)
{
  int rw = PROT_READ | PROT_WRITE, fd = open(path, O_RDONLY);
  unsigned char data[64], *p, *q;
  CHECK(fd >= 0);
  if (fd < 0) return;
  ERROR(mmap(0, n, rw, MAP_PRIVATE, -1, 0) == MAP_FAILED, EBADF);
  ERROR(mmap(0, n, rw, MAP_PRIVATE, fd, 1) == MAP_FAILED, EINVAL);
  ERROR(mmap(0, n, rw, MAP_SHARED, fd, 0) == MAP_FAILED, EACCES);
  CHECK(lseek(fd, n, SEEK_SET) == n && read(fd, data, sizeof data) == sizeof data);
  p = mmap(0, n, rw, MAP_PRIVATE, fd, n);
  CHECK(p != MAP_FAILED);
  q = mmap(0, n, PROT_READ, MAP_SHARED, fd, n);
  CHECK(q != MAP_FAILED);
  CHECK(!close(fd));
  if (p != MAP_FAILED) {
    CHECK(!memcmp(p, data, sizeof data));
    p[0] = ~data[0];
    CHECK(p[0] != data[0]);
    CHECK(!munmap(p, n));
  }
  if (q != MAP_FAILED) {
    CHECK(!memcmp(q, data, sizeof data));
    ERROR(mprotect(q, n, rw) == -1, EACCES);
    CHECK(protection((vm_address_t)q) == PROT_READ);
    CHECK(!munmap(q, n));
  }
}

int main(int argc, char **argv)
{
  CHECK(vm_page_size == getpagesize());
  sessions();
  anonymous(vm_page_size);
  files(argv[0], vm_page_size);
  printf("session and memory checks=%d failures=%d page=%u\n",
         checks, failures, (unsigned)vm_page_size);
  return failures != 0;
}

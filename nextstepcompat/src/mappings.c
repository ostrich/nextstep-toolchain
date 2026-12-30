/* Anonymous memory and regular file mappings on NeXT Mach.
   SPDX-License-Identifier: 0BSD */
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <mach/mach.h>
#include <mach/vm_policy.h>
#include "pthread-internal.h"
#include <fcntl.h>
#include <errno.h>
#include <limits.h>

extern kern_return_t map_fd(int, vm_offset_t, vm_offset_t *, boolean_t, vm_size_t);
extern int native_mmap(void *, int, int, int, int, off_t) __asm__("_mmap");

static int mach_error(kern_return_t kr)
{
  if (kr == KERN_SUCCESS) return 0;
  if (kr == KERN_PROTECTION_FAILURE) errno = EACCES;
  else if (kr == KERN_INVALID_ARGUMENT) errno = EINVAL;
  else errno = ENOMEM;
  return -1;
}

static int range(vm_address_t addr, size_t len, int prot, vm_size_t *size)
{
  vm_size_t mask = vm_page_size - 1;
  if (!len || (addr & mask) || (prot & ~(PROT_READ | PROT_WRITE | PROT_EXEC))) {
    errno = EINVAL;
    return -1;
  }
  if (len > UINT_MAX - mask || ((*size = (len + mask) & ~mask) > UINT_MAX - addr)) {
    errno = ENOMEM;
    return -1;
  }
  return 0;
}

/* vm_region does not distinguish shared anonymous pages from files, and
   vm_synchronize can stall on dirty pages without a pager. Track exactly
   the shared file pages created by this component. One bit per 8 KiB page
   on all four 32-bit NeXT ABIs costs 64 KiB of demand-zero storage. The
   thread gate also serializes updates with the component's fork wrapper. */
#define FILE_SHIFT 13
static unsigned char file_bits[1U << (32 - FILE_SHIFT - 3)];

static int file_page(vm_address_t addr)
{
  unsigned i = addr >> FILE_SHIFT;
  return file_bits[i >> 3] & (1U << (i & 7));
}

static void mark_pages(vm_address_t addr, vm_size_t size, int file)
{
  vm_address_t end = addr + size;
  for (; addr < end; addr += vm_page_size) {
    unsigned i = addr >> FILE_SHIFT;
    unsigned mask = 1U << (i & 7);
    if (file) file_bits[i >> 3] |= mask;
    else file_bits[i >> 3] &= ~mask;
  }
}

static int mapped(vm_address_t addr, vm_size_t size, int prot)
{
  /* NeXT vm_protect silently skips holes. Check every region first,
     including when the start is in a gap before the next region. */
  vm_address_t cursor = addr, end = addr + size;
  while (cursor < end) {
    vm_address_t start = cursor;
    vm_size_t length;
    vm_prot_t current, maximum;
    vm_inherit_t inherit;
    boolean_t shared;
    memory_object_name_t object = 0;
    vm_offset_t offset;
    kern_return_t kr = vm_region(task_self(), &start, &length, &current,
                                 &maximum, &inherit, &shared, &object, &offset);
    if (mach_error(kr)) return -1;
    if (object) port_deallocate(task_self(), object);
    if (start > cursor || cursor - start >= length) { errno = ENOMEM; return -1; }
    if (prot & ~maximum) { errno = EACCES; return -1; }
    if (length >= end - start) break;
    cursor = start + length;
  }
  return 0;
}

int ns33_mprotect(void *base, size_t len, int prot)
{
  vm_address_t addr = (vm_address_t)base;
  vm_size_t size;
  if (range(addr, len, prot, &size)) return -1;
  if (mapped(addr, size, prot)) return -1;
  /* The BSD entry point can succeed without changing the map. */
  return mach_error(vm_protect(task_self(), addr, size, FALSE, prot));
}

int ns33_msync(void *base, size_t len, int flags)
{
  int mode = flags & (MS_ASYNC | MS_SYNC);
  vm_address_t addr = (vm_address_t)base;
  vm_size_t size;
  if ((mode != MS_ASYNC && mode != MS_SYNC)
      || (flags & ~(MS_ASYNC | MS_SYNC | MS_INVALIDATE))) {
    errno = EINVAL;
    return -1;
  }
  if (range(addr, len, 0, &size) || mapped(addr, size, 0)) return -1;
  if (flags & MS_INVALIDATE) { errno = ENOTSUP; return -1; }

  /* Both modes use the native synchronous pager. Do not retain a file
     descriptor or fall back to a global sync. As with mprotect, callers
     must serialize replacement of the range against this operation. */
  vm_address_t end = addr + size;
  while (addr < end) {
    vm_address_t first;
    pt_lock();
    while (addr < end && !file_page(addr)) addr += vm_page_size;
    first = addr;
    while (addr < end && file_page(addr)) addr += vm_page_size;
    pt_unlock();
    if (addr != first) {
      kern_return_t kr = vm_synchronize(task_self(), first, addr - first);
      if (kr == KERN_FAILURE) { errno = EIO; return -1; }
      if (mach_error(kr)) return -1;
    }
  }
  return 0;
}

int ns33_madvise(void *base, size_t len, int advice)
{
  vm_address_t addr = (vm_address_t)base;
  vm_size_t size;
  int policy;
  switch (advice) {
    case MADV_NORMAL:
    case MADV_RANDOM: policy = VM_POLICY_RANDOM; break;
    case MADV_SEQUENTIAL:
      policy = VM_POLICY_SEQ_DEACTIVATE | VM_POLICY_PAGE_AHEAD;
      break;
    case MADV_WILLNEED: policy = VM_POLICY_PAGE_AHEAD; break;
    case MADV_DONTNEED: policy = 0; break;
    default: errno = EINVAL; return -1;
  }
  if (range(addr, len, 0, &size) || mapped(addr, size, 0)) return -1;
  if (advice == MADV_DONTNEED) {
    /* The NeXT map walker consumes an exclusive end address here, even
       though the SDK names this parameter size. Keep dirty data intact. */
    return mach_error(vm_deactivate(task_self(), addr, addr + size, VM_DEACTIVATE_SOON));
  }
  /* The policy walker includes entries starting at addr + length.
     Stop at the last byte to avoid tagging an adjacent object. */
  return mach_error(vm_set_policy(task_self(), addr, size - 1, policy));
}

int posix_madvise(void *base, size_t len, int advice)
{
  int saved = errno;
  int result = ns33_madvise(base, len, advice) ? errno : 0;
  errno = saved;
  return result;
}

int ns33_munmap(void *base, size_t len)
{
  vm_address_t addr = (vm_address_t)base;
  vm_size_t size;
  if (range(addr, len, 0, &size)) return -1;
  pt_lock();
  kern_return_t kr = vm_deallocate(task_self(), addr, size);
  if (!kr) mark_pages(addr, size, 0);
  pt_unlock();
  return mach_error(kr);
}

void *ns33_mmap(void *hint, size_t len, int prot, int flags, int fd, off_t off)
{
  int shared = flags & MAP_SHARED, anon = flags & MAP_ANON;
  int readonly = 0;
  vm_address_t addr = 0;
  vm_size_t size;
  kern_return_t kr;
  if (range(0, len, prot, &size)) return MAP_FAILED;
  if (!!shared == !!(flags & MAP_PRIVATE)
      || (flags & ~(MAP_SHARED | MAP_PRIVATE | MAP_ANON | MAP_FIXED))
      || off < 0 || (off & (vm_page_size - 1)) || (anon && off)) {
    errno = EINVAL;
    return MAP_FAILED;
  }
  /* Mach has no atomic replace-at-address primitive on these releases. */
  if (flags & MAP_FIXED) {
    errno = ((vm_address_t)hint & (vm_page_size - 1)) ? EINVAL : ENOTSUP;
    return MAP_FAILED;
  }
  if (!anon && shared && vm_page_size < (1U << FILE_SHIFT)) {
    errno = ENOTSUP;
    return MAP_FAILED;
  }
  if (!anon) {
    struct stat st;
    int mode = fcntl(fd, F_GETFL, 0);
    if (mode == -1 || fstat(fd, &st) < 0) return MAP_FAILED;
    readonly = (mode & O_ACCMODE) == O_RDONLY;
    if ((mode & O_ACCMODE) == O_WRONLY || (shared && readonly && (prot & PROT_WRITE))) {
      errno = EACCES;
      return MAP_FAILED;
    }
    if (!S_ISREG(st.st_mode)) { errno = ENODEV; return MAP_FAILED; }
    if (size - 1 > (unsigned)(INT_MAX - off)) { errno = EOVERFLOW; return MAP_FAILED; }
  }
  if (!anon && !shared) {
    kr = map_fd(fd, off, &addr, TRUE, size);
  } else {
    addr = (vm_address_t)hint & ~(vm_page_size - 1);
    if (!addr || addr > UINT_MAX - size || vm_allocate(task_self(), &addr, size, FALSE))
      kr = vm_allocate(task_self(), &addr, size, TRUE);
    else kr = KERN_SUCCESS;
  }
  if (mach_error(kr)) return MAP_FAILED;
  if (!anon && shared) {
    /* The old BSD pager interface replaces a writable reservation. */
    if (native_mmap((void *)addr, size, prot, MAP_SHARED, fd, off) < 0)
      goto fail;
    if (readonly && mach_error(vm_protect(task_self(), addr, size, TRUE,
                                         VM_PROT_READ | VM_PROT_EXECUTE))) goto fail;
  }
  if (shared && mach_error(vm_inherit(task_self(), addr, size, VM_INHERIT_SHARE)))
    goto fail;
  if (mach_error(vm_protect(task_self(), addr, size, FALSE, prot))) goto fail;
  if (!anon && shared) {
    pt_lock();
    mark_pages(addr, size, 1);
    pt_unlock();
  }
  return (void *)addr;

fail:
  {
    int saved = errno;
    vm_deallocate(task_self(), addr, size);
    errno = saved;
    return MAP_FAILED;
  }
}

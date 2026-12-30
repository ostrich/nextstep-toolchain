/* Adapt directory-only operations to the historical BSD pathname lookup.
   SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <limits.h>
#include <errno.h>

extern int native_mkdir(const char *, int) __asm__("_mkdir");
extern int native_rmdir(const char *) __asm__("_rmdir");

/* Retry only the two known failures. Do not truncate long names, turn a
   slash-only path into an empty name or rewrite intermediate components.
   The final operation itself requires a directory. Do not use for rename. */
static int directory_name(const char *path, char *name)
{
  size_t end = strnlen(path, PATH_MAX);
  if (end == PATH_MAX) {
    errno = ENAMETOOLONG;
    return 0;
  }
  if (!end || path[end - 1] != '/') return 0;
  while (end && path[end - 1] == '/') --end;
  if (!end) return 0;
  memcpy(name, path, end);
  name[end] = 0;
  return 1;
}

int ns33_mkdir(const char *path, mode_t mode)
{
  char name[PATH_MAX];
  int saved = errno;
  int rc = native_mkdir(path, (int)mode);
  if (rc == -1 && errno == ENOENT && directory_name(path, name)) {
    errno = saved;
    rc = native_mkdir(name, (int)mode);
  }
  return rc;
}

int ns33_rmdir(const char *path)
{
  char name[PATH_MAX];
  int saved = errno;
  int rc = native_rmdir(path);
  if (rc == -1 && errno == ENOENT && strnlen(path, PATH_MAX) == PATH_MAX)
    errno = ENAMETOOLONG;
  if (rc == -1 && errno == EEXIST && directory_name(path, name)) {
    errno = saved;
    rc = native_rmdir(name);
  }
  return rc;
}

/* POSIX prototypes, directory callbacks and compatibility errors.
   SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { printf("FAIL line %d errno %d\n", __LINE__, errno); return 1; } } while (0)
static int dots(const struct dirent *entry)
{
  return !strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..");
}

static int none(const struct dirent *entry)
{
  (void) entry;
  errno = EINVAL;
  return 0;
}

int main(void)
{
  int (*scan)(const char *, struct dirent ***, int (*)(const struct dirent *),
              int (*)(const struct dirent **, const struct dirent **)) = scandir;
  int (*sort)(const struct dirent **, const struct dirent **) = alphasort;
  int (*name)(char *, size_t) = gethostname;
  int (*mode)(int, mode_t) = fchmod;
  int (*owner)(int, uid_t, gid_t) = fchown;
  int (*node)(const char *, mode_t, dev_t) = mknod;
  struct dirent **rows = NULL;
  int errors[] = { EOWNERDEAD, ENOTRECOVERABLE, EILSEQ, EOVERFLOW, ENOMSG, 0 };
  char buf[128];
  size_t i;
  for (i = 0; i < sizeof errors / sizeof *errors; i++) {
    CHECK(strerror_r(errors[i], buf, sizeof buf) == 0);
    CHECK(!strcmp(buf, strerror(errors[i])) && strcmp(buf, "Unknown error"));
    CHECK(strerror_r(errors[i], buf, 1) == ERANGE && buf[0] == 0);
  }
  CHECK(strerror_r(-1, buf, sizeof buf) == EINVAL);
  CHECK(name(buf, sizeof buf) == 0);
  CHECK(name(buf, (size_t)-1) == -1 && errno == EINVAL);
  CHECK(mode(-1, 0600) == -1 && errno == EBADF);
  CHECK(owner(-1, (uid_t)-1, (gid_t)-1) == -1 && errno == EBADF);
  CHECK(node != NULL);
  CHECK(scan(".", &rows, dots, sort) == 2);
  CHECK(!strcmp(rows[0]->d_name, ".") && !strcmp(rows[1]->d_name, ".."));
  free(rows[0]); free(rows[1]); free(rows);
  rows = NULL;
  CHECK(scan(".", &rows, none, NULL) == 0);
  free(rows);
  rows = NULL;
  CHECK(scan("/dev/null", &rows, NULL, NULL) == -1 && !rows);
  puts("PASS typed POSIX adapters and error messages");
  return 0;
}

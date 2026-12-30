/* Typed directory callbacks over the NeXT BSD readdir layout.
   SPDX-License-Identifier: 0BSD */
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef int (*compare_fn)(const struct dirent **, const struct dirent **);

int ns33_alphasort(const struct dirent **a, const struct dirent **b)
{
  return strcoll((*a)->d_name, (*b)->d_name);
}

/* Avoid calling an incompatible comparator via qsort, or keeping a
   process-global comparator that breaks recursive scans. */
static void sort_entries(struct dirent **rows, struct dirent **tmp,
                         size_t count, compare_fn compare)
{
  size_t mid = count / 2, i = 0, j = mid, k = 0;
  if (count < 2) return;
  sort_entries(rows, tmp, mid, compare);
  sort_entries(rows + mid, tmp, count - mid, compare);
  while (i < mid && j < count) {
    const struct dirent *a = rows[i], *b = rows[j];
    tmp[k++] = compare(&a, &b) <= 0 ? rows[i++] : rows[j++];
  }
  while (i < mid) tmp[k++] = rows[i++];
  while (j < count) tmp[k++] = rows[j++];
  memcpy(rows, tmp, count * sizeof *rows);
}

int ns33_scandir(const char *path, struct dirent ***list,
                 int (*filter)(const struct dirent *), compare_fn compare)
{
  int saved = errno, error = 0;
  size_t count = 0, capacity = 0;
  struct dirent **rows = NULL, **tmp, *entry, *copy;
  DIR *dir = opendir(path);
  if (!dir) return -1;
  for (;;) {
    errno = 0;
    entry = readdir(dir);
    if (!entry) { error = errno; break; }
    if (filter && !filter(entry)) continue;
    if (count == INT_MAX) { error = EOVERFLOW; break; }
    if (count == capacity) {
      capacity = capacity ? capacity * 2 : 16;
      tmp = reallocarray(rows, capacity, sizeof *rows);
      if (!tmp) { error = ENOMEM; break; }
      rows = tmp;
    }
    /* The last record in a directory block can include padding. */
    if (entry->d_namlen >= sizeof entry->d_name) { error = EIO; break; }
    copy = calloc(1, sizeof *copy);
    if (!copy) { error = ENOMEM; break; }
    copy->d_fileno = entry->d_fileno;
    copy->d_reclen = sizeof *copy;
    copy->d_namlen = entry->d_namlen;
    memcpy(copy->d_name, entry->d_name, entry->d_namlen);
    rows[count++] = copy;
  }
  if (closedir(dir) < 0 && !error) error = errno ? errno : EIO;
  if (!error && compare && count > 1) {
    tmp = reallocarray(NULL, count, sizeof *tmp);
    if (!tmp) error = ENOMEM;
    else {
      sort_entries(rows, tmp, count, compare);
      free(tmp);
    }
  }
  if (error) {
    while (count) free(rows[--count]);
    free(rows);
    errno = error;
    return -1;
  }
  *list = rows;
  errno = saved;
  return (int) count;
}

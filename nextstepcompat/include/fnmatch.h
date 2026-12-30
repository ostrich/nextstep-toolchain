/* SPDX-License-Identifier: 0BSD */
#ifndef NEXTSTEPCOMPAT_FNMATCH_H
#define NEXTSTEPCOMPAT_FNMATCH_H
#ifdef __cplusplus
extern "C" {
#endif
#define FNM_PATHNAME 0x01
#define FNM_NOESCAPE 0x02
#define FNM_PERIOD 0x04
#define FNM_LEADING_DIR 0x08
#define FNM_CASEFOLD 0x10
#define FNM_IGNORECASE FNM_CASEFOLD
#define FNM_NOMATCH 1
int fnmatch(const char *, const char *, int);
#ifdef __cplusplus
}
#endif
#endif

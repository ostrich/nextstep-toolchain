# Portable libc imports

The files under `src/` and `COPYRIGHT` are unchanged inputs from
[musl 1.2.6](https://musl.libc.org/releases/musl-1.2.6.tar.gz). Paths are
relative to the unpacked release. See `sources.json` for the archive digest
and per-file SHA-256 values, and `COPYRIGHT` for the license notices.

`build.py` checks each input, copies it to the private build directory and
applies `0001-nextstep-portable.patch` with zero fuzz. The patch removes
musl-specific aliases, locale internals and the locale-object variant of
`isblank`. It makes the word tests explicit and returns the length directly
for a zero-sized `strlcpy` destination. Public declarations live in the
component header overlay.

* `strlcpy`, `strlcat`, `stpncpy`, `memmem` and `isblank` use the existing
  byte-oriented interfaces. Classification is for the C locale.
* `basename` and `dirname` take mutable paths. `getsubopt` tokenizes in place.
  `lfind` and `lsearch` use caller-provided array storage.
* `reallocarray` checks the product, then calls the checked NeXT `realloc`
  adapter. Its allocation and zero-size behavior follow that adapter.
* `fnmatch` uses the existing single-byte conversion and wide classification
  primitives. A lone trailing escape cannot match. A doubled backslash
  or FNM_NOESCAPE still permits a literal backslash.
  `FNM_IGNORECASE` aliases `FNM_CASEFOLD`. This introduces neither
  a multibyte locale nor a general collation engine.
* `wcpcpy`, `wcpncpy`, `wcscasecmp` and `wcsncasecmp` preserve the SDK's
  16-bit wide character ABI.

[Tests](../tests/README.md) exercise the public headers and normal link
path. The existing pinned libc-test `functional/string.c` can also run in
full with `strlcpy` and `strlcat` enabled.

The second adapter patch applies to musl's glob.c. The new glob.h exposes
the POSIX flags and GLOB_PERIOD. The NeXT directory ABI provides names
without type information. The adapter checks intermediate matches with
stat, follows directory links for GLOB_MARK and uses lstat to include
dangling final links. It sorts each batch with the C-locale strcoll and
checks the combined result count and offset before allocating the vector.
It omits musl's tilde and account lookup extensions. Pathname expansion
uses the SDK PATH_MAX limit and the same single-byte fnmatch as above.

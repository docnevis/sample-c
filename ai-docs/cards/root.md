---
module: ./
files: 2
source: 04f0042143418527
generated_by: DocNevis (claude-haiku-5-5)
---

# ./

## Purpose

Root build configuration for the `kvstore` C project: a Makefile that builds the `kvstore` executable and a test binary, plus a .gitignore for build outputs and DocNevis cache files.

## Key files

- `Makefile`: Defines compiler and flags, the `kvstore` and `build/test_kvstore` targets, object pattern rules for src/ and test/, the `test` run target, the `check` target, `clean`, and includes generated build/*.d dependency files.
- `.gitignore`: Ignores the /kvstore binary, build/, and .docnevis/cache/ (the rest of .docnevis/ is committed).

## Public surface

- make / make all: builds ./kvstore
- make test: builds build/test_kvstore, runs it with build/ as its argument, and echoes "all tests passed" on success
- make check: builds all and runs test
- make clean: removes build/, ./kvstore, and *.tmp files
- Overridable variables: CC, CFLAGS, CPPFLAGS
- Source layout the build expects: src/kvstore.c, src/persist.c, src/command.c (library), src/main.c (via pattern rule), test/test_kvstore.c, headers in include/

## How it works

The Makefile compiles the three library sources in LIB_SOURCES into build/*.o using a pattern rule from src/. The `kvstore` target links those objects with build/main.o; the `test` path links the same library objects with build/test_kvstore.o from test/. Object rules compile with CPPFLAGS and CFLAGS and emit .d dependency files via -MMD -MP, which the final -include pulls in so header edits trigger rebuilds. Output directory build/ is created by an order-only prerequisite. `check` depends on `all` and `test`, so one invocation builds and runs the tests. `all` is the default goal because it is the first target.

## Watch out for

- CC and CFLAGS use ?=, so an environment or command-line value replaces the defaults entirely (e.g. setting CFLAGS drops -std=c11 -Wall -Wextra -Wpedantic -O2). CPPFLAGS uses += so it appends to any inherited value.
- The -Iinclude and -D_POSIX_C_SOURCE=200809L flags live in CPPFLAGS, not CFLAGS; overriding CFLAGS alone keeps them but overriding CPPFLAGS with := or command line replaces them.
- LIB_SOURCES lists only three files; src/main.c is not listed but is pulled in by the generic build/%.o rule. Adding a library source requires editing LIB_SOURCES, not the link rules.
- The test target passes $(BUILD_DIR) as a positional argument to the test binary; the test program must accept it or it may misbehave.
- `clean` removes the whole build/ directory, which also deletes the .d files; they regenerate on the next build.
- Only the Makefile and .gitignore are shown here; the source, include, and test directories were not provided, so existence of these files is assumed from the Makefile rules.

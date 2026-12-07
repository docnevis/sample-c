---
module: test/
files: 1
source: 41e830c27c370599
generated_by: DocNevis (claude-haiku-5-5)
---

# test/

## Purpose

Standalone C test driver for the kvstore module. It covers the kv_* store API, save/load persistence, the command parser, and command execution output.

## Key files

- `test/test_kvstore.c`: Only file in this module. Defines CHECK and CHECK_STRING macros, a work_path helper that builds paths under work_dir, one test_* function per area, a run_commands helper that pipes command strings through command_parse and command_execute into a tmpfile, and main, which returns failure if any check failed.

## Public surface

- Nothing is exported. This is a consumer of kvstore.h, persist.h and command.h.
- Used APIs: kv_create, kv_destroy, kv_set, kv_get, kv_delete, kv_exists, kv_rename, kv_count, kv_clear, kv_capacity, kv_foreach, kv_save, kv_load, kv_touch; command_parse, command_line_free, command_execute, command_context, command_line.
- Used result codes: KV_OK, KV_ENOTFOUND, KV_EINVAL, KV_EFORMAT.
- Executable usage: test_kvstore [work_dir]. work_dir defaults to '.' and is where persistence files are written. It prints '<N> checks, <M> failed' and exits non-zero on any failure.

## How it works

Each test_* function creates its own kv_store, performs operations, and records results with CHECK, which bumps counters and prints file:line to stderr on failure. run_commands feeds each input string through command_parse, then command_execute, writing to a tmpfile, and reads the whole output back as one string. The command test compares that output against an exact expected transcript. test_parser checks tokenizing and quote handling directly. main runs all ten tests in order (including test_touch) and prints the summary line. Persistence tests write files under work_dir and remove them at the end; test_load_errors also writes a malformed file there to check KV_EFORMAT.

## Watch out for

- The command test compares exact output text: '(nil)', '1) fruit' numbering, 'ERR usage: GET <key>', and ERR unknown command 'FLY'. Changing any response format in the command module breaks this test.
- Command names are case-insensitive: the test mixes 'set' and 'SET'.
- Lines that fail command_parse are silently skipped in run_commands, so a parser error produces no output line.
- The parser rejects a nine-token line ('a b c d e f g h i') with KV_EINVAL. Unterminated quotes are also rejected with KV_EINVAL.
- kv_set rejects NULL and empty keys with KV_EINVAL. kv_load returns KV_ENOTFOUND for a missing path, and KV_EFORMAT for a malformed file. A failed load must leave existing entries intact (the test checks count is still 1).
- test_load_errors hard-codes the header 'KVSTORE 1 2' and the record line '4 2' in its malformed fixture, so a change to the persistence file format can change which error it hits without any code change here. Its fopen result is also not checked for NULL.
- A successful kv_load replaces existing contents: a key present before the load is gone afterwards.
- kv_rename must replace an existing destination key, return KV_EINVAL for an empty new name, and return KV_OK when old and new names are equal. test_rename checks all three.
- test_resize_keeps_entries requires capacity to grow past its initial value of 4 after 1000 inserts.
- kv_foreach returns 1 when the callback returns non-zero, which stops iteration early.
- kv_touch creates a missing key with an empty value and sets created to 1. For an existing key it leaves the value unchanged and sets created to 0. An empty key returns KV_EINVAL with created left at 0.
- Persistence files are written to work_dir and removed only on the normal path. A crash can leave them behind.
- No registration mechanism exists. A new test must be added to main by hand, and it must be called there to run.

---
module: include/
files: 3
source: 50c48118f533d8d6
generated_by: DocNevis (claude-haiku-5-5)
---

# include/

## Purpose

Public C headers for a string key-value store (kvstore), its persistence (save/load to a path), and a line-based command layer that parses and executes commands against a store. This module declares the API only; the implementations are not included in what was provided.

## Key files

- `include/kvstore.h`: Core store API: kv_status enum, opaque kv_store type, kv_visitor callback, create/destroy, set/get/delete/rename/exists, touch (creates a key with an empty value if missing, reporting via optional *created), count/capacity/clear/foreach, kv_status_message.
- `include/persist.h`: Save and load of a kv_store to a file path (kv_save, kv_load). Depends on kvstore.h.
- `include/command.h`: Command layer: command_line (tokenized argv, max COMMAND_MAX_ARGS=8, owned buffer), command_context (store, default_path, output FILE*), command_result enum (CONTINUE/QUIT), and parse/free/execute functions.

## Public surface

- kv_create(size_t initial_capacity) -> kv_store*
- kv_destroy(kv_store*)
- kv_set / kv_get / kv_delete -> kv_status; kv_exists -> int
- kv_rename(kv_store*, old_key, new_key) -> kv_status
- kv_count, kv_capacity -> size_t; kv_clear(kv_store*)
- kv_foreach(const kv_store*, kv_visitor, void*) -> int
- kv_touch(kv_store*, key, int *created) -> kv_status
- kv_status_message(kv_status) -> const char*
- kv_save(const kv_store*, path) / kv_load(kv_store*, path) -> kv_status
- command_parse(const char *input, command_line*) -> kv_status
- command_line_free(command_line*)
- command_execute(command_context*, const command_line*) -> command_result
- Types: kv_status, kv_store (opaque), kv_visitor, command_line, command_context, command_result

## How it works

kvstore.h defines the store as an opaque kv_store with status-returning mutators and const accessors; callers reach it only through functions, so the internal layout is hidden. persist.h serializes a store to and from a path using the same kv_status codes, with KV_EIO and KV_EFORMAT for I/O and format errors. command.h tokenizes an input string into a command_line whose argv entries point into an owned buffer, then command_execute runs that line against a command_context (store, default path, output stream) and returns whether the REPL should continue or quit. Errors from parsing and store operations are reported through kv_status values, which kv_status_message turns into text.

## Watch out for

- command_parse allocates buffer-backed argv entries; every successful parse must be paired with command_line_free, and argv is capped at COMMAND_MAX_ARGS (8).
- kv_status is the shared error type across store, persistence, and parsing, so new codes must be handled everywhere kv_status_message is used.
- kv_store is opaque; callers must not access its fields, and any change to the struct stays inside the implementation files.
- kv_get takes a const store and returns value through a const char**; the lifetime of that pointer (valid until next mutation or kv_destroy) is not stated in the header, so check the implementation before holding it.
- kv_visitor and kv_foreach return int, but the header does not say what a nonzero return means (stop iteration vs. error), so confirm in the .c file before changing callers.
- kv_rename's header does not say what happens when old_key is missing or new_key already exists, so confirm in the .c file before relying on either case.
- command_context.out is a FILE* and default_path is const char*; neither is owned by the context, so the caller must keep them alive for the duration of command_execute.
- Changing any signature or enum value here affects every consumer of these headers, including the command layer that depends on kvstore.h.

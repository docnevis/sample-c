---
module: src/
files: 4
source: a5bafe36af92113c
generated_by: DocNevis (claude-haiku-5-5)
---

# src/

## Purpose

A small C key-value store with an interactive shell (REPL or stdin script), an in-memory chained hash table, and a text file format for SAVE/LOAD. main.c is the entry point, command.c parses and dispatches commands, kvstore.c holds the table, and persist.c reads and writes files.

## Key files

- `src/kvstore.c`: Chained hash table (FNV-1a, power-of-two buckets, load factor 3/4, doubling resize). Owns all key and value memory. kv_rename is kv_get, kv_set of the new key, then kv_delete of the old key. kv_foreach visits in bucket order, so it is unordered.
- `src/command.c`: Tokenizer (command_parse, quotes and escapes), command table COMMANDS[] with arg counts and usage strings, and dispatch (command_execute). All user-visible command output is written here. KEYS collects matching keys via kv_foreach and sorts them with qsort. DEL reports how many keys were removed. LEN reports the byte length of a value, or 0 if the key is missing. APPEND concatenates onto the existing value (or creates it) and reports the new length. MOVE uses handle_rename, which calls kv_rename.
- `src/persist.c`: File format: header line 'KVSTORE 1 <count>' then records 'klen vlen' newline, key, value, newline. write_record is the kv_foreach visitor that writes one record. temporary_path_for builds '<path>.tmp'. kv_save writes to that temp file, removes it on failure, and renames it over the target. kv_load parses into a staging store first.
- `src/main.c`: CLI entry: 'main [data-file]'. Loads the optional file (a missing file is tolerated), then runs the session loop. The prompt and the final newline on EOF are printed only when stdin is a tty.

## Public surface

- kvstore.h: kv_create, kv_destroy, kv_set, kv_get, kv_delete, kv_rename, kv_exists, kv_count, kv_capacity, kv_clear, kv_foreach (visitor returns nonzero to stop), kv_status_message, kv_status codes (KV_OK, KV_ENOTFOUND, KV_ENOMEM, KV_EINVAL, KV_EIO, KV_EFORMAT)
- persist.h: kv_save(store, path), kv_load(store, path)
- command.h: command_parse, command_line_free, command_execute, command_context {store, default_path, out}, command_result (COMMAND_CONTINUE, COMMAND_QUIT), COMMAND_MAX_ARGS
- Shell commands (case-insensitive): SET key value; GET key; DEL key [key ...]; EXISTS key; TOUCH key; LEN key; APPEND key value; INCR key; MOVE old new; KEYS [prefix]; COUNT; PING; CLEAR; SAVE [path]; LOAD [path]; HELP; QUIT
- CLI: 'main [data-file]' (data_path is stored as context default_path), -h/--help prints usage

## How it works

main creates an empty store and loads the optional data file. A missing file (KV_ENOTFOUND) is tolerated, but any other load error exits. run_session reads lines with getline, tokenizes them with command_parse (whitespace-separated, with double-quote grouping and \n \t \r escapes only inside quotes), then command_execute looks up the name in COMMANDS and checks argc against min_args and max_args before calling the handler. Handlers index argv directly, so the table must stay correct. SAVE and LOAD use the path argument, or context->default_path, which is the CLI data file. kv_save writes a temp file through write_record and renames it over the target. kv_load reads the whole file into a staging store and replaces the target only if the read succeeds. The loop ends when a handler returns COMMAND_QUIT or input reaches EOF.

## Watch out for

- Handlers read argv[1] and argv[2] without checks. This is safe only because command_execute enforces min_args and max_args. Any new command needs an accurate spec.
- APPEND and INCR print errors themselves: APPEND writes 'ERR out of memory' or 'ERR cannot store the value', and INCR writes 'ERR value is not an integer or out of range' or 'ERR cannot store the value', both directly rather than through print_status, so keep that output consistent if you change it.
- LEN returns 0 both for a missing key and for an empty value, so it cannot tell them apart. APPEND on a missing key creates it.
- APPEND with an empty key (for example a quoted empty token) fails in kv_set with EINVAL and prints 'ERR cannot store the value'.
- kv_load clears the target before copying staged entries. If the copy hits out-of-memory, the store is left partially filled and KV_ENOMEM is returned. The file read itself is atomic.
- kv_load rejects duplicate keys with KV_EFORMAT (checked in read_record). Changing the format or the version (PERSIST_VERSION, currently 1) breaks existing files. read_store rejects any other version. PERSIST_MAGIC is 'KVSTORE' and read_store scans it with %7s, so it must stay at 7 characters or fewer.
- read_record rejects a key length of 0 and any key or value length above PERSIST_MAX_FIELD_LENGTH (1 << 24 bytes, defined in persist.c). Empty values are allowed and are saved as a zero-length value field.
- Keys and values are C strings: no embedded NULs, and read_field rejects NUL bytes. kv_set rejects empty keys (EINVAL), but kv_get and kv_delete do not check for empty keys.
- MOVE returns the kv_get status when old_key is missing and returns OK without change when old and new are equal. If new_key exists, its value is overwritten. kv_rename rejects an empty new_key with EINVAL.
- GET prints values as '%s' with no escaping, so values containing quotes or newlines come out raw. Values with spaces must be quoted on input.
- Escapes are only processed inside double quotes. A backslash outside quotes is a literal character.
- kv_foreach order is hash-bucket order. KEYS sorts explicitly with qsort, but kv_foreach users must not assume an order.
- kv_set on an existing key does not change count and does not trigger a resize. A new key triggers a resize when count+1 exceeds 3/4 of capacity. kv_clear keeps the capacity.
- SAVE and LOAD with no path and no CLI data file return ERR invalid argument. LOAD does not update default_path.
- Parse errors (including exceeding COMMAND_MAX_ARGS) are reported by main as 'ERR syntax error' for KV_EINVAL, and the generic status message otherwise. Command output goes to context->out, not stdout, so tests should inject a FILE*.

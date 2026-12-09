# AGENTS.md

Guidance for AI coding agents working in this repository. Sections between `docnevis`
markers are generated from the code by DocNevis and updated when the code changes; edit
the text outside them freely.

## Overview

<!-- docnevis:begin id=agents-overview source=0f7eec92a33ea46d -->
kvstore is a small in-memory key-value store written in C11 for POSIX systems. It can save its data to a file and load it back, and it can be used through an interactive command interpreter (the `kvstore` executable) or as a C library. Public headers such as `kvstore.h`, `persist.h` and `command.h` live in `include/`. Library sources live in `src/`: `src/kvstore.c` is the core store, `src/persist.c` handles the data file, `src/command.c` parses and runs commands, and `src/main.c` is the executable's entry point and read-eval-print loop. Tests are in `test/test_kvstore.c`, which is linked against the library objects. All code is compiled with `-std=c11 -Wall -Wextra -Wpedantic` and should stay warning-free.
<!-- docnevis:end -->

## Commands

<!-- docnevis:begin id=agents-commands source=0f7eec92a33ea46d -->
- `make`: Build the kvstore executable
- `make test`: Build and run tests
- `make check`: Build executable and run tests
- `make clean`: Remove build/, binary and *.tmp files
- `make CC=clang CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -O0 -g'`: Debug build with clang
- `./kvstore [data-file]`: Run the interpreter
<!-- docnevis:end -->

## Layout

<!-- docnevis:begin id=agents-layout -->
- `./` (2 files, top level): Root build configuration for the `kvstore` C project: a Makefile that builds the `kvstore` executable and a test binary, plus a .gitignore for build outputs... ([card](ai-docs/cards/root.md))
- `.github/` (2 files): A GitHub Actions workflow that runs the docnevis action to check documentation on pull requests and to open or update a pull request with doc fixes after... ([card](ai-docs/cards/github.md))
- `include/` (3 files): Public C headers for a string key-value store (kvstore), its persistence (save/load to a path), and a line-based command layer that parses and executes... ([card](ai-docs/cards/include.md))
- `src/` (4 files): A small C key-value store with an interactive shell (REPL or stdin script), an in-memory chained hash table, and a text file format for SAVE/LOAD. ([card](ai-docs/cards/src.md))
- `test/` (1 file): Standalone C test driver for the kvstore module. ([card](ai-docs/cards/test.md))
<!-- docnevis:end -->

## What the code defines

<!-- docnevis:begin id=agents-facts -->
- **public_api_function** (18): A function declared in a public header (non-static prototype) that forms the library's C API, with its signature and purpose. Documented in `README.md`, `docs/commands.adoc`, `docs/api.adoc`, `docs/persistence.adoc`.
  `command_execute`, `command_line_free`, `command_parse`, `kv_capacity`, `kv_clear`, `kv_count`, `kv_create`, `kv_delete`, `kv_destroy`, `kv_exists`, `kv_foreach`, `kv_get`, `kv_load`, `kv_rename`, `kv_save`, `kv_set`, `kv_status_message`, `kv_touch`
- **public_type** (6): A struct, enum, or typedef declared in a public header that callers of the API use, including enum values such as error/status codes. Documented in `docs/api.adoc`.
  `command_context`, `command_line`, `command_result`, `kv_status`, `kv_store`, `kv_visitor`
- **store_command** (17): A command keyword the kvstore command parser/dispatcher accepts (e.g. string comparisons or table entries in the command handler), with its arguments and behavior. Documented in `docs/commands.adoc`.
  `APPEND`, `CLEAR`, `COUNT`, `DEL`, `EXISTS`, `GET`, `HELP`, `INCR`, `KEYS`, `LEN`, `LOAD`, `MOVE`, `PING`, `QUIT`, `SAVE`, `SET`, `TOUCH`
- **cli_usage** (3): Command-line arguments, options, or usage strings handled by the kvstore executable's main function. Documented in `README.md`.
  `--help`, `-h`, `data_path`
- **persistence_format** (10): Details of how the store is saved to and loaded from disk, such as file names, record layout, and delimiters or escaping rules. Documented in `docs/api.adoc`, `docs/persistence.adoc`.
  `kv_load`, `kv_save`, `PERSIST_MAGIC`, `PERSIST_MAX_FIELD_LENGTH`, `PERSIST_VERSION`, `read_field`, `read_record`, `read_store`, `temporary_path_for`, `write_record`
- **make_target** (6): A Makefile target or overridable variable (e.g. CC, CFLAGS) that users invoke or set to build, test, or clean the project. Documented in `README.md`.
  `all`, `CC`, `CFLAGS`, `check`, `clean`, `test`
<!-- docnevis:end -->

## Documentation

<!-- docnevis:begin id=agents-docs -->
- [kvstore](README.md)
- [C library API](docs/api.adoc)
- [Interactive commands](docs/commands.adoc)
- [Persistence file format](docs/persistence.adoc)
<!-- docnevis:end -->

## Working with the docs

<!-- docnevis:begin id=agents-rules -->
- Sections between `docnevis:begin` and `docnevis:end` markers, in these docs and in
  this file, are generated. Change the code or `.docnevis.yml`, not the generated text.
- After changing code, run `docnevis check` to see which docs it made outdated, and
  `docnevis run --mode write` to update them.
- `.docnevis/decisions.json` records parts of the docs reviewed as "no change needed".
<!-- docnevis:end -->

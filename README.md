# kvstore

What kvstore is, how to build and test it, and how to run the executable.

## Overview

kvstore is a small in-memory key-value store written in C11. It can save its data to a file and load it back, and you can use it in two ways: through an interactive command interpreter, or as a C library.

The repository is laid out as follows:

- `include/` holds the public headers, such as `kvstore.h`, `persist.h` and `command.h`.
- `src/` holds the library sources and the `main.c` entry point for the executable.
- `test/` holds the test program.

More documentation:

- [docs/commands.adoc](docs/commands.adoc) covers the interpreter commands.
- [docs/api.adoc](docs/api.adoc) covers the C library API.
- [docs/persistence.adoc](docs/persistence.adoc) covers the data file format and how loading and saving work.

## Building and testing

To build, you need a C11 compiler and a POSIX system. The sources are compiled with `-D_POSIX_C_SOURCE=200809L` and use functions such as `getline` and `isatty`.

Run `make` (the default `all` target) to build. Object files and dependency files go into `build/`, and the `kvstore` executable is written to the top of the repository.

```sh
make
```

Run `make test` to build the test program as `build/test_kvstore` and run it. The test program is passed the `build` directory as its argument.

```sh
make test
```

Run `make clean` to remove `build/` and the `kvstore` binary.

`CC` and `CFLAGS` are set with `?=`, so you can override them from the environment or on the command line:

```sh
make CC=clang CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -O0 -g'
```

The include path and POSIX define are in `CPPFLAGS`, which is added to with `+=`. Overriding `CFLAGS` leaves them in place.

## Make targets and variables

<!-- docnevis:begin id=readme-make-target -->
| Name | Kind | Default | Description |
| --- | --- | --- | --- |
| `all` | target | n/a | Builds the kvstore executable as the default target. |
| `CC` | variable | cc | The C compiler used to build the project's object files and executables. |
| `CFLAGS` | variable | -std=c11 -Wall -Wextra -Wpedantic -O2 | Compiler flags passed to the C compiler when building objects and linking executables. |
| `check` | target | n/a | Builds everything and then runs the test suite. |
| `clean` | target | n/a | Removes the build directory, the kvstore binary, and temporary .tmp files. |
| `test` | target | n/a | Builds the test binary, runs it, and prints a success message if the tests pass. |
<!-- docnevis:end -->

## Running kvstore

Start the executable with an optional data file path:

```sh
./kvstore [data-file]
```

- `-h` or `--help` prints the usage message and exits successfully.
- Passing more than one argument prints the usage message and exits with a failure status.

**At startup:** if you give a data file, kvstore loads it into the store. If the file doesn't exist, kvstore starts with an empty store. Any other load error prints `cannot load '<path>': <reason>` to stderr and exits with a failure status. Without a data file, kvstore starts empty and loads nothing.

**During the session:** kvstore reads one command per line from standard input. When standard input is a terminal, it shows the prompt `kv> `. Otherwise it shows no prompt, so you can pipe in commands from a script. A line that fails to parse prints `ERR syntax error` and the session continues.

**At exit:** the session ends at end of input or when a command tells it to stop, such as QUIT. kvstore does not save automatically on exit. To keep your changes, use the SAVE command, which writes to the data file named on the command line. The exit status is a failure if writing output failed.

An example session using SET, GET, SAVE and QUIT:

```sh
./kvstore data.kv
kv> SET greeting hello
kv> GET greeting
kv> SAVE
kv> QUIT
```

This example shows only the commands you type, not the replies. See [docs/commands.adoc](docs/commands.adoc) for the exact syntax and output of each command.

## Command-line usage

<!-- docnevis:begin id=readme-cli-usage -->
| Name | Argument | Default | Description |
| --- | --- | --- | --- |
| `--help` | none | none | Prints the usage message to stderr and exits successfully. |
| `-h` | none | none | Prints the usage message to stderr and exits successfully. |
| `data_path` | [data-file] | NULL | Path to the data file to load into the store at startup, or no file when omitted. |
<!-- docnevis:end -->

## Contributing

The code is split into a library and a small front end:

- `src/kvstore.c` is the core in-memory store.
- `src/persist.c` handles reading and writing the data file.
- `src/command.c` parses input lines and runs commands, using `command_parse` and `command_execute`.
- `src/main.c` handles the command-line arguments, the initial load, and the read-eval-print loop.

The first three files form the library. They are linked into both the `kvstore` executable and the test program.

Everything is compiled with `-std=c11 -Wall -Wextra -Wpedantic`. Keep new code free of warnings under these flags.

Tests live in `test/test_kvstore.c`. That file is compiled to `build/test_kvstore` and linked against the library objects, so it can call the library API directly. When it runs, it receives the build directory as its first argument. To add tests, add them to this file and run `make test`.

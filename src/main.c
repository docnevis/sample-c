#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "command.h"
#include "kvstore.h"
#include "persist.h"

#define PROMPT "kv> "

static void print_usage(const char *program)
{
    fprintf(stderr, "usage: %s [data-file]\n", program);
}

static void strip_line_ending(char *line, ssize_t *length)
{
    while (*length > 0 && (line[*length - 1] == '\n' || line[*length - 1] == '\r')) {
        line[--*length] = '\0';
    }
}

static int run_session(command_context *context, int interactive)
{
    char *input = NULL;
    size_t input_capacity = 0;
    command_result result = COMMAND_CONTINUE;

    while (result == COMMAND_CONTINUE) {
        if (interactive) {
            fputs(PROMPT, stdout);
            fflush(stdout);
        }

        ssize_t length = getline(&input, &input_capacity, stdin);
        if (length < 0) {
            break;
        }
        strip_line_ending(input, &length);

        command_line line;
        kv_status status = command_parse(input, &line);
        if (status != KV_OK) {
            fprintf(context->out, "ERR %s\n", status == KV_EINVAL ? "syntax error" : kv_status_message(status));
            continue;
        }

        result = command_execute(context, &line);
        command_line_free(&line);
        fflush(context->out);
    }

    if (interactive && result == COMMAND_CONTINUE) {
        fputc('\n', stdout);
    }
    free(input);
    return ferror(context->out) ? EXIT_FAILURE : EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0))) {
        print_usage(argv[0]);
        return argc > 2 ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    const char *data_path = argc == 2 ? argv[1] : NULL;
    kv_store *store = kv_create(0);
    if (!store) {
        fprintf(stderr, "%s: %s\n", argv[0], kv_status_message(KV_ENOMEM));
        return EXIT_FAILURE;
    }

    if (data_path) {
        kv_status status = kv_load(store, data_path);
        if (status != KV_OK && status != KV_ENOTFOUND) {
            fprintf(stderr, "%s: cannot load '%s': %s\n", argv[0], data_path, kv_status_message(status));
            kv_destroy(store);
            return EXIT_FAILURE;
        }
    }

    command_context context = {store, data_path, stdout};
    int exit_code = run_session(&context, isatty(STDIN_FILENO));

    kv_destroy(store);
    return exit_code;
}

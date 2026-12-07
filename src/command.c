#include "command.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "persist.h"

typedef command_result (*command_handler)(command_context *context, int argc, char **argv);

typedef struct {
    const char *name;
    int min_args;
    int max_args;
    const char *usage;
    command_handler handler;
} command_spec;

typedef struct {
    const char **keys;
    size_t count;
    size_t capacity;
    const char *prefix;
    size_t prefix_length;
} key_collector;

static char unescape(char symbol)
{
    switch (symbol) {
    case 'n':
        return '\n';
    case 't':
        return '\t';
    case 'r':
        return '\r';
    default:
        return symbol;
    }
}

static int parse_quoted(const char **read, char **write)
{
    const char *cursor = *read + 1;
    char *output = *write;

    while (*cursor && *cursor != '"') {
        if (*cursor == '\\' && cursor[1]) {
            *output++ = unescape(cursor[1]);
            cursor += 2;
        } else {
            *output++ = *cursor++;
        }
    }
    if (*cursor != '"') {
        return 0;
    }

    *read = cursor + 1;
    *write = output;
    return 1;
}

kv_status command_parse(const char *input, command_line *line)
{
    if (!input || !line) {
        return KV_EINVAL;
    }

    line->argc = 0;
    line->buffer = malloc(strlen(input) + 1);
    if (!line->buffer) {
        return KV_ENOMEM;
    }

    const char *read = input;
    char *write = line->buffer;

    for (;;) {
        while (isspace((unsigned char)*read)) {
            read++;
        }
        if (*read == '\0') {
            break;
        }
        if (line->argc == COMMAND_MAX_ARGS) {
            command_line_free(line);
            return KV_EINVAL;
        }

        line->argv[line->argc++] = write;
        while (*read && !isspace((unsigned char)*read)) {
            if (*read == '"') {
                if (!parse_quoted(&read, &write)) {
                    command_line_free(line);
                    return KV_EINVAL;
                }
            } else {
                *write++ = *read++;
            }
        }
        *write++ = '\0';
    }
    return KV_OK;
}

void command_line_free(command_line *line)
{
    if (!line) {
        return;
    }
    free(line->buffer);
    line->buffer = NULL;
    line->argc = 0;
}

static void print_status(FILE *out, kv_status status)
{
    if (status == KV_OK) {
        fputs("OK\n", out);
    } else {
        fprintf(out, "ERR %s\n", kv_status_message(status));
    }
}

static const char *resolve_path(command_context *context, int argc, char **argv)
{
    return argc > 1 ? argv[1] : context->default_path;
}

static command_result handle_set(command_context *context, int argc, char **argv)
{
    (void)argc;
    print_status(context->out, kv_set(context->store, argv[1], argv[2]));
    return COMMAND_CONTINUE;
}

static command_result handle_get(command_context *context, int argc, char **argv)
{
    (void)argc;
    const char *value;
    if (kv_get(context->store, argv[1], &value) == KV_OK) {
        fprintf(context->out, "\"%s\"\n", value);
    } else {
        fputs("(nil)\n", context->out);
    }
    return COMMAND_CONTINUE;
}

static command_result handle_delete(command_context *context, int argc, char **argv)
{
    int removed = 0;
    for (int i = 1; i < argc; i++) {
        if (kv_delete(context->store, argv[i]) == KV_OK) {
            removed++;
        }
    }
    fprintf(context->out, "%d\n", removed);
    return COMMAND_CONTINUE;
}

static command_result handle_exists(command_context *context, int argc, char **argv)
{
    (void)argc;
    fprintf(context->out, "%d\n", kv_exists(context->store, argv[1]));
    return COMMAND_CONTINUE;
}

static command_result handle_touch(command_context *context, int argc, char **argv)
{
    int created = 0;
    kv_status status;

    (void)argc;
    status = kv_touch(context->store, argv[1], &created);
    if (status != KV_OK) {
        print_status(context->out, status);
    } else {
        fprintf(context->out, "%d\n", created);
    }
    return COMMAND_CONTINUE;
}

static command_result handle_rename(command_context *context, int argc, char **argv)
{
    (void)argc;
    print_status(context->out, kv_rename(context->store, argv[1], argv[2]));
    return COMMAND_CONTINUE;
}

static int collect_key(const char *key, const char *value, void *context)
{
    (void)value;
    key_collector *collector = context;

    if (strncmp(key, collector->prefix, collector->prefix_length) != 0) {
        return 0;
    }
    if (collector->count == collector->capacity) {
        size_t new_capacity = collector->capacity ? collector->capacity * 2 : 16;
        const char **grown = realloc(collector->keys, new_capacity * sizeof *grown);
        if (!grown) {
            return 1;
        }
        collector->keys = grown;
        collector->capacity = new_capacity;
    }
    collector->keys[collector->count++] = key;
    return 0;
}

static int compare_keys(const void *left, const void *right)
{
    return strcmp(*(const char *const *)left, *(const char *const *)right);
}

static command_result handle_keys(command_context *context, int argc, char **argv)
{
    key_collector collector = {0};
    collector.prefix = argc > 1 ? argv[1] : "";
    collector.prefix_length = strlen(collector.prefix);

    if (kv_foreach(context->store, collect_key, &collector) != 0) {
        print_status(context->out, KV_ENOMEM);
    } else if (collector.count == 0) {
        fputs("(empty)\n", context->out);
    } else {
        qsort(collector.keys, collector.count, sizeof *collector.keys, compare_keys);
        for (size_t i = 0; i < collector.count; i++) {
            fprintf(context->out, "%zu) %s\n", i + 1, collector.keys[i]);
        }
    }

    free(collector.keys);
    return COMMAND_CONTINUE;
}

static command_result handle_count(command_context *context, int argc, char **argv)
{
    (void)argc;
    (void)argv;
    fprintf(context->out, "%zu\n", kv_count(context->store));
    return COMMAND_CONTINUE;
}

static command_result handle_len(command_context *context, int argc, char **argv)
{
    (void)argc;
    const char *value = NULL;
    size_t length = 0;
    if (kv_get(context->store, argv[1], &value) == KV_OK) {
        length = strlen(value);
    }
    fprintf(context->out, "%zu\n", length);
    return COMMAND_CONTINUE;
}

static command_result handle_append(command_context *context, int argc, char **argv)
{
    (void)argc;
    const char *old = "";
    if (kv_get(context->store, argv[1], &old) != KV_OK) {
        old = "";
    }
    size_t length = strlen(old) + strlen(argv[2]);
    char *joined = malloc(length + 1);
    if (joined == NULL) {
        fputs("ERR out of memory\n", context->out);
        return COMMAND_CONTINUE;
    }
    strcpy(joined, old);
    strcat(joined, argv[2]);
    kv_status status = kv_set(context->store, argv[1], joined);
    free(joined);
    if (status != KV_OK) {
        fputs("ERR cannot store the value\n", context->out);
        return COMMAND_CONTINUE;
    }
    fprintf(context->out, "%zu\n", length);
    return COMMAND_CONTINUE;
}

static command_result handle_incr(command_context *context, int argc, char **argv)
{
    (void)argc;
    const char *old = "0";
    if (kv_get(context->store, argv[1], &old) != KV_OK) {
        old = "0";
    }
    char *end = NULL;
    errno = 0;
    long long number = strtoll(old, &end, 10);
    if (*old == '\0' || *end != '\0' || errno == ERANGE || number == LLONG_MAX) {
        fputs("ERR value is not an integer or out of range\n", context->out);
        return COMMAND_CONTINUE;
    }
    char text[32];
    snprintf(text, sizeof text, "%lld", number + 1);
    if (kv_set(context->store, argv[1], text) != KV_OK) {
        fputs("ERR cannot store the value\n", context->out);
        return COMMAND_CONTINUE;
    }
    fprintf(context->out, "%s\n", text);
    return COMMAND_CONTINUE;
}

static command_result handle_ping(command_context *context, int argc, char **argv)
{
    (void)argc;
    (void)argv;
    fputs("PONG\n", context->out);
    return COMMAND_CONTINUE;
}

static command_result handle_clear(command_context *context, int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kv_clear(context->store);
    print_status(context->out, KV_OK);
    return COMMAND_CONTINUE;
}

static command_result handle_save(command_context *context, int argc, char **argv)
{
    const char *path = resolve_path(context, argc, argv);
    print_status(context->out, path ? kv_save(context->store, path) : KV_EINVAL);
    return COMMAND_CONTINUE;
}

static command_result handle_load(command_context *context, int argc, char **argv)
{
    const char *path = resolve_path(context, argc, argv);
    print_status(context->out, path ? kv_load(context->store, path) : KV_EINVAL);
    return COMMAND_CONTINUE;
}

static command_result handle_help(command_context *context, int argc, char **argv);

static command_result handle_quit(command_context *context, int argc, char **argv)
{
    (void)context;
    (void)argc;
    (void)argv;
    return COMMAND_QUIT;
}

static const command_spec COMMANDS[] = {
    {"SET", 2, 2, "SET <key> <value>", handle_set},
    {"GET", 1, 1, "GET <key>", handle_get},
    {"DEL", 1, COMMAND_MAX_ARGS - 1, "DEL <key> [key ...]", handle_delete},
    {"EXISTS", 1, 1, "EXISTS <key>", handle_exists},
    {"TOUCH", 1, 1, "TOUCH <key>", handle_touch},
    {"LEN", 1, 1, "LEN <key>", handle_len},
    {"APPEND", 2, 2, "APPEND <key> <value>", handle_append},
    {"INCR", 1, 1, "INCR <key>", handle_incr},
    {"MOVE", 2, 2, "MOVE <old> <new>", handle_rename},
    {"KEYS", 0, 1, "KEYS [prefix]", handle_keys},
    {"COUNT", 0, 0, "COUNT", handle_count},
    {"PING", 0, 0, "PING", handle_ping},
    {"CLEAR", 0, 0, "CLEAR", handle_clear},
    {"SAVE", 0, 1, "SAVE [path]", handle_save},
    {"LOAD", 0, 1, "LOAD [path]", handle_load},
    {"HELP", 0, 0, "HELP", handle_help},
    {"QUIT", 0, 0, "QUIT", handle_quit},
};

static const size_t COMMAND_COUNT = sizeof COMMANDS / sizeof COMMANDS[0];

static command_result handle_help(command_context *context, int argc, char **argv)
{
    (void)argc;
    (void)argv;
    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        fprintf(context->out, "  %s\n", COMMANDS[i].usage);
    }
    return COMMAND_CONTINUE;
}

static const command_spec *find_command(const char *name)
{
    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        if (strcasecmp(COMMANDS[i].name, name) == 0) {
            return &COMMANDS[i];
        }
    }
    return NULL;
}

command_result command_execute(command_context *context, const command_line *line)
{
    if (!context || !line || line->argc == 0) {
        return COMMAND_CONTINUE;
    }

    const command_spec *spec = find_command(line->argv[0]);
    if (!spec) {
        fprintf(context->out, "ERR unknown command '%s'\n", line->argv[0]);
        return COMMAND_CONTINUE;
    }

    int argument_count = line->argc - 1;
    if (argument_count < spec->min_args || argument_count > spec->max_args) {
        fprintf(context->out, "ERR usage: %s\n", spec->usage);
        return COMMAND_CONTINUE;
    }

    return spec->handler(context, line->argc, (char **)line->argv);
}

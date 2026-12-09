#ifndef COMMAND_H
#define COMMAND_H

#include <stdio.h>

#include "kvstore.h"

#define COMMAND_MAX_ARGS 8

typedef enum {
    COMMAND_CONTINUE,
    COMMAND_QUIT
} command_result;

typedef struct {
    int argc;
    char *argv[COMMAND_MAX_ARGS];
    char *buffer;
} command_line;

typedef struct {
    kv_store *store;
    const char *default_path;
    FILE *out;
} command_context;

kv_status command_parse(const char *input, command_line *line);
void command_line_free(command_line *line);
command_result command_execute(command_context *context, const command_line *line);

#endif

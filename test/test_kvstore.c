#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "command.h"
#include "kvstore.h"
#include "persist.h"

static int checks_run = 0;
static int checks_failed = 0;
static const char *work_dir = ".";

#define CHECK(condition)                                                              \
    do {                                                                              \
        checks_run++;                                                                 \
        if (!(condition)) {                                                           \
            checks_failed++;                                                          \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        }                                                                             \
    } while (0)

#define CHECK_STRING(actual, expected) CHECK((actual) != NULL && strcmp((actual), (expected)) == 0)

static void work_path(char *buffer, size_t size, const char *name)
{
    snprintf(buffer, size, "%s/%s", work_dir, name);
}

static void test_set_get_overwrite(void)
{
    kv_store *store = kv_create(0);
    const char *value = NULL;

    CHECK(kv_set(store, "language", "C") == KV_OK);
    CHECK(kv_get(store, "language", &value) == KV_OK);
    CHECK_STRING(value, "C");

    CHECK(kv_set(store, "language", "C11") == KV_OK);
    CHECK(kv_get(store, "language", &value) == KV_OK);
    CHECK_STRING(value, "C11");
    CHECK(kv_count(store) == 1);

    CHECK(kv_get(store, "missing", &value) == KV_ENOTFOUND);
    CHECK(kv_set(store, "", "empty key") == KV_EINVAL);
    CHECK(kv_set(store, NULL, "x") == KV_EINVAL);

    kv_destroy(store);
}

static void test_delete_and_exists(void)
{
    kv_store *store = kv_create(0);

    kv_set(store, "a", "1");
    kv_set(store, "b", "2");
    CHECK(kv_exists(store, "a"));
    CHECK(kv_delete(store, "a") == KV_OK);
    CHECK(!kv_exists(store, "a"));
    CHECK(kv_delete(store, "a") == KV_ENOTFOUND);
    CHECK(kv_count(store) == 1);

    kv_clear(store);
    CHECK(kv_count(store) == 0);
    CHECK(!kv_exists(store, "b"));

    kv_destroy(store);
}

static void test_rename(void)
{
    kv_store *store = kv_create(0);
    const char *value;

    kv_set(store, "old", "1");
    kv_set(store, "other", "2");
    CHECK(kv_rename(store, "old", "new") == KV_OK);
    CHECK(!kv_exists(store, "old"));
    CHECK(kv_get(store, "new", &value) == KV_OK);
    CHECK_STRING(value, "1");
    CHECK(kv_rename(store, "new", "other") == KV_OK); /* replaces "other" */
    CHECK(kv_get(store, "other", &value) == KV_OK);
    CHECK_STRING(value, "1");
    CHECK(kv_count(store) == 1);
    CHECK(kv_rename(store, "missing", "x") == KV_ENOTFOUND);
    CHECK(kv_rename(store, "other", "") == KV_EINVAL);
    CHECK(kv_rename(store, "other", "other") == KV_OK);

    kv_destroy(store);
}

static void test_resize_keeps_entries(void)
{
    kv_store *store = kv_create(4);
    size_t initial_capacity = kv_capacity(store);
    char key[32];
    char value[32];

    int all_set = 1;
    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof key, "key-%d", i);
        snprintf(value, sizeof value, "value-%d", i);
        if (kv_set(store, key, value) != KV_OK) {
            all_set = 0;
        }
    }

    CHECK(all_set);
    CHECK(kv_count(store) == 1000);
    CHECK(kv_capacity(store) > initial_capacity);

    int all_found = 1;
    for (int i = 0; i < 1000; i++) {
        const char *found = NULL;
        snprintf(key, sizeof key, "key-%d", i);
        snprintf(value, sizeof value, "value-%d", i);
        if (kv_get(store, key, &found) != KV_OK || strcmp(found, value) != 0) {
            all_found = 0;
        }
    }
    CHECK(all_found);

    kv_destroy(store);
}

static int count_visits(const char *key, const char *value, void *context)
{
    (void)key;
    (void)value;
    int *visits = context;
    return ++*visits == 2;
}

static void test_foreach_stops_early(void)
{
    kv_store *store = kv_create(0);
    kv_set(store, "x", "1");
    kv_set(store, "y", "2");
    kv_set(store, "z", "3");

    int visits = 0;
    CHECK(kv_foreach(store, count_visits, &visits) == 1);
    CHECK(visits == 2);

    kv_destroy(store);
}

static void test_persistence_round_trip(void)
{
    char path[512];
    work_path(path, sizeof path, "round_trip.kv");

    kv_store *original = kv_create(0);
    kv_set(original, "greeting", "hello world");
    kv_set(original, "multiline", "line one\nline two");
    kv_set(original, "empty", "");
    CHECK(kv_save(original, path) == KV_OK);

    kv_store *restored = kv_create(0);
    kv_set(restored, "stale", "should disappear");
    CHECK(kv_load(restored, path) == KV_OK);
    CHECK(kv_count(restored) == 3);
    CHECK(!kv_exists(restored, "stale"));

    const char *value = NULL;
    CHECK(kv_get(restored, "multiline", &value) == KV_OK);
    CHECK_STRING(value, "line one\nline two");
    CHECK(kv_get(restored, "empty", &value) == KV_OK);
    CHECK_STRING(value, "");

    kv_destroy(original);
    kv_destroy(restored);
    remove(path);
}

static void test_load_errors(void)
{
    char path[512];
    work_path(path, sizeof path, "corrupt.kv");

    kv_store *store = kv_create(0);
    kv_set(store, "keep", "me");

    CHECK(kv_load(store, "/nonexistent/directory/data.kv") == KV_ENOTFOUND);

    FILE *file = fopen(path, "wb");
    fputs("KVSTORE 1 2\n4 2\nkeepme\n", file);
    fclose(file);

    CHECK(kv_load(store, path) == KV_EFORMAT);
    CHECK(kv_count(store) == 1);
    CHECK(kv_exists(store, "keep"));

    kv_destroy(store);
    remove(path);
}

static void test_parser(void)
{
    command_line line;

    CHECK(command_parse("  SET  name   \"Ada Lovelace\" ", &line) == KV_OK);
    CHECK(line.argc == 3);
    CHECK_STRING(line.argv[0], "SET");
    CHECK_STRING(line.argv[1], "name");
    CHECK_STRING(line.argv[2], "Ada Lovelace");
    command_line_free(&line);

    CHECK(command_parse("SET note \"say \\\"hi\\\"\\n\"", &line) == KV_OK);
    CHECK_STRING(line.argv[2], "say \"hi\"\n");
    command_line_free(&line);

    CHECK(command_parse("SET blank \"\"", &line) == KV_OK);
    CHECK(line.argc == 3);
    CHECK_STRING(line.argv[2], "");
    command_line_free(&line);

    CHECK(command_parse("", &line) == KV_OK);
    CHECK(line.argc == 0);
    command_line_free(&line);

    CHECK(command_parse("SET key \"unterminated", &line) == KV_EINVAL);
    CHECK(command_parse("a b c d e f g h i", &line) == KV_EINVAL);
}

static char *run_commands(kv_store *store, const char *const *inputs, size_t input_count)
{
    FILE *out = tmpfile();
    command_context context = {store, NULL, out};

    for (size_t i = 0; i < input_count; i++) {
        command_line line;
        if (command_parse(inputs[i], &line) == KV_OK) {
            command_execute(&context, &line);
            command_line_free(&line);
        }
    }

    long size = ftell(out);
    char *output = calloc((size_t)size + 1, 1);
    rewind(out);
    if (fread(output, 1, (size_t)size, out) != (size_t)size) {
        output[0] = '\0';
    }
    fclose(out);
    return output;
}

static void test_command_execution(void)
{
    kv_store *store = kv_create(0);
    const char *const inputs[] = {
        "set fruit apple",
        "SET vegetable carrot",
        "GET fruit",
        "GET nothing",
        "EXISTS vegetable",
        "LEN vegetable",
        "LEN nothing",
        "APPEND vegetable s",
        "APPEND fruit pie",
        "KEYS",
        "DEL fruit nothing",
        "COUNT",
        "PING",
        "TOUCH fresh",
        "TOUCH fresh",
        "GET",
        "FLY away",
        "INCR counter",
        "INCR counter",
        "INCR vegetable",
    };

    char *output = run_commands(store, inputs, sizeof inputs / sizeof inputs[0]);
    CHECK_STRING(output,
                 "OK\n"
                 "OK\n"
                 "\"apple\"\n"
                 "(nil)\n"
                 "1\n"
                 "6\n"
                 "0\n"
                 "7\n"
                 "8\n"
                 "1) fruit\n"
                 "2) vegetable\n"
                 "1\n"
                 "1\n"
                 "PONG\n"
                 "1\n"
                 "0\n"
                 "ERR usage: GET <key>\n"
                 "ERR unknown command 'FLY'\n"
                 "1\n"
                 "2\n"
                 "ERR value is not an integer or out of range\n");

    free(output);
    kv_destroy(store);
}

static void test_touch(void)
{
    kv_store *store = kv_create(0);
    const char *value;
    int created = -1;

    CHECK(kv_touch(store, "k", &created) == KV_OK && created == 1);
    CHECK(kv_get(store, "k", &value) == KV_OK);
    CHECK_STRING(value, "");
    kv_set(store, "k", "v");
    CHECK(kv_touch(store, "k", &created) == KV_OK && created == 0);
    CHECK(kv_get(store, "k", &value) == KV_OK);
    CHECK_STRING(value, "v");
    CHECK(kv_touch(store, "", &created) == KV_EINVAL && created == 0);
    kv_destroy(store);
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        work_dir = argv[1];
    }

    test_set_get_overwrite();
    test_delete_and_exists();
    test_rename();
    test_touch();
    test_resize_keeps_entries();
    test_foreach_stops_early();
    test_persistence_round_trip();
    test_load_errors();
    test_parser();
    test_command_execution();

    printf("%d checks, %d failed\n", checks_run, checks_failed);
    return checks_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

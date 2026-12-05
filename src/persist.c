#include "persist.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PERSIST_MAGIC "KVSTORE"
#define PERSIST_VERSION 1u
#define PERSIST_MAX_FIELD_LENGTH ((size_t)1 << 24)

static int write_record(const char *key, const char *value, void *context)
{
    FILE *file = context;
    size_t key_length = strlen(key);
    size_t value_length = strlen(value);

    if (fprintf(file, "%zu %zu\n", key_length, value_length) < 0) {
        return 1;
    }
    if (fwrite(key, 1, key_length, file) != key_length) {
        return 1;
    }
    if (fwrite(value, 1, value_length, file) != value_length) {
        return 1;
    }
    return fputc('\n', file) == EOF;
}

static char *temporary_path_for(const char *path)
{
    static const char suffix[] = ".tmp";
    size_t length = strlen(path);
    char *temporary = malloc(length + sizeof suffix);
    if (temporary) {
        memcpy(temporary, path, length);
        memcpy(temporary + length, suffix, sizeof suffix);
    }
    return temporary;
}

kv_status kv_save(const kv_store *store, const char *path)
{
    if (!store || !path || *path == '\0') {
        return KV_EINVAL;
    }

    char *temporary = temporary_path_for(path);
    if (!temporary) {
        return KV_ENOMEM;
    }

    FILE *file = fopen(temporary, "wb");
    if (!file) {
        free(temporary);
        return KV_EIO;
    }

    int failed = fprintf(file, "%s %u %zu\n", PERSIST_MAGIC, PERSIST_VERSION, kv_count(store)) < 0;
    if (!failed) {
        failed = kv_foreach(store, write_record, file) != 0;
    }
    if (fclose(file) != 0) {
        failed = 1;
    }
    if (!failed && rename(temporary, path) != 0) {
        failed = 1;
    }
    if (failed) {
        remove(temporary);
    }

    free(temporary);
    return failed ? KV_EIO : KV_OK;
}

static char *read_field(FILE *file, size_t length)
{
    char *field = malloc(length + 1);
    if (!field) {
        return NULL;
    }
    if (fread(field, 1, length, file) != length || memchr(field, '\0', length) != NULL) {
        free(field);
        return NULL;
    }
    field[length] = '\0';
    return field;
}

static kv_status read_record(FILE *file, kv_store *target)
{
    size_t key_length;
    size_t value_length;

    if (fscanf(file, "%zu %zu", &key_length, &value_length) != 2 || fgetc(file) != '\n') {
        return KV_EFORMAT;
    }
    if (key_length == 0 || key_length > PERSIST_MAX_FIELD_LENGTH
        || value_length > PERSIST_MAX_FIELD_LENGTH) {
        return KV_EFORMAT;
    }

    char *key = read_field(file, key_length);
    char *value = key ? read_field(file, value_length) : NULL;
    kv_status status = KV_EFORMAT;

    if (key && value && fgetc(file) == '\n') {
        status = kv_exists(target, key) ? KV_EFORMAT : kv_set(target, key, value);
    }

    free(key);
    free(value);
    return status;
}

static kv_status read_store(FILE *file, kv_store *target)
{
    char magic[sizeof PERSIST_MAGIC];
    unsigned int version;
    size_t expected_count;

    if (fscanf(file, "%7s %u %zu", magic, &version, &expected_count) != 3
        || fgetc(file) != '\n') {
        return KV_EFORMAT;
    }
    if (strcmp(magic, PERSIST_MAGIC) != 0 || version != PERSIST_VERSION) {
        return KV_EFORMAT;
    }

    for (size_t i = 0; i < expected_count; i++) {
        kv_status status = read_record(file, target);
        if (status != KV_OK) {
            return status;
        }
    }

    if (fgetc(file) != EOF) {
        return KV_EFORMAT;
    }
    return ferror(file) ? KV_EIO : KV_OK;
}

static int copy_entry(const char *key, const char *value, void *context)
{
    return kv_set(context, key, value) != KV_OK;
}

kv_status kv_load(kv_store *store, const char *path)
{
    if (!store || !path || *path == '\0') {
        return KV_EINVAL;
    }

    FILE *file = fopen(path, "rb");
    if (!file) {
        return errno == ENOENT ? KV_ENOTFOUND : KV_EIO;
    }

    kv_store *staging = kv_create(0);
    if (!staging) {
        fclose(file);
        return KV_ENOMEM;
    }

    kv_status status = read_store(file, staging);
    fclose(file);

    if (status == KV_OK) {
        kv_clear(store);
        if (kv_foreach(staging, copy_entry, store) != 0) {
            status = KV_ENOMEM;
        }
    }

    kv_destroy(staging);
    return status;
}

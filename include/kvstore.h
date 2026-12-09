#ifndef KVSTORE_H
#define KVSTORE_H

#include <stddef.h>

typedef enum {
    KV_OK = 0,
    KV_ENOTFOUND,
    KV_ENOMEM,
    KV_EINVAL,
    KV_EIO,
    KV_EFORMAT
} kv_status;

typedef struct kv_store kv_store;

typedef int (*kv_visitor)(const char *key, const char *value, void *context);

kv_store *kv_create(size_t initial_capacity);
void kv_destroy(kv_store *store);

kv_status kv_set(kv_store *store, const char *key, const char *value);
kv_status kv_get(const kv_store *store, const char *key, const char **value);
kv_status kv_delete(kv_store *store, const char *key);
kv_status kv_rename(kv_store *store, const char *old_key, const char *new_key);
int kv_exists(const kv_store *store, const char *key);
/* Creates the key with an empty value when it is missing; *created (if given) tells which. */
kv_status kv_touch(kv_store *store, const char *key, int *created);

size_t kv_count(const kv_store *store);
size_t kv_capacity(const kv_store *store);
void kv_clear(kv_store *store);
int kv_foreach(const kv_store *store, kv_visitor visitor, void *context);

const char *kv_status_message(kv_status status);

#endif

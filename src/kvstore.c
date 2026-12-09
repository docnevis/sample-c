#include "kvstore.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define KV_MIN_CAPACITY 8
#define KV_MAX_LOAD_NUMERATOR 3
#define KV_MAX_LOAD_DENOMINATOR 4

typedef struct kv_entry {
    char *key;
    char *value;
    uint64_t hash;
    struct kv_entry *next;
} kv_entry;

struct kv_store {
    kv_entry **buckets;
    size_t capacity;
    size_t count;
};

static uint64_t hash_key(const char *key)
{
    uint64_t hash = 14695981039346656037ULL;
    for (const unsigned char *cursor = (const unsigned char *)key; *cursor; cursor++) {
        hash ^= *cursor;
        hash *= 1099511628211ULL;
    }
    return hash;
}

static char *duplicate_string(const char *source)
{
    size_t length = strlen(source) + 1;
    char *copy = malloc(length);
    if (copy) {
        memcpy(copy, source, length);
    }
    return copy;
}

static size_t round_up_capacity(size_t requested)
{
    size_t capacity = KV_MIN_CAPACITY;
    while (capacity < requested) {
        capacity <<= 1;
    }
    return capacity;
}

static void free_entry(kv_entry *entry)
{
    free(entry->key);
    free(entry->value);
    free(entry);
}

static kv_entry **find_slot(const kv_store *store, const char *key, uint64_t hash)
{
    kv_entry **slot = &store->buckets[hash & (store->capacity - 1)];
    while (*slot) {
        if ((*slot)->hash == hash && strcmp((*slot)->key, key) == 0) {
            return slot;
        }
        slot = &(*slot)->next;
    }
    return slot;
}

static int exceeds_load_factor(const kv_store *store, size_t count)
{
    return count * KV_MAX_LOAD_DENOMINATOR > store->capacity * KV_MAX_LOAD_NUMERATOR;
}

static kv_status resize(kv_store *store, size_t new_capacity)
{
    kv_entry **new_buckets = calloc(new_capacity, sizeof *new_buckets);
    if (!new_buckets) {
        return KV_ENOMEM;
    }

    for (size_t i = 0; i < store->capacity; i++) {
        kv_entry *entry = store->buckets[i];
        while (entry) {
            kv_entry *next = entry->next;
            size_t index = entry->hash & (new_capacity - 1);
            entry->next = new_buckets[index];
            new_buckets[index] = entry;
            entry = next;
        }
    }

    free(store->buckets);
    store->buckets = new_buckets;
    store->capacity = new_capacity;
    return KV_OK;
}

kv_store *kv_create(size_t initial_capacity)
{
    kv_store *store = malloc(sizeof *store);
    if (!store) {
        return NULL;
    }

    store->capacity = round_up_capacity(initial_capacity);
    store->count = 0;
    store->buckets = calloc(store->capacity, sizeof *store->buckets);
    if (!store->buckets) {
        free(store);
        return NULL;
    }
    return store;
}

void kv_clear(kv_store *store)
{
    if (!store) {
        return;
    }
    for (size_t i = 0; i < store->capacity; i++) {
        kv_entry *entry = store->buckets[i];
        while (entry) {
            kv_entry *next = entry->next;
            free_entry(entry);
            entry = next;
        }
        store->buckets[i] = NULL;
    }
    store->count = 0;
}

void kv_destroy(kv_store *store)
{
    if (!store) {
        return;
    }
    kv_clear(store);
    free(store->buckets);
    free(store);
}

kv_status kv_set(kv_store *store, const char *key, const char *value)
{
    if (!store || !key || !value || *key == '\0') {
        return KV_EINVAL;
    }

    uint64_t hash = hash_key(key);
    kv_entry **slot = find_slot(store, key, hash);

    if (*slot) {
        char *new_value = duplicate_string(value);
        if (!new_value) {
            return KV_ENOMEM;
        }
        free((*slot)->value);
        (*slot)->value = new_value;
        return KV_OK;
    }

    if (exceeds_load_factor(store, store->count + 1)) {
        kv_status status = resize(store, store->capacity * 2);
        if (status != KV_OK) {
            return status;
        }
        slot = find_slot(store, key, hash);
    }

    kv_entry *entry = malloc(sizeof *entry);
    if (!entry) {
        return KV_ENOMEM;
    }
    entry->key = duplicate_string(key);
    entry->value = duplicate_string(value);
    if (!entry->key || !entry->value) {
        free_entry(entry);
        return KV_ENOMEM;
    }
    entry->hash = hash;
    entry->next = NULL;

    *slot = entry;
    store->count++;
    return KV_OK;
}

kv_status kv_get(const kv_store *store, const char *key, const char **value)
{
    if (!store || !key || !value) {
        return KV_EINVAL;
    }

    kv_entry **slot = find_slot(store, key, hash_key(key));
    if (!*slot) {
        return KV_ENOTFOUND;
    }
    *value = (*slot)->value;
    return KV_OK;
}

kv_status kv_delete(kv_store *store, const char *key)
{
    if (!store || !key) {
        return KV_EINVAL;
    }

    kv_entry **slot = find_slot(store, key, hash_key(key));
    kv_entry *entry = *slot;
    if (!entry) {
        return KV_ENOTFOUND;
    }
    *slot = entry->next;
    free_entry(entry);
    store->count--;
    return KV_OK;
}

kv_status kv_rename(kv_store *store, const char *old_key, const char *new_key)
{
    if (!store || !old_key || !new_key || new_key[0] == '\0') {
        return KV_EINVAL;
    }

    const char *value;
    kv_status status = kv_get(store, old_key, &value);
    if (status != KV_OK || strcmp(old_key, new_key) == 0) {
        return status;
    }
    /* kv_set copies the value, so the old entry can be freed afterwards. */
    status = kv_set(store, new_key, value);
    if (status != KV_OK) {
        return status;
    }
    return kv_delete(store, old_key);
}

int kv_exists(const kv_store *store, const char *key)
{
    if (!store || !key) {
        return 0;
    }
    return *find_slot(store, key, hash_key(key)) != NULL;
}

kv_status kv_touch(kv_store *store, const char *key, int *created)
{
    kv_status status = KV_OK;

    if (created) {
        *created = 0;
    }
    if (!store || !key || !*key) {
        return KV_EINVAL;
    }
    if (!kv_exists(store, key)) {
        status = kv_set(store, key, "");
        if (created && status == KV_OK) {
            *created = 1;
        }
    }
    return status;
}

size_t kv_count(const kv_store *store)
{
    return store ? store->count : 0;
}

size_t kv_capacity(const kv_store *store)
{
    return store ? store->capacity : 0;
}

int kv_foreach(const kv_store *store, kv_visitor visitor, void *context)
{
    if (!store || !visitor) {
        return 0;
    }
    for (size_t i = 0; i < store->capacity; i++) {
        for (const kv_entry *entry = store->buckets[i]; entry; entry = entry->next) {
            int result = visitor(entry->key, entry->value, context);
            if (result != 0) {
                return result;
            }
        }
    }
    return 0;
}

const char *kv_status_message(kv_status status)
{
    switch (status) {
    case KV_OK:
        return "ok";
    case KV_ENOTFOUND:
        return "not found";
    case KV_ENOMEM:
        return "out of memory";
    case KV_EINVAL:
        return "invalid argument";
    case KV_EIO:
        return "input/output error";
    case KV_EFORMAT:
        return "malformed data file";
    }
    return "unknown error";
}

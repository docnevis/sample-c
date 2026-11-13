#ifndef PERSIST_H
#define PERSIST_H

#include "kvstore.h"

kv_status kv_save(const kv_store *store, const char *path);
kv_status kv_load(kv_store *store, const char *path);

#endif

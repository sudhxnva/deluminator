#pragma once

#include <stddef.h>

// Non-template helpers over one Preferences namespace, "deluminator".
bool storeLoadBytes(const char *key, void *out, size_t len);
bool storeSaveBytes(const char *key, const void *data, size_t len);
void storeClear(const char *key);

// Returns false unless the stored blob is exactly sizeof(R).
template <class R> bool storeLoad(const char *key, R &out) { return storeLoadBytes(key, &out, sizeof(R)); }
template <class R> bool storeSave(const char *key, const R &rec) { return storeSaveBytes(key, &rec, sizeof(R)); }

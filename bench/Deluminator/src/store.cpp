#include "store.h"

#include <Preferences.h>

namespace {
constexpr const char *Namespace = "deluminator";
}

bool storeLoadBytes(const char *key, void *out, size_t len) {
    Preferences prefs;
    if (!prefs.begin(Namespace, true)) {
        return false;
    }
    const bool ok = prefs.getBytesLength(key) == len && prefs.getBytes(key, out, len) == len;
    prefs.end();
    return ok;
}

bool storeSaveBytes(const char *key, const void *data, size_t len) {
    Preferences prefs;
    if (!prefs.begin(Namespace, false)) {
        return false;
    }
    const bool ok = prefs.putBytes(key, data, len) == len;
    prefs.end();
    return ok;
}

void storeClear(const char *key) {
    Preferences prefs;
    if (!prefs.begin(Namespace, false)) {
        return;
    }
    prefs.remove(key);
    prefs.end();
}

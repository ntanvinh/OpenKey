//
//  AIKeyStore.cpp
//  VOpenKey AI, Linux
//
//  The calls wait in a loop of their own and never block: the keyring may ask for its password in a window, and what is typed there
//  comes through the input method, which is this process.
//
#include "AIKeyStore.h"
#include "App.h"
#include <libsecret/secret.h>
#include <set>

namespace {

std::set<std::string> g_stored;

const SecretSchema* schema() {
    static const SecretSchema schema = {VOK_APP_ID ".ai", SECRET_SCHEMA_NONE, {{"provider", SECRET_SCHEMA_ATTRIBUTE_STRING}, {NULL, SECRET_SCHEMA_ATTRIBUTE_STRING}},
                                        0, 0, 0, 0, 0, 0, 0, 0};
    return &schema;
}

struct Call {
    GMainLoop* loop;
    GAsyncResult* result;
};

void arrived(GObject*, GAsyncResult* result, gpointer data) {
    Call* call = (Call*)data;
    call->result = (GAsyncResult*)g_object_ref(result);
    g_main_loop_quit(call->loop);
}

GAsyncResult* wait(Call& call) {
    g_main_loop_run(call.loop);
    g_main_loop_unref(call.loop);
    return call.result;
}

} // namespace

namespace AIKeyStore {

void refresh() {
    GHashTable* any = g_hash_table_new(g_str_hash, g_str_equal);
    secret_password_searchv(schema(), any, SECRET_SEARCH_ALL, NULL, [](GObject*, GAsyncResult* result, gpointer) {
        GError* error = NULL;
        GList* items = secret_password_search_finish(result, &error);
        if (error) {
            g_error_free(error);
            return;
        }
        std::set<std::string> stored;
        for (GList* one = items; one; one = one->next) {
            GHashTable* attributes = secret_retrievable_get_attributes(SECRET_RETRIEVABLE(one->data));
            const gchar* provider = (const gchar*)g_hash_table_lookup(attributes, "provider");
            if (provider)
                stored.insert(provider);
            g_hash_table_unref(attributes);
        }
        g_list_free_full(items, g_object_unref);
        if (stored != g_stored) {
            g_stored = stored;
            App::changed();
        }
    }, NULL);
    g_hash_table_unref(any);
}

std::string keyForProvider(const std::string& providerId) {
    if (!g_stored.count(providerId))
        return std::string();
    Call call = {g_main_loop_new(NULL, FALSE), NULL};
    secret_password_lookup(schema(), NULL, arrived, &call, "provider", providerId.c_str(), NULL);
    GAsyncResult* result = wait(call);
    GError* error = NULL;
    gchar* secret = secret_password_lookup_finish(result, &error);
    g_object_unref(result);
    g_clear_error(&error);
    std::string key = secret ? secret : "";
    secret_password_free(secret);
    return key;
}

bool hasKeyForProvider(const std::string& providerId) {
    return g_stored.count(providerId) != 0;
}

bool setKeyForProvider(const std::string& providerId, const std::string& key) {
    Call call = {g_main_loop_new(NULL, FALSE), NULL};
    GError* error = NULL;
    bool ok;
    if (key.empty()) {
        secret_password_clear(schema(), NULL, arrived, &call, "provider", providerId.c_str(), NULL);
        GAsyncResult* result = wait(call);
        secret_password_clear_finish(result, &error);
        g_object_unref(result);
        ok = error == NULL;
        if (ok)
            g_stored.erase(providerId);
    } else {
        std::string label = VOK_APP_NAME " - API key (" + providerId + ")";
        secret_password_store(schema(), SECRET_COLLECTION_DEFAULT, label.c_str(), key.c_str(), NULL, arrived, &call, "provider", providerId.c_str(), NULL);
        GAsyncResult* result = wait(call);
        ok = secret_password_store_finish(result, &error) != FALSE;
        g_object_unref(result);
        if (ok)
            g_stored.insert(providerId);
    }
    g_clear_error(&error);
    App::changed();
    return ok;
}

} // namespace AIKeyStore

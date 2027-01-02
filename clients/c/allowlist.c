#include "allowlist.h"
#include <curl/curl.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>

#define LIMIT (512u * 1024u)
#define ENDPOINT "https://api.github.com/repos/KernGameStudio/KernSponsor/contents/allowlist.json?ref=main"

void kern_free(KernAllowlist *list) {
    json_decref((json_t *)list->storage);
    free(list->apps);
    *list = (KernAllowlist){0};
}

static int valid_package(const char *pkg) {
    if (!pkg || !*pkg || strlen(pkg) > 255 || *pkg == '.') return 0;
    for (; *pkg; ++pkg) {
        if (*pkg == '.') {
            if (pkg[1] == '.' || !pkg[1]) return 0;
        } else if (!((*pkg >= 'a' && *pkg <= 'z') || (*pkg >= 'A' && *pkg <= 'Z') ||
                     (*pkg >= '0' && *pkg <= '9') || *pkg == '-' || *pkg == '_')) return 0;
    }
    return 1;
}

static int timestamp(const char *s) {
    if (!s || strlen(s) < 20) return 0;
    const char *pattern = "0000-00-00T00:00:00";
    for (size_t i = 0; i < 19; ++i) {
        if (pattern[i] == '0' ? (s[i] < '0' || s[i] > '9') : s[i] != pattern[i]) return 0;
    }
    const char *end = s + 19;
    if (*end == '.') {
        ++end;
        if (*end < '0' || *end > '9') return 0;
        while (*end >= '0' && *end <= '9') ++end;
    }
    if (strcmp(end, "Z")) return 0;
    int year = atoi(s), month = atoi(s+5), day = atoi(s+8);
    int leap = year%4 == 0 && (year%100 != 0 || year%400 == 0);
    int days[] = {0,31,28+leap,31,30,31,30,31,31,30,31,30,31};
    return month >= 1 && month <= 12 && day >= 1 && day <= days[month] &&
           atoi(s+11) < 24 && atoi(s+14) < 60 && atoi(s+17) < 60;
}

static int optional(json_t *item, const char *key, const char **out) {
    json_t *field = json_object_get(item, key);
    *out = json_string_value(field);
    return !field || *out != NULL;
}

static int read_app(json_t *item, json_t *seen, KernApp *out) {
    out->package = json_string_value(json_object_get(item, "package"));
    const char *status = json_string_value(json_object_get(item, "status"));
    if (!valid_package(out->package) || !status || json_object_get(seen, out->package) ||
        json_object_set(seen, out->package, json_true())) return 0;
    if (!strcmp(status, "active")) out->status = KERN_ACTIVE;
    else if (!strcmp(status, "revoked")) out->status = KERN_REVOKED;
    else return 0;
    json_t *astrobox = json_object_get(item, "Astrobox");
    json_t *six_one = json_object_get(item, "SixOne");
    if ((astrobox && !json_is_boolean(astrobox)) || (six_one && !json_is_boolean(six_one))) return 0;
    out->astrobox = json_is_true(astrobox);
    out->six_one = json_is_true(six_one);
    return optional(item, "name", &out->name) && optional(item, "author", &out->author) &&
        optional(item, "note", &out->note) && optional(item, "revoked_at", &out->revoked_at) &&
        (!out->revoked_at || timestamp(out->revoked_at));
}

int kern_parse(const char *json, size_t size, KernAllowlist *out) {
    if (!out || !json || size > LIMIT) return -1;
    json_t *root = json_loadb(json, size, JSON_REJECT_DUPLICATES, NULL);
    json_t *seen = json_object();
    json_t *apps = json_object_get(root, "apps");
    KernAllowlist tmp = {.schema = 1, .storage = root};
    int status = -1;
    tmp.updated_at = json_string_value(json_object_get(root, "updated_at"));
    if (!seen || json_integer_value(json_object_get(root, "schema")) != 1 ||
        !timestamp(tmp.updated_at) || !json_is_array(apps)) goto done;
    tmp.count = json_array_size(apps);
    if (tmp.count && !(tmp.apps = calloc(tmp.count, sizeof *tmp.apps))) goto done;
    size_t i;
    json_t *item;
    json_array_foreach(apps, i, item) {
        if (!read_app(item, seen, &tmp.apps[i])) goto done;
    }
    *out = tmp;
    status = 0;
done:
    if (status) kern_free(&tmp);
    json_decref(seen);
    return status;
}

bool kern_allows_submission(const KernAllowlist *list, const char *package, bool is_paid_kern) {
    if (!is_paid_kern) return true;
    if (!list || !package) return false;
    for (size_t i = 0; i < list->count; ++i)
        if (!strcmp(package, list->apps[i].package)) return list->apps[i].status == KERN_ACTIVE;
    return false;
}

typedef struct { char *data; size_t len; } Buffer;

static size_t receive(char *p, size_t size, size_t count, void *ctx) {
    Buffer *buf = ctx;
    if (!size || count > (LIMIT - buf->len) / size) return 0;
    size_t bytes = size * count;
    memcpy(buf->data + buf->len, p, bytes);
    buf->len += bytes;
    return bytes;
}

int kern_fetch(KernAllowlist *out) {
    CURL *curl = curl_easy_init();
    if (!curl) return -1;
    Buffer buf = {malloc(LIMIT), 0};
    long code = 0;
    int status = -1;
    struct curl_slist *headers = curl_slist_append(NULL, "Accept: application/vnd.github.raw+json");
    if (out && headers && buf.data &&
        curl_easy_setopt(curl, CURLOPT_URL, ENDPOINT) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "KernSponsor/1.0") == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf) == CURLE_OK &&
        curl_easy_perform(curl) == CURLE_OK &&
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code) == CURLE_OK && code == 200)
        status = kern_parse(buf.data, buf.len, out);
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    free(buf.data);
    return status;
}

#include "whitelist.h"
#include <curl/curl.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>

#define LIMIT (512u * 1024u)
#define ENDPOINT "https://api.github.com/repos/KernGameStudio/KernSponsor/contents/whitelist.json?ref=main"

void kern_free(KernWhitelist *list) {
    free(list->items);
    *list = (KernWhitelist){0};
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

static int valid_name(const char *name) {
    if (!name || !*name || strlen(name) > 256) return 0;
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p)
        if (*p < 32 || *p == 127) return 0;

    /* 与 Rust 的 Unicode 首尾空白检查一致，内部空格保留。 */
    const char *spaces[] = {" ", "\xc2\x85", "\u00a0", "\u1680", "\u2000", "\u2001",
        "\u2002", "\u2003", "\u2004", "\u2005", "\u2006", "\u2007", "\u2008",
        "\u2009", "\u200a", "\u2028", "\u2029", "\u202f", "\u205f", "\u3000"};
    size_t len = strlen(name);
    for (size_t i = 0; i < sizeof spaces / sizeof *spaces; ++i) {
        size_t n = strlen(spaces[i]);
        if (len >= n && (!memcmp(name, spaces[i], n) ||
                         !memcmp(name + len - n, spaces[i], n))) return 0;
    }
    return 1;
}

int kern_parse(const char *json, size_t size, KernWhitelist *out) {
    if (!out || !json || size > LIMIT) return -1;
    json_t *root = json_loadb(json, size, JSON_REJECT_DUPLICATES, NULL);
    json_t *seen = json_object();
    KernWhitelist tmp = {0};
    int status = -1;
    if (!json_is_array(root) || !seen) goto done;
    tmp.count = json_array_size(root);
    if (tmp.count && !(tmp.items = calloc(tmp.count, sizeof *tmp.items))) goto done;
    size_t i;
    json_t *item;
    json_array_foreach(root, i, item) {
        const char *pkg = json_string_value(json_object_get(item, "package"));
        const char *name = json_string_value(json_object_get(item, "creator"));
        if (json_object_size(item) != 2 || !valid_package(pkg) || !valid_name(name) ||
            json_object_get(seen, pkg) || json_object_set(seen, pkg, json_true())) goto done;
        strcpy(tmp.items[i].package, pkg);
        strcpy(tmp.items[i].creator, name);
    }
    *out = tmp;
    status = 0;
done:
    if (status) kern_free(&tmp);
    json_decref(root);
    json_decref(seen);
    return status;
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

int kern_fetch(KernWhitelist *out) {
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

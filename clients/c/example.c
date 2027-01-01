#include "whitelist.h"
#include <curl/curl.h>
#include <stdio.h>

int main(void) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 1;
    KernWhitelist list = {0};
    int failed = kern_fetch(&list);
    if (failed) {
        fprintf(stderr, "Whitelist unavailable\n");
    } else {
        printf("%zu entries\n", list.count);
        for (size_t i = 0; i < list.count; ++i)
            printf("%s\t%s\n", list.items[i].package, list.items[i].creator);
    }
    kern_free(&list);
    curl_global_cleanup();
    return failed ? 1 : 0;
}

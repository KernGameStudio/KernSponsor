#include "allowlist.h"
#include <curl/curl.h>
#include <stdio.h>

int main(void) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 1;
    KernAllowlist list = {0};
    int failed = kern_fetch(&list);
    if (failed) {
        fprintf(stderr, "Allowlist unavailable\n");
    } else {
        printf("%s, %zu entries\n", list.updated_at, list.count);
        for (size_t i = 0; i < list.count; ++i)
            printf("%s\t%s\n", list.apps[i].package,
                   list.apps[i].status == KERN_ACTIVE ? "active" : "revoked");
        printf("Paid example eligible: %d\n", kern_allows_submission(&list, "com.example.game1", true));
    }
    kern_free(&list);
    curl_global_cleanup();
    return failed ? 1 : 0;
}

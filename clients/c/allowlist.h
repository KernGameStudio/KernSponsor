#ifndef KERN_SPONSOR_H
#define KERN_SPONSOR_H
#include <stdbool.h>
#include <stddef.h>

typedef enum { KERN_REVOKED, KERN_ACTIVE } KernStatus;
typedef struct {
    const char *package;
    KernStatus status;
    const char *name, *author, *revoked_at, *note;
    bool astrobox, six_one;
} KernApp;

typedef struct {
    int schema;
    const char *updated_at;
    KernApp *apps;
    size_t count;
    void *storage;
} KernAllowlist;

/* 调用前初始化 libcurl。成功返回 0，所有字段由 kern_free 统一释放。 */
int kern_fetch(KernAllowlist *out);
int kern_parse(const char *json, size_t size, KernAllowlist *out);
bool kern_allows_submission(const KernAllowlist *list, const char *package, bool is_paid_kern);
void kern_free(KernAllowlist *list);
#endif

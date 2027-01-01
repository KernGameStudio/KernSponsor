#ifndef KERN_SPONSOR_H
#define KERN_SPONSOR_H

#include <stddef.h>

typedef struct {
    char package[256];
    char creator[257];
} KernSponsor;

typedef struct {
    KernSponsor *items;
    size_t count;
} KernWhitelist;

/* 调用前初始化 libcurl。成功返回 0，结果由 kern_free 释放。 */
int kern_fetch(KernWhitelist *out);
int kern_parse(const char *json, size_t size, KernWhitelist *out);
void kern_free(KernWhitelist *list);

#endif

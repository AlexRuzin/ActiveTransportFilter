#include <ntddk.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel_shim.h"

#define SHIM_POOL_MAGIC                 0x4c4f4f50
#define SHIM_GUARD_SIZE                 16
#define SHIM_GUARD_BYTE                 0xfd
#define SHIM_UNINITIALIZED_BYTE         0xcd
#define SHIM_FREED_BYTE                 0xdd

//
// Precedes each allocation. Aligned like the real pool, to 16 bytes
//
typedef struct _shim_pool_header {
    DECLSPEC_ALIGN(16) SIZE_T   size;
    ULONG                       magic;
    ULONG                       tag;
} SHIM_POOL_HEADER;

static size_t allocationsUntilFailure = SHIM_ALLOC_NEVER_FAIL;
static size_t liveAllocations = 0;
static size_t poolErrors = 0;
static POOL_TYPE lastPoolType = NonPagedPool;
static CHAR lastDbgPrint[512] = { 0 };

VOID ShimReset(VOID)
{
    allocationsUntilFailure = SHIM_ALLOC_NEVER_FAIL;
    liveAllocations = 0;
    poolErrors = 0;
    lastPoolType = NonPagedPool;
    lastDbgPrint[0] = '\0';
}

VOID ShimFailAllocationsAfter(size_t n)
{
    allocationsUntilFailure = n;
}

size_t ShimGetLiveAllocations(VOID)
{
    return liveAllocations;
}

size_t ShimGetPoolErrors(VOID)
{
    return poolErrors;
}

POOL_TYPE ShimGetLastPoolType(VOID)
{
    return lastPoolType;
}

const CHAR *ShimGetLastDbgPrint(VOID)
{
    return lastDbgPrint;
}

VOID *ExAllocatePoolWithTag(POOL_TYPE poolType, SIZE_T size, ULONG tag)
{
    if (allocationsUntilFailure == 0) {
        return NULL;
    }

    if (allocationsUntilFailure != SHIM_ALLOC_NEVER_FAIL) {
        allocationsUntilFailure--;
    }

    SHIM_POOL_HEADER *header = (SHIM_POOL_HEADER *)malloc(sizeof(SHIM_POOL_HEADER) + size + SHIM_GUARD_SIZE);
    if (!header) {
        return NULL;
    }

    header->size = size;
    header->magic = SHIM_POOL_MAGIC;
    header->tag = tag;

    // Real pool memory is not zeroed, so fill it with garbage
    UINT8 *data = (UINT8 *)(header + 1);
    memset(data, SHIM_UNINITIALIZED_BYTE, size);
    memset(data + size, SHIM_GUARD_BYTE, SHIM_GUARD_SIZE);

    liveAllocations++;
    lastPoolType = poolType;

    return data;
}

VOID ExFreePoolWithTag(VOID *p, ULONG tag)
{
    if (!p) {
        poolErrors++;
        return;
    }

    SHIM_POOL_HEADER *header = (SHIM_POOL_HEADER *)p - 1;
    if (header->magic != SHIM_POOL_MAGIC) {
        poolErrors++;
        return;
    }

    if (header->tag != tag) {
        poolErrors++;
    }

    const UINT8 *guard = (const UINT8 *)p + header->size;
    for (size_t i = 0; i < SHIM_GUARD_SIZE; i++) {
        if (guard[i] != SHIM_GUARD_BYTE) {
            poolErrors++;
            break;
        }
    }

    memset(p, SHIM_FREED_BYTE, header->size);
    header->magic = 0;
    free(header);

    liveAllocations--;
}

ULONG DbgPrintEx(ULONG componentId, ULONG level, const CHAR *format, ...)
{
    UNREFERENCED_PARAMETER(componentId);
    UNREFERENCED_PARAMETER(level);

    va_list args;
    va_start(args, format);
    vsnprintf(lastDbgPrint, sizeof(lastDbgPrint), format, args);
    va_end(args);

    return 0;
}

//EOF

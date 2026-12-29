#pragma once

//
// User-mode stand-in for the WDK's ntddk.h, so that driver sources can be compiled into the test executable
//  This directory comes first in the include path. Only what the tested driver files use is defined here
//

#define WIN32_LEAN_AND_MEAN
#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS

#include <winternl.h>
#include <ntstatus.h>

//
// Pool allocator, implemented in kernel_shim.c
//
typedef enum _shim_pool_type {
    NonPagedPool,
    PagedPool
} POOL_TYPE;

VOID *ExAllocatePoolWithTag(POOL_TYPE poolType, SIZE_T size, ULONG tag);
VOID ExFreePoolWithTag(VOID *p, ULONG tag);

//
// Debug output. KdPrint is dropped, DbgPrintEx is captured (see ShimGetLastDbgPrint)
//
#define DPFLTR_IHVDRIVER_ID             77
#define DPFLTR_INFO_LEVEL               3

#define KdPrint(x)                      ((void)0)

ULONG DbgPrintEx(ULONG componentId, ULONG level, const CHAR *format, ...);

//EOF

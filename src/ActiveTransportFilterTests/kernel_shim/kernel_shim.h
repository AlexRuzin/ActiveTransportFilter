#pragma once

#include <ntddk.h>

//
// Controls and counters for the fake kernel pool. Used by the tests, not by the driver sources
//

// Never fail an allocation
#define SHIM_ALLOC_NEVER_FAIL           ((size_t)-1)

//
// Reset all counters before a test
//
VOID ShimReset(VOID);

//
// Let the next n allocations succeed, and fail every one after that
//
VOID ShimFailAllocationsAfter(size_t n);

//
// Number of allocations that have not been freed
//
size_t ShimGetLiveAllocations(VOID);

//
// Number of pool errors: bad frees, wrong tags, buffer overruns
//
size_t ShimGetPoolErrors(VOID);

//
// Pool type of the most recent successful allocation
//
POOL_TYPE ShimGetLastPoolType(VOID);

//
// The last message sent to DbgPrintEx, or an empty string
//
const CHAR *ShimGetLastDbgPrint(VOID);

//EOF

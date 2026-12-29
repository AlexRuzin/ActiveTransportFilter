#pragma once

#include <ntddk.h>
#include <inaddr.h>

#include "kernel_shim/kernel_shim.h"

typedef VOID (*TEST_FUNCTION)(VOID);

typedef struct _test_case {
    const CHAR                  *name;
    TEST_FUNCTION               function;
} TEST_CASE;

#define TEST_ENTRY(function)    { #function, function }

//
// Record a failure for the current test, in the format that MSBuild shows in the error list
//
VOID TestFail(const CHAR *file, int line, const CHAR *condition);

// Record a failure and continue
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            TestFail(__FILE__, __LINE__, #condition); \
        } \
    } while (0)

// Record a failure and leave the test function
#define REQUIRE(condition) \
    do { \
        if (!(condition)) { \
            TestFail(__FILE__, __LINE__, #condition); \
            return; \
        } \
    } while (0)

//
// Build an address in the byte order that WFP and DeviceConfigService use, i.e. 10.0.2.1 is 0x0a000201
//
struct in_addr TestMakeIp(UINT8 a, UINT8 b, UINT8 c, UINT8 d);

//
// One list for each test_*.c file, terminated by an entry with a NULL function
//
extern const TEST_CASE memTests[];
extern const TEST_CASE ipv4TrieTests[];
extern const TEST_CASE configTests[];
extern const TEST_CASE filterTests[];

//EOF

#include "test.h"

#include "../ActiveTransportFilter/mem.h"

static BOOLEAN IsZeroed(const UINT8 *p, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        if (p[i] != 0) {
            return FALSE;
        }
    }

    return TRUE;
}

static VOID MemNonPagedIsZeroed(VOID)
{
    UINT8 *p = AtfMallocNP(100);
    REQUIRE(p != NULL);

    CHECK(ShimGetLastPoolType() == NonPagedPool);
    CHECK(IsZeroed(p, 100));

    AtfFreeNP(p);
}

static VOID MemPagedIsZeroed(VOID)
{
    UINT8 *p = AtfMallocPP(100);
    REQUIRE(p != NULL);

    CHECK(ShimGetLastPoolType() == PagedPool);
    CHECK(IsZeroed(p, 100));

    AtfFreePP(p);
}

// The callouts can run at DISPATCH_LEVEL, so the default allocator must never return paged memory
static VOID MemDefaultIsNonPaged(VOID)
{
    VOID *p = ATF_MALLOC(1);
    REQUIRE(p != NULL);

    CHECK(ShimGetLastPoolType() == NonPagedPool);

    ATF_FREE(p);
}

static VOID MemZeroSizeAndNull(VOID)
{
    CHECK(AtfMallocNP(0) == NULL);
    CHECK(AtfMallocPP(0) == NULL);

    AtfFreeNP(NULL);
    AtfFreePP(NULL);
}

static VOID MemOutOfMemory(VOID)
{
    ShimFailAllocationsAfter(0);

    CHECK(AtfMallocNP(1) == NULL);
    CHECK(AtfMallocPP(1) == NULL);
}

const TEST_CASE memTests[] = {
    TEST_ENTRY(MemNonPagedIsZeroed),
    TEST_ENTRY(MemPagedIsZeroed),
    TEST_ENTRY(MemDefaultIsNonPaged),
    TEST_ENTRY(MemZeroSizeAndNull),
    TEST_ENTRY(MemOutOfMemory),
    { NULL, NULL }
};

//EOF

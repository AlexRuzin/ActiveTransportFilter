#include "test.h"

#include "../ActiveTransportFilter/ipv4_trie.h"

static VOID TrieBadParameters(VOID)
{
    const struct in_addr ip = TestMakeIp(10, 0, 2, 1);

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);

    CHECK(AtfIpv4TrieInsertPool(NULL, &ip, 1) == ATF_BAD_PARAMETERS);
    CHECK(AtfIpv4TrieInsertPool(ctx, NULL, 1) == ATF_BAD_PARAMETERS);
    CHECK(AtfIpv4TrieInsertPool(ctx, &ip, 0) == ATF_BAD_PARAMETERS);
    CHECK(!AtfIpv4TrieSearch(NULL, ip));

    AtfIpv4TrieFree(&ctx);
}

static VOID TrieEmptyFindsNothing(VOID)
{
    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);

    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(10, 0, 2, 1)));
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(0, 0, 0, 0)));

    AtfIpv4TrieFree(&ctx);
}

static VOID TrieFindsOnlyExactMatch(VOID)
{
    const struct in_addr ip = TestMakeIp(10, 0, 2, 1);

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);
    CHECK(AtfIpv4TrieInsertPool(ctx, &ip, 1) == ATF_ERROR_OK);

    CHECK(AtfIpv4TrieSearch(ctx, ip));

    // One octet differs
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(11, 0, 2, 1)));
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(10, 1, 2, 1)));
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(10, 0, 3, 1)));
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(10, 0, 2, 2)));

    // Same octets, reversed
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(1, 2, 0, 10)));

    AtfIpv4TrieFree(&ctx);
}

// The path must be 10 -> 0 -> 2 -> 1, network octets first
static VOID TrieStartsWithFirstOctet(VOID)
{
    const struct in_addr ip = TestMakeIp(10, 0, 2, 1);

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);
    CHECK(AtfIpv4TrieInsertPool(ctx, &ip, 1) == ATF_ERROR_OK);

    static const UINT8 octets[] = { 10, 0, 2 };

    VOID **node = ctx->root;
    for (size_t i = 0; i < ARRAYSIZE(octets) && node != NULL; i++) {
        node = node[octets[i]];
    }

    CHECK(node != NULL);
    if (node != NULL) {
        CHECK(node[1] == ipEndMarker);
    }

    AtfIpv4TrieFree(&ctx);
}

// A full /24 shares one path, so it needs three nodes besides the root
static VOID TrieNeighboursShareNodes(VOID)
{
    struct in_addr pool[256];
    for (size_t i = 0; i < ARRAYSIZE(pool); i++) {
        pool[i] = TestMakeIp(203, 0, 113, (UINT8)i);
    }

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);
    CHECK(AtfIpv4TrieInsertPool(ctx, pool, ARRAYSIZE(pool)) == ATF_ERROR_OK);

    CHECK(ctx->totalTrieSize == 3 * IPV4_TRIE_NODE_SIZE);
    CHECK(ctx->totalNumOfIps == ARRAYSIZE(pool));

    for (size_t i = 0; i < ARRAYSIZE(pool); i++) {
        CHECK(AtfIpv4TrieSearch(ctx, pool[i]));
        CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(203, 0, 114, (UINT8)i)));
    }

    AtfIpv4TrieFree(&ctx);
}

// Index 0 and 255 are the ends of a node. Freeing must reach both
static VOID TrieLowestAndHighestOctets(VOID)
{
    const struct in_addr pool[] = {
        TestMakeIp(0, 0, 0, 0),
        TestMakeIp(255, 255, 255, 255),
        TestMakeIp(0, 255, 0, 255),
        TestMakeIp(255, 0, 255, 0)
    };

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);
    CHECK(AtfIpv4TrieInsertPool(ctx, pool, ARRAYSIZE(pool)) == ATF_ERROR_OK);

    for (size_t i = 0; i < ARRAYSIZE(pool); i++) {
        CHECK(AtfIpv4TrieSearch(ctx, pool[i]));
    }

    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(255, 255, 255, 0)));
    CHECK(!AtfIpv4TrieSearch(ctx, TestMakeIp(0, 0, 0, 255)));

    AtfIpv4TrieFree(&ctx);
}

static VOID TrieDuplicatesAddNoNodes(VOID)
{
    const struct in_addr ip = TestMakeIp(10, 0, 2, 1);

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);

    CHECK(AtfIpv4TrieInsertPool(ctx, &ip, 1) == ATF_ERROR_OK);
    const size_t trieSize = ctx->totalTrieSize;

    CHECK(AtfIpv4TrieInsertPool(ctx, &ip, 1) == ATF_ERROR_OK);
    CHECK(ctx->totalTrieSize == trieSize);
    CHECK(AtfIpv4TrieSearch(ctx, ip));

    AtfIpv4TrieFree(&ctx);
}

static VOID TrieSecondPoolKeepsFirst(VOID)
{
    const struct in_addr first = TestMakeIp(10, 0, 2, 1);
    const struct in_addr second = TestMakeIp(10, 0, 3, 1);

    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);

    CHECK(AtfIpv4TrieInsertPool(ctx, &first, 1) == ATF_ERROR_OK);
    CHECK(AtfIpv4TrieInsertPool(ctx, &second, 1) == ATF_ERROR_OK);

    CHECK(AtfIpv4TrieSearch(ctx, first));
    CHECK(AtfIpv4TrieSearch(ctx, second));

    AtfIpv4TrieFree(&ctx);
}

static VOID TrieAllocOutOfMemory(VOID)
{
    // Context and root node
    for (size_t i = 0; i < 2; i++) {
        IPV4_TRIE_CTX *ctx = NULL;

        ShimFailAllocationsAfter(i);
        CHECK(AtfIpv4TrieAllocCtx(&ctx) == ATF_NO_MEMORY_AVAILABLE);
        CHECK(ctx == NULL);
        CHECK(ShimGetLiveAllocations() == 0);
    }
}

// A partly inserted address must not match, and must still be freed
static VOID TrieInsertOutOfMemory(VOID)
{
    const struct in_addr ip = TestMakeIp(10, 0, 2, 1);

    for (size_t i = 0; i < 3; i++) {
        IPV4_TRIE_CTX *ctx = NULL;
        ShimFailAllocationsAfter(SHIM_ALLOC_NEVER_FAIL);
        REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);

        ShimFailAllocationsAfter(i);
        CHECK(AtfIpv4TrieInsertPool(ctx, &ip, 1) == ATF_NO_MEMORY_AVAILABLE);
        CHECK(!AtfIpv4TrieSearch(ctx, ip));

        AtfIpv4TrieFree(&ctx);
        CHECK(ShimGetLiveAllocations() == 0);
    }
}

static VOID TrieFreeClearsPointer(VOID)
{
    IPV4_TRIE_CTX *ctx = NULL;
    REQUIRE(AtfIpv4TrieAllocCtx(&ctx) == ATF_ERROR_OK);

    AtfIpv4TrieFree(&ctx);
    CHECK(ctx == NULL);

    // Must not do anything
    AtfIpv4TrieFree(&ctx);
    AtfIpv4TrieFree(NULL);
}

const TEST_CASE ipv4TrieTests[] = {
    TEST_ENTRY(TrieBadParameters),
    TEST_ENTRY(TrieEmptyFindsNothing),
    TEST_ENTRY(TrieFindsOnlyExactMatch),
    TEST_ENTRY(TrieStartsWithFirstOctet),
    TEST_ENTRY(TrieNeighboursShareNodes),
    TEST_ENTRY(TrieLowestAndHighestOctets),
    TEST_ENTRY(TrieDuplicatesAddNoNodes),
    TEST_ENTRY(TrieSecondPoolKeepsFirst),
    TEST_ENTRY(TrieAllocOutOfMemory),
    TEST_ENTRY(TrieInsertOutOfMemory),
    TEST_ENTRY(TrieFreeClearsPointer),
    { NULL, NULL }
};

//EOF

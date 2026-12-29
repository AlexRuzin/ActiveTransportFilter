#include "test.h"

#include "../ActiveTransportFilter/config.h"

//
// About 10KB, and the tests run one at a time, so there is no need to put it on the stack
//
static USER_DRIVER_FILTER_TRANSPORT_DATA data;

//
// The smallest config that the driver accepts, with two blacklisted addresses
//
static VOID MakeValidData(VOID)
{
    RtlZeroMemory(&data, sizeof(data));

    data.magic = FILTER_TRANSPORT_MAGIC;
    data.size = sizeof(data);
    data.enableLayerIpv4TcpInbound = TRUE;
    data.ipv4BlocklistAction = ACTION_ALERT;
    data.numOfIpv4Addresses = 2;
    data.ipv4BlackList[0] = TestMakeIp(10, 0, 2, 1);
    data.ipv4BlackList[1] = TestMakeIp(203, 0, 113, 5);
}

static VOID CheckDataIsRejected(VOID)
{
    CONFIG_CTX *ctx = NULL;

    CHECK(AtfAllocDefaultConfig(&data, &ctx) == ATF_CORRUPT_CONFIG);
    CHECK(ctx == NULL);

    AtfFreeConfig(ctx);
}

static VOID ConfigIsCopied(VOID)
{
    MakeValidData();
    data.alertOutbound = TRUE;
    data.ipv6BlocklistAction = ACTION_BLOCK;
    data.numOfIpv6Addresses = 1;
    data.ipv6Blacklist[0].a.b.byte[15] = 1;

    CONFIG_CTX *ctx = NULL;
    REQUIRE(AtfAllocDefaultConfig(&data, &ctx) == ATF_ERROR_OK);
    REQUIRE(ctx != NULL);

    CHECK(ctx->ipv4BlocklistAction == ACTION_ALERT);
    CHECK(ctx->ipv6BlocklistAction == ACTION_BLOCK);
    CHECK(ctx->dnsBlocklistAction == ACTION_PASS);
    CHECK(!ctx->alertInbound);
    CHECK(ctx->alertOutbound);

    CHECK(ctx->numOfIpv4Addresses == 2);
    CHECK(AtfIpv4TrieSearch(ctx->ipv4TrieCtx, TestMakeIp(10, 0, 2, 1)));
    CHECK(AtfIpv4TrieSearch(ctx->ipv4TrieCtx, TestMakeIp(203, 0, 113, 5)));
    CHECK(!AtfIpv4TrieSearch(ctx->ipv4TrieCtx, TestMakeIp(203, 0, 113, 6)));

    CHECK(ctx->numOfIpv6Addresses == 1);
    CHECK(ctx->ipv6AddressPool[0].a.b.byte[15] == 1);

    AtfFreeConfig(ctx);
}

static VOID ConfigWithoutAddresses(VOID)
{
    MakeValidData();
    data.numOfIpv4Addresses = 0;

    CONFIG_CTX *ctx = NULL;
    REQUIRE(AtfAllocDefaultConfig(&data, &ctx) == ATF_ERROR_OK);

    // The trie must exist, because addresses may be appended later
    CHECK(ctx->ipv4TrieCtx != NULL);
    CHECK(!AtfIpv4TrieSearch(ctx->ipv4TrieCtx, TestMakeIp(10, 0, 2, 1)));

    AtfFreeConfig(ctx);
}

static VOID ConfigMaximumAddresses(VOID)
{
    MakeValidData();
    data.numOfIpv4Addresses = MAX_IPV4_ADDRESSES_BLACKLIST;
    for (size_t i = 0; i < MAX_IPV4_ADDRESSES_BLACKLIST; i++) {
        data.ipv4BlackList[i] = TestMakeIp(10, 0, (UINT8)(i >> 8), (UINT8)i);
    }

    CONFIG_CTX *ctx = NULL;
    REQUIRE(AtfAllocDefaultConfig(&data, &ctx) == ATF_ERROR_OK);

    CHECK(ctx->numOfIpv4Addresses == MAX_IPV4_ADDRESSES_BLACKLIST);
    for (size_t i = 0; i < MAX_IPV4_ADDRESSES_BLACKLIST; i++) {
        CHECK(AtfIpv4TrieSearch(ctx->ipv4TrieCtx, data.ipv4BlackList[i]));
    }

    AtfFreeConfig(ctx);
}

static VOID ConfigBadParameters(VOID)
{
    MakeValidData();
    CHECK(AtfAllocDefaultConfig(&data, NULL) == ATF_BAD_PARAMETERS);

    CONFIG_CTX *ctx = NULL;
    CHECK(AtfAllocDefaultConfig(NULL, &ctx) == ATF_CORRUPT_CONFIG);
    CHECK(ctx == NULL);
}

static VOID ConfigRejectsCorruptData(VOID)
{
    MakeValidData();
    data.magic++;
    CheckDataIsRejected();

    MakeValidData();
    data.size--;
    CheckDataIsRejected();

    // No layer enabled
    MakeValidData();
    data.enableLayerIpv4TcpInbound = FALSE;
    CheckDataIsRejected();

    MakeValidData();
    data.numOfIpv4Addresses = MAX_IPV4_ADDRESSES_BLACKLIST + 1;
    CheckDataIsRejected();

    MakeValidData();
    data.numOfIpv6Addresses = MAX_IPV6_ADDRESSES_BLACKLIST + 1;
    CheckDataIsRejected();

    // 0.0.0.0
    MakeValidData();
    data.ipv4BlackList[1] = TestMakeIp(0, 0, 0, 0);
    CheckDataIsRejected();

    // ::
    MakeValidData();
    data.numOfIpv6Addresses = 1;
    CheckDataIsRejected();
}

// Fail each allocation in turn, until there is enough memory
static VOID ConfigOutOfMemory(VOID)
{
    MakeValidData();
    data.numOfIpv6Addresses = 1;
    data.ipv6Blacklist[0].a.b.byte[15] = 1;

    CONFIG_CTX *ctx = NULL;
    ATF_ERROR atfError = ATF_NO_MEMORY_AVAILABLE;
    size_t numOfFailures = 0;

    while (atfError == ATF_NO_MEMORY_AVAILABLE && numOfFailures < 100) {
        ShimFailAllocationsAfter(numOfFailures);
        atfError = AtfAllocDefaultConfig(&data, &ctx);

        if (atfError == ATF_NO_MEMORY_AVAILABLE) {
            CHECK(ctx == NULL);
            CHECK(ShimGetLiveAllocations() == 0);
            numOfFailures++;
        }
    }

    CHECK(atfError == ATF_ERROR_OK);

    // Config, trie context, root, IPv4 pool, three nodes per address, IPv6 pool
    CHECK(numOfFailures == 11);

    AtfFreeConfig(ctx);
}

static VOID ConfigAppend(VOID)
{
    const struct in_addr first = TestMakeIp(198, 51, 100, 1);
    const struct in_addr second = TestMakeIp(198, 51, 100, 2);

    // With and without addresses in the default config
    for (UINT16 numOfDefaultIps = 0; numOfDefaultIps <= 2; numOfDefaultIps += 2) {
        MakeValidData();
        data.numOfIpv4Addresses = numOfDefaultIps;

        CONFIG_CTX *ctx = NULL;
        REQUIRE(AtfAllocDefaultConfig(&data, &ctx) == ATF_ERROR_OK);

        CHECK(AtfConfigAddIpv4Blacklist(ctx, &first, sizeof(first)) == ATF_ERROR_OK);
        CHECK(AtfConfigAddIpv4Blacklist(ctx, &second, sizeof(second)) == ATF_ERROR_OK);

        CHECK(ctx->numOfIpv4Addresses == (size_t)numOfDefaultIps + 2);
        CHECK(ctx->ipv4AddressPool[numOfDefaultIps].S_un.S_addr == first.S_un.S_addr);
        CHECK(ctx->ipv4AddressPool[numOfDefaultIps + 1].S_un.S_addr == second.S_un.S_addr);

        CHECK(AtfIpv4TrieSearch(ctx->ipv4TrieCtx, first));
        CHECK(AtfIpv4TrieSearch(ctx->ipv4TrieCtx, second));
        CHECK(AtfIpv4TrieSearch(ctx->ipv4TrieCtx, TestMakeIp(10, 0, 2, 1)) == (numOfDefaultIps != 0));

        AtfFreeConfig(ctx);
    }
}

static VOID ConfigAppendSizes(VOID)
{
    // One more than fits into a single request
    struct in_addr pool[BLACKLIST_IPV4_MAX_SIZE / sizeof(struct in_addr) + 1];
    for (size_t i = 0; i < ARRAYSIZE(pool); i++) {
        pool[i] = TestMakeIp(198, 51, 100, (UINT8)i);
    }

    MakeValidData();
    CONFIG_CTX *ctx = NULL;
    REQUIRE(AtfAllocDefaultConfig(&data, &ctx) == ATF_ERROR_OK);

    CHECK(AtfConfigAddIpv4Blacklist(NULL, pool, sizeof(pool[0])) == ATF_BAD_PARAMETERS);
    CHECK(AtfConfigAddIpv4Blacklist(ctx, NULL, sizeof(pool[0])) == ATF_BAD_PARAMETERS);
    CHECK(AtfConfigAddIpv4Blacklist(ctx, pool, 0) == ATF_BAD_PARAMETERS);
    CHECK(AtfConfigAddIpv4Blacklist(ctx, pool, sizeof(pool[0]) + 1) == ATF_BAD_PARAMETERS);
    CHECK(AtfConfigAddIpv4Blacklist(ctx, pool, sizeof(pool)) == ATF_IOCTL_BUFFER_TOO_LARGE);
    CHECK(ctx->numOfIpv4Addresses == 2);

    CHECK(AtfConfigAddIpv4Blacklist(ctx, pool, BLACKLIST_IPV4_MAX_SIZE) == ATF_ERROR_OK);
    CHECK(ctx->numOfIpv4Addresses == 2 + BLACKLIST_IPV4_MAX_SIZE / sizeof(struct in_addr));

    AtfFreeConfig(ctx);
}

const TEST_CASE configTests[] = {
    TEST_ENTRY(ConfigIsCopied),
    TEST_ENTRY(ConfigWithoutAddresses),
    TEST_ENTRY(ConfigMaximumAddresses),
    TEST_ENTRY(ConfigBadParameters),
    TEST_ENTRY(ConfigRejectsCorruptData),
    TEST_ENTRY(ConfigOutOfMemory),
    TEST_ENTRY(ConfigAppend),
    TEST_ENTRY(ConfigAppendSizes),
    { NULL, NULL }
};

//EOF

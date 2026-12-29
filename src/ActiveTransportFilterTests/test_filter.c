#include "test.h"

#include <string.h>

#include "../ActiveTransportFilter/filter.h"

static USER_DRIVER_FILTER_TRANSPORT_DATA data;

//
// Load a config into the filter engine that blacklists 203.0.113.5
//
static ATF_ERROR LoadConfig(ACTION_OPTS action, BOOLEAN alertInbound, BOOLEAN alertOutbound)
{
    RtlZeroMemory(&data, sizeof(data));

    data.magic = FILTER_TRANSPORT_MAGIC;
    data.size = sizeof(data);
    data.enableLayerIpv4TcpInbound = TRUE;
    data.ipv4BlocklistAction = action;
    data.alertInbound = alertInbound;
    data.alertOutbound = alertOutbound;
    data.numOfIpv4Addresses = 1;
    data.ipv4BlackList[0] = TestMakeIp(203, 0, 113, 5);

    CONFIG_CTX *ctx = NULL;
    ATF_ERROR atfError = AtfAllocDefaultConfig(&data, &ctx);
    if (atfError) {
        return atfError;
    }

    AtfFilterStoreDefaultConfig(ctx);

    return ATF_ERROR_OK;
}

//
// Send one packet through the filter, in the form that WFP delivers it
//  Afterwards ShimGetLastDbgPrint() returns the reported event, or an empty string if there was none
//
static VOID SendPacket(enum _flow_direction dir, struct in_addr localIp, struct in_addr remoteIp)
{
    FWPS_INCOMING_VALUE0 values[FWPS_FIELD_OUTBOUND_TRANSPORT_V4_MAX + FWPS_FIELD_INBOUND_TRANSPORT_V4_MAX];
    RtlZeroMemory(values, sizeof(values));

    if (dir == _flow_direction_inbound) {
        values[FWPS_FIELD_INBOUND_TRANSPORT_V4_IP_LOCAL_ADDRESS].value.uint32 = localIp.S_un.S_addr;
        values[FWPS_FIELD_INBOUND_TRANSPORT_V4_IP_REMOTE_ADDRESS].value.uint32 = remoteIp.S_un.S_addr;
        values[FWPS_FIELD_INBOUND_TRANSPORT_V4_IP_LOCAL_PORT].value.uint16 = 50000;
        values[FWPS_FIELD_INBOUND_TRANSPORT_V4_IP_REMOTE_PORT].value.uint16 = 443;
    } else {
        values[FWPS_FIELD_OUTBOUND_TRANSPORT_V4_IP_LOCAL_ADDRESS].value.uint32 = localIp.S_un.S_addr;
        values[FWPS_FIELD_OUTBOUND_TRANSPORT_V4_IP_REMOTE_ADDRESS].value.uint32 = remoteIp.S_un.S_addr;
        values[FWPS_FIELD_OUTBOUND_TRANSPORT_V4_IP_LOCAL_PORT].value.uint16 = 50000;
        values[FWPS_FIELD_OUTBOUND_TRANSPORT_V4_IP_REMOTE_PORT].value.uint16 = 443;
    }

    FWPS_INCOMING_VALUES0 fixedValues;
    RtlZeroMemory(&fixedValues, sizeof(fixedValues));
    fixedValues.valueCount = ARRAYSIZE(values);
    fixedValues.incomingValue = values;

    FWPS_CLASSIFY_OUT0 classifyOut;
    RtlZeroMemory(&classifyOut, sizeof(classifyOut));

    // Forget the previous event
    DbgPrintEx(0, 0, "%s", "");

    AtfFilterCallbackTcpIpv4(&fixedValues, &classifyOut, dir);
}

static BOOLEAN WasReported(VOID)
{
    return ShimGetLastDbgPrint()[0] != '\0';
}

static VOID FilterReportsAlert(VOID)
{
    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, TRUE) == ATF_ERROR_OK);

    SendPacket(_flow_direction_outbound, TestMakeIp(10, 0, 2, 15), TestMakeIp(203, 0, 113, 5));
    CHECK(strcmp(ShimGetLastDbgPrint(),
        "SIGNAL ALERT (OUTBOUND): IP: 203.0.113.5 (local:10.0.2.15:50000 -> remote:203.0.113.5:443)") == 0);

    SendPacket(_flow_direction_inbound, TestMakeIp(10, 0, 2, 15), TestMakeIp(203, 0, 113, 5));
    CHECK(strcmp(ShimGetLastDbgPrint(),
        "SIGNAL ALERT (INBOUND): IP: 203.0.113.5 (local:10.0.2.15:50000 -> remote:203.0.113.5:443)") == 0);

    AtfFilterFlushConfig();
}

static VOID FilterReportsBlock(VOID)
{
    REQUIRE(LoadConfig(ACTION_BLOCK, TRUE, TRUE) == ATF_ERROR_OK);

    SendPacket(_flow_direction_outbound, TestMakeIp(10, 0, 2, 15), TestMakeIp(203, 0, 113, 5));
    CHECK(strstr(ShimGetLastDbgPrint(), "SIGNAL BLOCK (OUTBOUND): IP: 203.0.113.5 ") != NULL);

    AtfFilterFlushConfig();
}

static VOID FilterMatchesLocalAddress(VOID)
{
    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, TRUE) == ATF_ERROR_OK);

    SendPacket(_flow_direction_inbound, TestMakeIp(203, 0, 113, 5), TestMakeIp(10, 0, 2, 15));
    CHECK(strstr(ShimGetLastDbgPrint(), "IP: 203.0.113.5 ") != NULL);

    AtfFilterFlushConfig();
}

static VOID FilterPassesOtherTraffic(VOID)
{
    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, TRUE) == ATF_ERROR_OK);

    SendPacket(_flow_direction_outbound, TestMakeIp(10, 0, 2, 15), TestMakeIp(203, 0, 113, 6));
    CHECK(!WasReported());

    // The blacklisted address with its octets reversed
    SendPacket(_flow_direction_inbound, TestMakeIp(10, 0, 2, 15), TestMakeIp(5, 113, 0, 203));
    CHECK(!WasReported());

    AtfFilterFlushConfig();
}

static VOID FilterActionPass(VOID)
{
    REQUIRE(LoadConfig(ACTION_PASS, TRUE, TRUE) == ATF_ERROR_OK);

    SendPacket(_flow_direction_outbound, TestMakeIp(10, 0, 2, 15), TestMakeIp(203, 0, 113, 5));
    CHECK(!WasReported());

    AtfFilterFlushConfig();
}

static VOID FilterDirectionSwitches(VOID)
{
    const struct in_addr localIp = TestMakeIp(10, 0, 2, 15);
    const struct in_addr badIp = TestMakeIp(203, 0, 113, 5);

    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, FALSE) == ATF_ERROR_OK);
    SendPacket(_flow_direction_inbound, localIp, badIp);
    CHECK(WasReported());
    SendPacket(_flow_direction_outbound, localIp, badIp);
    CHECK(!WasReported());

    REQUIRE(LoadConfig(ACTION_ALERT, FALSE, TRUE) == ATF_ERROR_OK);
    SendPacket(_flow_direction_inbound, localIp, badIp);
    CHECK(!WasReported());
    SendPacket(_flow_direction_outbound, localIp, badIp);
    CHECK(WasReported());

    AtfFilterFlushConfig();
}

static VOID FilterBadParameters(VOID)
{
    FWPS_INCOMING_VALUES0 fixedValues;
    RtlZeroMemory(&fixedValues, sizeof(fixedValues));

    FWPS_CLASSIFY_OUT0 classifyOut;
    RtlZeroMemory(&classifyOut, sizeof(classifyOut));

    CHECK(AtfFilterCallbackTcpIpv4(NULL, &classifyOut, _flow_direction_inbound) == ATF_BAD_PARAMETERS);
    CHECK(AtfFilterCallbackTcpIpv4(&fixedValues, NULL, _flow_direction_inbound) == ATF_BAD_PARAMETERS);
}

static VOID FilterConfigLifetime(VOID)
{
    AtfFilterInit();
    CHECK(!AtfFilterIsInitialized());
    CHECK(AtfFilterGetCurrentConfig() == NULL);

    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, TRUE) == ATF_ERROR_OK);
    CHECK(AtfFilterIsInitialized());
    CHECK(AtfFilterGetCurrentConfig() != NULL);

    // Storing a second config must free the first one
    const size_t liveAllocations = ShimGetLiveAllocations();
    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, TRUE) == ATF_ERROR_OK);
    CHECK(ShimGetLiveAllocations() == liveAllocations);

    AtfFilterFlushConfig();
    CHECK(!AtfFilterIsInitialized());

    // Must not do anything
    AtfFilterFlushConfig();
}

static VOID FilterEnabledLayers(VOID)
{
    // No config yet
    CHECK(!AtfFilterIsLayerEnabled(&FWPM_LAYER_INBOUND_TRANSPORT_V4));

    REQUIRE(LoadConfig(ACTION_ALERT, TRUE, TRUE) == ATF_ERROR_OK);

    CHECK(AtfFilterIsLayerEnabled(&FWPM_LAYER_INBOUND_TRANSPORT_V4));

    // Known to the config, but not enabled
    CHECK(!AtfFilterIsLayerEnabled(&FWPM_LAYER_OUTBOUND_TRANSPORT_V4));

    // Not known to the config
    CHECK(!AtfFilterIsLayerEnabled(&FWPM_LAYER_DATAGRAM_DATA_V4));
    CHECK(!AtfFilterIsLayerEnabled(NULL));

    AtfFilterFlushConfig();
}

const TEST_CASE filterTests[] = {
    TEST_ENTRY(FilterReportsAlert),
    TEST_ENTRY(FilterReportsBlock),
    TEST_ENTRY(FilterMatchesLocalAddress),
    TEST_ENTRY(FilterPassesOtherTraffic),
    TEST_ENTRY(FilterActionPass),
    TEST_ENTRY(FilterDirectionSwitches),
    TEST_ENTRY(FilterBadParameters),
    TEST_ENTRY(FilterConfigLifetime),
    TEST_ENTRY(FilterEnabledLayers),
    { NULL, NULL }
};

//EOF

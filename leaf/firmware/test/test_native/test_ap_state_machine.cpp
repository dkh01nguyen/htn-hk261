#include <unity.h>

#include "core/ap_state_machine.hpp"
#include "test_suites.hpp"

namespace {

void test_ap_opens_on_boot_and_closes_after_5min_when_sta_configured() {
    // Arrange
    miot::core::ApStateMachine ap(miot::core::kDefaultApTimeoutMs);
    ap.onBoot(0ULL);
    ap.onStaConfigChanged(true);

    // Act & Assert
    TEST_ASSERT_TRUE(ap.isApActive());
    TEST_ASSERT_EQUAL_UINT64(300000ULL, ap.apTimeoutMs());
    TEST_ASSERT_FALSE(ap.shouldDisableAp(299999ULL));
    TEST_ASSERT_TRUE(ap.shouldDisableAp(300000ULL));

    ap.onApDisabled();
    TEST_ASSERT_FALSE(ap.isApActive());
    TEST_ASSERT_FALSE(ap.shouldDisableAp(350000ULL));
}

void test_ap_stays_open_indefinitely_when_sta_unconfigured() {
    // Arrange
    miot::core::ApStateMachine ap;
    ap.onBoot(1000ULL);
    ap.onStaConfigChanged(false);

    // Act & Assert
    TEST_ASSERT_FALSE(ap.isStaConfigured());
    TEST_ASSERT_FALSE(ap.shouldDisableAp(301000ULL));
    TEST_ASSERT_FALSE(ap.shouldDisableAp(3600000ULL));
}

void test_ap_stays_open_while_clients_connected_and_extends_from_last_disconnect() {
    // Arrange
    miot::core::ApStateMachine ap(300000ULL);
    ap.onBoot(0ULL);
    ap.onStaConfigChanged(true);

    // Act: client 1 connects at 100s, client 2 connects at 200s
    ap.onApClientConnected(100000ULL);
    ap.onApClientConnected(200000ULL);

    // Assert: stays open past 5-minute boot mark while clients connected
    TEST_ASSERT_EQUAL_UINT32(2U, ap.connectedStations());
    TEST_ASSERT_FALSE(ap.shouldDisableAp(500000ULL));

    // Act: first client disconnects at 250s (1 remaining)
    ap.onApClientDisconnected(250000ULL, 1U);
    TEST_ASSERT_EQUAL_UINT32(1U, ap.connectedStations());
    TEST_ASSERT_FALSE(ap.shouldDisableAp(600000ULL));

    // Act: last client disconnects at 350s (0 remaining)
    ap.onApClientDisconnected(350000ULL, 0U);
    TEST_ASSERT_EQUAL_UINT32(0U, ap.connectedStations());
    TEST_ASSERT_EQUAL_UINT64(350000ULL, ap.lastClientActivityMs());

    // Assert: timer extends 300000 ms from 350000 ms -> closes at 650000 ms
    TEST_ASSERT_FALSE(ap.shouldDisableAp(649999ULL));
    TEST_ASSERT_TRUE(ap.shouldDisableAp(650000ULL));
}

void test_ap_reopens_on_demand_and_resets_idle_window() {
    // Arrange
    miot::core::ApStateMachine ap(300000ULL);
    ap.onBoot(0ULL);
    ap.onStaConfigChanged(true);
    ap.onApDisabled();
    TEST_ASSERT_FALSE(ap.isApActive());

    // Act
    ap.onOpenApRequested(400000ULL);

    // Assert
    TEST_ASSERT_TRUE(ap.isApActive());
    TEST_ASSERT_EQUAL_UINT64(400000ULL, ap.apOpenedAtMs());
    TEST_ASSERT_FALSE(ap.shouldDisableAp(699999ULL));
    TEST_ASSERT_TRUE(ap.shouldDisableAp(700000ULL));
}

}  // namespace

void runApStateMachineTests() {
    RUN_TEST(test_ap_opens_on_boot_and_closes_after_5min_when_sta_configured);
    RUN_TEST(test_ap_stays_open_indefinitely_when_sta_unconfigured);
    RUN_TEST(test_ap_stays_open_while_clients_connected_and_extends_from_last_disconnect);
    RUN_TEST(test_ap_reopens_on_demand_and_resets_idle_window);
}

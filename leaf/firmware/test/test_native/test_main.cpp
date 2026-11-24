#include <unity.h>

#include "test_suites.hpp"

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    runModbusCodecTests();
    runSensorTests();
    runJsonAndCommandTests();
    runNodeConfigTests();
    runApStateMachineTests();
    return UNITY_END();
}

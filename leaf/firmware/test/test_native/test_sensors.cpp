#include <unity.h>

#include <cstdint>
#include <vector>

#include "fake_rs485_bus.hpp"
#include "sensors/es_co2_sensor.hpp"
#include "sensors/mock_sensor_source.hpp"
#include "sensors/modbus_provisioner.hpp"
#include "sensors/rt_ws_n01_sensor.hpp"
#include "sensors/sensor_codec.hpp"
#include "test_suites.hpp"

namespace {

void test_es_co2_codec_decodes_valid_and_rejects_out_of_range() {
    // Arrange
    bool valid = false;
    uint16_t outPpm = 0U;

    // Act & Assert
    TEST_ASSERT_EQUAL_UINT16(3000U, miot::sensors::decodeEsCo2Ppm(0x0BB8U, &valid));
    TEST_ASSERT_TRUE(valid);

    TEST_ASSERT_TRUE(miot::sensors::tryDecodeEsCo2Ppm(50000U, outPpm));
    TEST_ASSERT_EQUAL_UINT16(50000U, outPpm);

    TEST_ASSERT_EQUAL_UINT16(0U, miot::sensors::decodeEsCo2Ppm(50001U, &valid));
    TEST_ASSERT_FALSE(valid);
    TEST_ASSERT_FALSE(miot::sensors::tryDecodeEsCo2Ppm(50001U, outPpm));
}

void test_es_co2_sensor_reads_default_and_alternate_registers() {
    // Arrange
    miot::test::FakeRs485Bus bus;
    bus.setInitialBaud(4800U);
    bus.setRegisters(4800U, 1U, 0x0002U, 1U, {0x0BB8U});
    bus.setRegisters(4800U, 5U, 0x0000U, 1U, {0x0190U});
    miot::sensors::EsCo2Sensor sensor(bus, 1U);
    uint16_t ppm = 0U;

    // Act
    const bool defaultOk = sensor.readCo2Ppm(ppm);

    // Assert
    TEST_ASSERT_TRUE(defaultOk);
    TEST_ASSERT_EQUAL_UINT16(3000U, ppm);
    TEST_ASSERT_EQUAL_UINT16(0x0002U, bus.readCalls().back().startAddr);

    // Act: switch to alternate register 0x0000 and slave ID 5
    sensor.setTarget(5U, miot::sensors::kEsCo2AltRegAddr);
    const bool altOk = sensor.readCo2Ppm(ppm);

    // Assert
    TEST_ASSERT_TRUE(altOk);
    TEST_ASSERT_EQUAL_UINT16(400U, ppm);
    TEST_ASSERT_EQUAL_UINT8(5U, bus.readCalls().back().slaveId);
    TEST_ASSERT_EQUAL_UINT16(0x0000U, bus.readCalls().back().startAddr);
}

void test_es_co2_sensor_rejects_out_of_range_and_bus_failure() {
    // Arrange
    miot::test::FakeRs485Bus bus;
    bus.setInitialBaud(4800U);
    bus.setRegisters(4800U, 1U, 0x0002U, 1U, {50001U});
    miot::sensors::EsCo2Sensor sensor(bus, 1U);
    uint16_t ppm = 123U;

    // Act & Assert: out-of-range value rejected
    TEST_ASSERT_FALSE(sensor.readCo2Ppm(ppm));

    // Act & Assert: bus failure rejected
    bus.setRegisters(4800U, 1U, 0x0002U, 1U, {800U});
    bus.setForceReadFailure(true);
    TEST_ASSERT_FALSE(sensor.readCo2Ppm(ppm));

    // Act & Assert: invalid slave ID rejected
    bus.setForceReadFailure(false);
    sensor.setTarget(0U, 0x0002U);
    TEST_ASSERT_FALSE(sensor.readCo2Ppm(ppm));
}

void test_rt_ws_n01_codec_decodes_positive_and_negative_temperatures() {
    // Arrange
    float hum = 0.0f;
    float temp = 0.0f;

    // Act & Assert: positive temperature (25.5 C, 66.6% RH)
    TEST_ASSERT_TRUE(miot::sensors::decodeRtWsN01(666U, 255U, hum, temp));
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 66.6f, hum);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 25.5f, temp);

    // Act & Assert: negative two's-complement temperature (0xFF9B = -10.1 C, 65.8% RH)
    TEST_ASSERT_TRUE(miot::sensors::decodeRtWsN01(658U, 0xFF9BU, hum, temp));
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 65.8f, hum);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -10.1f, temp);

    // Act & Assert: exact bounds (-40.0 C, 125.0 C, 0.0%, 100.0%)
    TEST_ASSERT_TRUE(miot::sensors::decodeRtWsN01(0U, static_cast<uint16_t>(-400), hum, temp));
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -40.0f, temp);
    TEST_ASSERT_TRUE(miot::sensors::decodeRtWsN01(1000U, 1250U, hum, temp));
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, hum);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 125.0f, temp);
}

void test_rt_ws_n01_codec_rejects_out_of_range_values() {
    // Arrange
    float hum = 0.0f;
    float temp = 0.0f;

    // Act & Assert
    TEST_ASSERT_FALSE(miot::sensors::decodeRtWsN01(1001U, 250U, hum, temp));
    TEST_ASSERT_FALSE(miot::sensors::decodeRtWsN01(500U, static_cast<uint16_t>(-401), hum, temp));
    TEST_ASSERT_FALSE(miot::sensors::decodeRtWsN01(500U, 1251U, hum, temp));
}

void test_rt_ws_n01_sensor_reads_bus_and_handles_failures() {
    // Arrange
    miot::test::FakeRs485Bus bus;
    bus.setInitialBaud(4800U);
    bus.setRegisters(4800U, 2U, 0x0000U, 2U, {666U, 0xFF9BU});
    miot::sensors::RtWsN01Sensor sensor(bus, 2U);
    float temp = 0.0f;
    float hum = 0.0f;

    // Act
    const bool ok = sensor.readTempHumidity(temp, hum);

    // Assert
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -10.1f, temp);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 66.6f, hum);
    TEST_ASSERT_EQUAL_UINT16(0x0000U, bus.readCalls().back().startAddr);
    TEST_ASSERT_EQUAL_UINT16(2U, bus.readCalls().back().count);

    // Act & Assert: truncated register vector rejected
    bus.setRegisters(4800U, 2U, 0x0000U, 2U, {666U});
    TEST_ASSERT_FALSE(sensor.readTempHumidity(temp, hum));

    // Act & Assert: bus failure rejected
    bus.setRegisters(4800U, 2U, 0x0000U, 2U, {666U, 255U});
    bus.setForceReadFailure(true);
    TEST_ASSERT_FALSE(sensor.readTempHumidity(temp, hum));
}

void test_modbus_provisioner_scans_bus_and_restores_baud() {
    // Arrange
    miot::test::FakeRs485Bus bus;
    bus.setInitialBaud(4800U);
    // Slave 1 responds on fallback reg 0x0002 at 9600 bps; Slave 3 responds on primary reg 0x0000 at 9600 bps
    bus.setRegisters(9600U, 1U, 0x0002U, 1U, {650U});
    bus.setRegisters(9600U, 3U, 0x0000U, 2U, {550U, 240U});
    miot::sensors::ModbusProvisioner provisioner(bus);

    // Act
    const std::vector<miot::sensors::ScanHit> hits = provisioner.scanBus(9600U, 1U, 4U);

    // Assert
    TEST_ASSERT_EQUAL_UINT32(2U, static_cast<uint32_t>(hits.size()));
    TEST_ASSERT_EQUAL_UINT8(1U, hits[0].slaveId);
    TEST_ASSERT_EQUAL_UINT32(9600U, hits[0].baud);
    TEST_ASSERT_EQUAL_UINT16(0x0002U, hits[0].probeReg);
    TEST_ASSERT_EQUAL_UINT16(650U, hits[0].sampleValue);

    TEST_ASSERT_EQUAL_UINT8(3U, hits[1].slaveId);
    TEST_ASSERT_EQUAL_UINT32(9600U, hits[1].baud);
    TEST_ASSERT_EQUAL_UINT16(0x0000U, hits[1].probeReg);
    TEST_ASSERT_EQUAL_UINT16(550U, hits[1].sampleValue);

    // Baud rate must be restored to 4800 and bus lock balanced
    TEST_ASSERT_EQUAL_UINT32(4800U, bus.currentBaud());
    TEST_ASSERT_EQUAL_INT(1, bus.lockCount());
    TEST_ASSERT_EQUAL_INT(1, bus.unlockCount());
}

void test_modbus_provisioner_rejects_invalid_scan_args_and_changes_slave_id() {
    // Arrange
    miot::test::FakeRs485Bus bus;
    bus.setInitialBaud(4800U);
    miot::sensors::ModbusProvisioner provisioner(bus);

    // Act & Assert: invalid baud/id ranges
    TEST_ASSERT_TRUE(provisioner.scanBus(115200U, 1U, 5U).empty());
    TEST_ASSERT_TRUE(provisioner.scanBus(4800U, 0U, 5U).empty());
    TEST_ASSERT_TRUE(provisioner.scanBus(4800U, 5U, 2U).empty());
    TEST_ASSERT_TRUE(bus.readCalls().empty());

    // Act & Assert: changeSlaveId writes 0x07D0 via FC06 and rejects invalid IDs
    TEST_ASSERT_FALSE(provisioner.changeSlaveId(0U, 2U));
    TEST_ASSERT_FALSE(provisioner.changeSlaveId(1U, 248U));
    TEST_ASSERT_TRUE(bus.writeCalls().empty());

    TEST_ASSERT_TRUE(provisioner.changeSlaveId(1U, 2U));
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(bus.writeCalls().size()));
    TEST_ASSERT_EQUAL_UINT8(1U, bus.writeCalls()[0].slaveId);
    TEST_ASSERT_EQUAL_UINT16(0x07D0U, bus.writeCalls()[0].regAddr);
    TEST_ASSERT_EQUAL_UINT16(2U, bus.writeCalls()[0].value);
}

void test_mock_sensor_source_produces_valid_bounded_readings() {
    // Arrange
    miot::sensors::MockSensorSource mock;
    miot::sensors::SensorReadings first{};

    // Act & Assert: poll 30 samples and verify all stay within sensor bounds
    for (uint32_t i = 0U; i < 30U; ++i) {
        miot::sensors::SensorReadings sample{};
        TEST_ASSERT_TRUE(mock.poll(sample));
        TEST_ASSERT_TRUE(sample.co2_valid);
        TEST_ASSERT_TRUE(sample.th_valid);
        TEST_ASSERT_TRUE(sample.co2_ppm <= miot::sensors::kEsCo2MaxPpm);
        TEST_ASSERT_TRUE(sample.temperature_c >= miot::sensors::kRtWsMinTempC &&
                         sample.temperature_c <= miot::sensors::kRtWsMaxTempC);
        TEST_ASSERT_TRUE(sample.humidity_rh >= miot::sensors::kRtWsMinHumidityRh &&
                         sample.humidity_rh <= miot::sensors::kRtWsMaxHumidityRh);
        if (i == 0U) {
            first = sample;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(30U, mock.sampleIndex());

    // Act: reset reproduces initial deterministic sample
    mock.reset();
    miot::sensors::SensorReadings afterReset{};
    TEST_ASSERT_TRUE(mock.poll(afterReset));

    // Assert
    TEST_ASSERT_EQUAL_UINT16(first.co2_ppm, afterReset.co2_ppm);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, first.temperature_c, afterReset.temperature_c);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, first.humidity_rh, afterReset.humidity_rh);
}

}  // namespace

void runSensorTests() {
    RUN_TEST(test_es_co2_codec_decodes_valid_and_rejects_out_of_range);
    RUN_TEST(test_es_co2_sensor_reads_default_and_alternate_registers);
    RUN_TEST(test_es_co2_sensor_rejects_out_of_range_and_bus_failure);
    RUN_TEST(test_rt_ws_n01_codec_decodes_positive_and_negative_temperatures);
    RUN_TEST(test_rt_ws_n01_codec_rejects_out_of_range_values);
    RUN_TEST(test_rt_ws_n01_sensor_reads_bus_and_handles_failures);
    RUN_TEST(test_modbus_provisioner_scans_bus_and_restores_baud);
    RUN_TEST(test_modbus_provisioner_rejects_invalid_scan_args_and_changes_slave_id);
    RUN_TEST(test_mock_sensor_source_produces_valid_bounded_readings);
}

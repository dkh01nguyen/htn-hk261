#include <unity.h>

#include <array>
#include <cstdint>
#include <vector>

#include "modbus/modbus_rtu_codec.hpp"
#include "test_suites.hpp"

namespace {

std::vector<uint8_t> appendCrc(std::vector<uint8_t> payload) {
    const uint16_t crc = miot::modbus::computeCrc16(payload.data(), payload.size());
    payload.push_back(static_cast<uint8_t>(crc & 0xFFU));
    payload.push_back(static_cast<uint8_t>((crc >> 8U) & 0xFFU));
    return payload;
}

void test_crc16_matches_datasheet_vectors() {
    // Arrange
    const std::array<uint8_t, 6> co2Query = {0x01U, 0x03U, 0x00U, 0x02U, 0x00U, 0x01U};
    const std::array<uint8_t, 6> thQuery = {0x01U, 0x03U, 0x00U, 0x00U, 0x00U, 0x02U};

    // Act
    const uint16_t co2Crc = miot::modbus::computeCrc16(co2Query.data(), co2Query.size());
    const uint16_t thCrc = miot::modbus::computeCrc16(thQuery.data(), thQuery.size());
    const uint16_t emptyCrc = miot::modbus::computeCrc16(nullptr, 0U);

    // Assert (LSB first on wire: 25 CA -> 0xCA25, C4 0B -> 0x0BC4)
    TEST_ASSERT_EQUAL_HEX16(0xCA25U, co2Crc);
    TEST_ASSERT_EQUAL_HEX16(0x0BC4U, thCrc);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFU, emptyCrc);
}

void test_build_fc03_request_produces_expected_bytes_and_crc() {
    // Arrange
    std::array<uint8_t, 8> co2Frame{};
    std::array<uint8_t, 8> thFrame{};

    // Act
    const bool okCo2 = miot::modbus::buildReadHoldingRegistersRequest(1U, 0x0002U, 1U, co2Frame);
    const bool okTh = miot::modbus::buildReadHoldingRegistersRequest(1U, 0x0000U, 2U, thFrame);

    // Assert
    TEST_ASSERT_TRUE(okCo2);
    const std::array<uint8_t, 8> expectedCo2 = {0x01U, 0x03U, 0x00U, 0x02U, 0x00U, 0x01U, 0x25U, 0xCAU};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expectedCo2.data(), co2Frame.data(), expectedCo2.size());

    TEST_ASSERT_TRUE(okTh);
    const std::array<uint8_t, 8> expectedTh = {0x01U, 0x03U, 0x00U, 0x00U, 0x00U, 0x02U, 0xC4U, 0x0BU};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expectedTh.data(), thFrame.data(), expectedTh.size());
}

void test_build_fc03_request_rejects_invalid_slave_or_count() {
    // Arrange
    std::array<uint8_t, 8> frame{};

    // Act & Assert
    TEST_ASSERT_FALSE(miot::modbus::buildReadHoldingRegistersRequest(0U, 0x0000U, 1U, frame));
    TEST_ASSERT_FALSE(miot::modbus::buildReadHoldingRegistersRequest(248U, 0x0000U, 1U, frame));
    TEST_ASSERT_FALSE(miot::modbus::buildReadHoldingRegistersRequest(1U, 0x0000U, 0U, frame));
    TEST_ASSERT_FALSE(miot::modbus::buildReadHoldingRegistersRequest(1U, 0x0000U, 126U, frame));
}

void test_build_fc06_request_produces_valid_frame_and_rejects_invalid_slave() {
    // Arrange
    std::array<uint8_t, 8> frame{};

    // Act
    const bool validOk = miot::modbus::buildWriteSingleRegisterRequest(1U, 0x07D0U, 2U, frame);
    const bool zeroRejected = miot::modbus::buildWriteSingleRegisterRequest(0U, 0x07D0U, 2U, frame);
    const bool highRejected = miot::modbus::buildWriteSingleRegisterRequest(248U, 0x07D0U, 2U, frame);

    // Assert
    TEST_ASSERT_TRUE(validOk);
    TEST_ASSERT_EQUAL_UINT8(0x01U, frame[0]);
    TEST_ASSERT_EQUAL_UINT8(0x06U, frame[1]);
    TEST_ASSERT_EQUAL_UINT8(0x07U, frame[2]);
    TEST_ASSERT_EQUAL_UINT8(0xD0U, frame[3]);
    TEST_ASSERT_EQUAL_UINT8(0x00U, frame[4]);
    TEST_ASSERT_EQUAL_UINT8(0x02U, frame[5]);
    const uint16_t crc = miot::modbus::computeCrc16(frame.data(), 6U);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(crc & 0xFFU), frame[6]);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>((crc >> 8U) & 0xFFU), frame[7]);
    TEST_ASSERT_FALSE(zeroRejected);
    TEST_ASSERT_FALSE(highRejected);
}

void test_parse_fc03_response_decodes_single_and_multi_registers() {
    // Arrange
    const std::vector<uint8_t> co2Resp = appendCrc({0x01U, 0x03U, 0x02U, 0x0BU, 0xB8U});
    const std::vector<uint8_t> thResp = appendCrc({0x02U, 0x03U, 0x04U, 0x02U, 0x92U, 0xFFU, 0x9BU});
    std::vector<uint16_t> regs;

    // Act
    const auto co2Status =
        miot::modbus::parseReadHoldingRegistersResponse(co2Resp.data(), co2Resp.size(), 1U, 1U, regs);

    // Assert
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::modbus::FrameStatus::Ok), static_cast<int>(co2Status));
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(regs.size()));
    TEST_ASSERT_EQUAL_HEX16(0x0BB8U, regs[0]);

    // Act
    const auto thStatus =
        miot::modbus::parseReadHoldingRegistersResponse(thResp.data(), thResp.size(), 2U, 2U, regs);

    // Assert
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::modbus::FrameStatus::Ok), static_cast<int>(thStatus));
    TEST_ASSERT_EQUAL_UINT32(2U, static_cast<uint32_t>(regs.size()));
    TEST_ASSERT_EQUAL_HEX16(0x0292U, regs[0]);
    TEST_ASSERT_EQUAL_HEX16(0xFF9BU, regs[1]);
}

void test_parse_fc03_response_rejects_bad_crc() {
    // Arrange
    std::vector<uint8_t> resp = appendCrc({0x01U, 0x03U, 0x02U, 0x0BU, 0xB8U});
    resp.back() ^= 0x01U;
    std::vector<uint16_t> regs{0x1234U};

    // Act
    const auto status =
        miot::modbus::parseReadHoldingRegistersResponse(resp.data(), resp.size(), 1U, 1U, regs);

    // Assert
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::modbus::FrameStatus::InvalidCrc),
                          static_cast<int>(status));
    TEST_ASSERT_TRUE(regs.empty());
}

void test_parse_fc03_response_rejects_wrong_slave_id_and_function() {
    // Arrange
    const std::vector<uint8_t> wrongSlave = appendCrc({0x02U, 0x03U, 0x02U, 0x01U, 0x90U});
    const std::vector<uint8_t> wrongFunc = appendCrc({0x01U, 0x04U, 0x02U, 0x01U, 0x90U});
    std::vector<uint16_t> regs;

    // Act
    const auto slaveStatus = miot::modbus::parseReadHoldingRegistersResponse(
        wrongSlave.data(), wrongSlave.size(), 1U, 1U, regs);
    const auto funcStatus = miot::modbus::parseReadHoldingRegistersResponse(
        wrongFunc.data(), wrongFunc.size(), 1U, 1U, regs);

    // Assert
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::modbus::FrameStatus::UnexpectedSlaveId),
                          static_cast<int>(slaveStatus));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::modbus::FrameStatus::UnexpectedFunction),
                          static_cast<int>(funcStatus));
}

void test_parse_fc03_response_detects_exception_frame() {
    // Arrange: Slave 1, FC03 | 0x80 = 0x83, exception code 0x02 (Illegal Data Address)
    const std::vector<uint8_t> excFrame = appendCrc({0x01U, 0x83U, 0x02U});
    std::vector<uint16_t> regs;

    // Act
    const auto status = miot::modbus::parseReadHoldingRegistersResponse(
        excFrame.data(), excFrame.size(), 1U, 1U, regs);

    // Assert
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::modbus::FrameStatus::ExceptionResponse),
                          static_cast<int>(status));
}

void test_parse_fc03_response_rejects_truncated_oversized_and_bytecount_mismatch() {
    // Arrange
    const std::vector<uint8_t> truncated = {0x01U, 0x03U, 0x02U, 0x00U};
    const std::vector<uint8_t> oversized = appendCrc({0x01U, 0x03U, 0x02U, 0x00U, 0x10U, 0x00U});
    const std::vector<uint8_t> badByteCount = appendCrc({0x01U, 0x03U, 0x04U, 0x00U, 0x10U});
    std::vector<uint16_t> regs;

    // Act & Assert
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::InvalidLength),
        static_cast<int>(miot::modbus::parseReadHoldingRegistersResponse(
            truncated.data(), truncated.size(), 1U, 1U, regs)));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::InvalidLength),
        static_cast<int>(miot::modbus::parseReadHoldingRegistersResponse(
            oversized.data(), oversized.size(), 1U, 1U, regs)));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::ByteCountMismatch),
        static_cast<int>(miot::modbus::parseReadHoldingRegistersResponse(
            badByteCount.data(), badByteCount.size(), 1U, 1U, regs)));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::InvalidArgument),
        static_cast<int>(miot::modbus::parseReadHoldingRegistersResponse(
            oversized.data(), oversized.size(), 1U, 0U, regs)));
}

void test_parse_fc06_response_validates_echo_and_rejects_mismatch() {
    // Arrange
    std::array<uint8_t, 8> req{};
    TEST_ASSERT_TRUE(miot::modbus::buildWriteSingleRegisterRequest(1U, 0x07D0U, 2U, req));

    const std::vector<uint8_t> wrongAddrEcho = appendCrc({0x01U, 0x06U, 0x07U, 0xD1U, 0x00U, 0x02U});
    const std::vector<uint8_t> wrongValEcho = appendCrc({0x01U, 0x06U, 0x07U, 0xD0U, 0x00U, 0x03U});
    const std::vector<uint8_t> excFrame = appendCrc({0x01U, 0x86U, 0x03U});

    // Act & Assert
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::Ok),
        static_cast<int>(miot::modbus::parseWriteSingleRegisterResponse(
            req.data(), req.size(), 1U, 0x07D0U, 2U)));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::EchoMismatch),
        static_cast<int>(miot::modbus::parseWriteSingleRegisterResponse(
            wrongAddrEcho.data(), wrongAddrEcho.size(), 1U, 0x07D0U, 2U)));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::EchoMismatch),
        static_cast<int>(miot::modbus::parseWriteSingleRegisterResponse(
            wrongValEcho.data(), wrongValEcho.size(), 1U, 0x07D0U, 2U)));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(miot::modbus::FrameStatus::ExceptionResponse),
        static_cast<int>(miot::modbus::parseWriteSingleRegisterResponse(
            excFrame.data(), excFrame.size(), 1U, 0x07D0U, 2U)));
}

}  // namespace

void runModbusCodecTests() {
    RUN_TEST(test_crc16_matches_datasheet_vectors);
    RUN_TEST(test_build_fc03_request_produces_expected_bytes_and_crc);
    RUN_TEST(test_build_fc03_request_rejects_invalid_slave_or_count);
    RUN_TEST(test_build_fc06_request_produces_valid_frame_and_rejects_invalid_slave);
    RUN_TEST(test_parse_fc03_response_decodes_single_and_multi_registers);
    RUN_TEST(test_parse_fc03_response_rejects_bad_crc);
    RUN_TEST(test_parse_fc03_response_rejects_wrong_slave_id_and_function);
    RUN_TEST(test_parse_fc03_response_detects_exception_frame);
    RUN_TEST(test_parse_fc03_response_rejects_truncated_oversized_and_bytecount_mismatch);
    RUN_TEST(test_parse_fc06_response_validates_echo_and_rejects_mismatch);
}

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace miot::modbus {

constexpr uint8_t kFuncReadHoldingRegisters = 0x03U;
constexpr uint8_t kFuncWriteSingleRegister = 0x06U;
constexpr uint8_t kExceptionMask = 0x80U;

constexpr uint8_t kMinUnicastSlaveId = 1U;
constexpr uint8_t kMaxUnicastSlaveId = 247U;
constexpr uint16_t kMinRegisterCount = 1U;
constexpr uint16_t kMaxRegisterCount = 125U;
constexpr size_t kMinExceptionFrameLen = 5U;
constexpr size_t kWriteSingleFrameLen = 8U;

enum class FrameStatus : uint8_t {
    Ok = 0,
    InvalidLength,
    InvalidCrc,
    UnexpectedSlaveId,
    UnexpectedFunction,
    ExceptionResponse,
    ByteCountMismatch,
    EchoMismatch,
    InvalidArgument
};

/**
 * Computes standard Modbus RTU CRC-16 (polynomial 0xA001, initial value 0xFFFF).
 */
uint16_t computeCrc16(const uint8_t* data, size_t len);

/**
 * Builds an 8-byte Modbus RTU FC03 (Read Holding Registers) request frame.
 *
 * @return false if slaveId is outside 1..247 or count is outside 1..125.
 */
bool buildReadHoldingRegistersRequest(uint8_t slaveId,
                                      uint16_t startAddr,
                                      uint16_t count,
                                      std::array<uint8_t, 8>& out);

/**
 * Builds an 8-byte Modbus RTU FC06 (Write Single Register) request frame.
 *
 * @return false if slaveId is outside 1..247.
 */
bool buildWriteSingleRegisterRequest(uint8_t slaveId,
                                     uint16_t regAddr,
                                     uint16_t value,
                                     std::array<uint8_t, 8>& out);

/**
 * Validates and decodes an FC03 response frame into big-endian 16-bit register values.
 */
FrameStatus parseReadHoldingRegistersResponse(const uint8_t* frame,
                                              size_t len,
                                              uint8_t expectedSlaveId,
                                              uint16_t expectedRegCount,
                                              std::vector<uint16_t>& outRegs);

/**
 * Validates an FC06 echo response frame against the expected slave ID, address, and value.
 */
FrameStatus parseWriteSingleRegisterResponse(const uint8_t* frame,
                                             size_t len,
                                             uint8_t expectedSlaveId,
                                             uint16_t expectedRegAddr,
                                             uint16_t expectedValue);

}  // namespace miot::modbus

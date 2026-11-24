#include "modbus/modbus_rtu_codec.hpp"

namespace miot::modbus {

namespace {

constexpr uint16_t kCrcInit = 0xFFFFU;
constexpr uint16_t kCrcPoly = 0xA001U;

bool isValidUnicastSlaveId(uint8_t slaveId) {
    return slaveId >= kMinUnicastSlaveId && slaveId <= kMaxUnicastSlaveId;
}

void writeU16Be(uint8_t* dst, uint16_t value) {
    dst[0] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
    dst[1] = static_cast<uint8_t>(value & 0xFFU);
}

uint16_t readU16Be(const uint8_t* src) {
    return static_cast<uint16_t>((static_cast<uint16_t>(src[0]) << 8U) |
                                 static_cast<uint16_t>(src[1]));
}

void appendCrcLe(std::array<uint8_t, 8>& frame) {
    const uint16_t crc = computeCrc16(frame.data(), 6U);
    frame[6] = static_cast<uint8_t>(crc & 0xFFU);
    frame[7] = static_cast<uint8_t>((crc >> 8U) & 0xFFU);
}

FrameStatus validateFrameHeaderAndCrc(const uint8_t* frame,
                                      size_t len,
                                      uint8_t expectedSlaveId,
                                      uint8_t expectedFunc) {
    if (frame == nullptr || len < kMinExceptionFrameLen) {
        return FrameStatus::InvalidLength;
    }

    const uint16_t expectedCrc = computeCrc16(frame, len - 2U);
    const uint16_t receivedCrc = static_cast<uint16_t>(frame[len - 2U]) |
                                 (static_cast<uint16_t>(frame[len - 1U]) << 8U);
    if (expectedCrc != receivedCrc) {
        return FrameStatus::InvalidCrc;
    }

    if (frame[0] != expectedSlaveId) {
        return FrameStatus::UnexpectedSlaveId;
    }

    if (frame[1] == static_cast<uint8_t>(expectedFunc | kExceptionMask)) {
        return (len == kMinExceptionFrameLen) ? FrameStatus::ExceptionResponse
                                              : FrameStatus::InvalidLength;
    }

    if (frame[1] != expectedFunc) {
        return FrameStatus::UnexpectedFunction;
    }

    return FrameStatus::Ok;
}

}  // namespace

uint16_t computeCrc16(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0U) {
        return kCrcInit;
    }

    uint16_t crc = kCrcInit;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(data[i]);
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 0x0001U) != 0U) {
                crc = static_cast<uint16_t>((crc >> 1U) ^ kCrcPoly);
            } else {
                crc >>= 1U;
            }
        }
    }
    return crc;
}

bool buildReadHoldingRegistersRequest(uint8_t slaveId,
                                      uint16_t startAddr,
                                      uint16_t count,
                                      std::array<uint8_t, 8>& out) {
    if (!isValidUnicastSlaveId(slaveId)) {
        return false;
    }
    if (count < kMinRegisterCount || count > kMaxRegisterCount) {
        return false;
    }

    out[0] = slaveId;
    out[1] = kFuncReadHoldingRegisters;
    writeU16Be(&out[2], startAddr);
    writeU16Be(&out[4], count);
    appendCrcLe(out);
    return true;
}

bool buildWriteSingleRegisterRequest(uint8_t slaveId,
                                     uint16_t regAddr,
                                     uint16_t value,
                                     std::array<uint8_t, 8>& out) {
    if (!isValidUnicastSlaveId(slaveId)) {
        return false;
    }

    out[0] = slaveId;
    out[1] = kFuncWriteSingleRegister;
    writeU16Be(&out[2], regAddr);
    writeU16Be(&out[4], value);
    appendCrcLe(out);
    return true;
}

FrameStatus parseReadHoldingRegistersResponse(const uint8_t* frame,
                                              size_t len,
                                              uint8_t expectedSlaveId,
                                              uint16_t expectedRegCount,
                                              std::vector<uint16_t>& outRegs) {
    outRegs.clear();

    if (expectedRegCount < kMinRegisterCount || expectedRegCount > kMaxRegisterCount) {
        return FrameStatus::InvalidArgument;
    }

    const FrameStatus hdrStatus =
        validateFrameHeaderAndCrc(frame, len, expectedSlaveId, kFuncReadHoldingRegisters);
    if (hdrStatus != FrameStatus::Ok) {
        return hdrStatus;
    }

    const size_t expectedByteCount = static_cast<size_t>(expectedRegCount) * 2U;
    const size_t expectedFrameLen = 5U + expectedByteCount;
    if (len != expectedFrameLen) {
        return FrameStatus::InvalidLength;
    }

    if (static_cast<size_t>(frame[2]) != expectedByteCount) {
        return FrameStatus::ByteCountMismatch;
    }

    outRegs.reserve(expectedRegCount);
    for (uint16_t i = 0; i < expectedRegCount; ++i) {
        const size_t offset = 3U + static_cast<size_t>(i) * 2U;
        outRegs.push_back(readU16Be(&frame[offset]));
    }

    return FrameStatus::Ok;
}

FrameStatus parseWriteSingleRegisterResponse(const uint8_t* frame,
                                             size_t len,
                                             uint8_t expectedSlaveId,
                                             uint16_t expectedRegAddr,
                                             uint16_t expectedValue) {
    const FrameStatus hdrStatus =
        validateFrameHeaderAndCrc(frame, len, expectedSlaveId, kFuncWriteSingleRegister);
    if (hdrStatus != FrameStatus::Ok) {
        return hdrStatus;
    }

    if (len != kWriteSingleFrameLen) {
        return FrameStatus::InvalidLength;
    }

    const uint16_t echoedAddr = readU16Be(&frame[2]);
    const uint16_t echoedVal = readU16Be(&frame[4]);
    if (echoedAddr != expectedRegAddr || echoedVal != expectedValue) {
        return FrameStatus::EchoMismatch;
    }

    return FrameStatus::Ok;
}

}  // namespace miot::modbus

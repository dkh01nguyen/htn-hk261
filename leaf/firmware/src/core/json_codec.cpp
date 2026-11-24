#include "core/json_codec.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>

namespace miot::core {

namespace {

void appendEscapedString(std::string& out, const std::string& value) {
    out.push_back('"');
    for (unsigned char ch : value) {
        switch (ch) {
            case '"':
                out.append("\\\"");
                break;
            case '\\':
                out.append("\\\\");
                break;
            case '\b':
                out.append("\\b");
                break;
            case '\f':
                out.append("\\f");
                break;
            case '\n':
                out.append("\\n");
                break;
            case '\r':
                out.append("\\r");
                break;
            case '\t':
                out.append("\\t");
                break;
            default:
                if (ch < 0x20U) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(ch));
                    out.append(buf);
                } else {
                    out.push_back(static_cast<char>(ch));
                }
                break;
        }
    }
    out.push_back('"');
}

void appendFloat1Decimal(std::string& out, float value) {
    const float safeVal = std::isfinite(value) ? value : 0.0f;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(safeVal));
    out.append(buf);
}

class JsonCursor {
public:
    explicit JsonCursor(const std::string& src)
        : src_(src), pos_(0U) {}

    void skipWhitespace() {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_])) != 0) {
            ++pos_;
        }
    }

    bool atEnd() const {
        return pos_ >= src_.size();
    }

    char peek() const {
        return atEnd() ? '\0' : src_[pos_];
    }

    bool consume(char expected) {
        skipWhitespace();
        if (peek() != expected) {
            return false;
        }
        ++pos_;
        return true;
    }

    bool parseString(std::string& out) {
        skipWhitespace();
        if (peek() != '"') {
            return false;
        }
        ++pos_;
        out.clear();

        while (!atEnd()) {
            const char ch = src_[pos_++];
            if (ch == '"') {
                return true;
            }
            if (static_cast<unsigned char>(ch) < 0x20U) {
                return false;
            }
            if (ch != '\\') {
                out.push_back(ch);
                continue;
            }
            if (atEnd()) {
                return false;
            }
            const char esc = src_[pos_++];
            switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u':
                    // Validate 4 hex digits; preserve basic ASCII if <= 0x7F.
                    if (pos_ + 4U > src_.size()) {
                        return false;
                    }
                    for (size_t i = 0; i < 4U; ++i) {
                        if (std::isxdigit(static_cast<unsigned char>(src_[pos_ + i])) == 0) {
                            return false;
                        }
                    }
                    pos_ += 4U;
                    out.push_back('?');
                    break;
                default:
                    return false;
            }
        }
        return false;
    }

    bool parseBool(bool& out) {
        skipWhitespace();
        if (src_.compare(pos_, 4U, "true") == 0) {
            pos_ += 4U;
            out = true;
            return true;
        }
        if (src_.compare(pos_, 5U, "false") == 0) {
            pos_ += 5U;
            out = false;
            return true;
        }
        return false;
    }

    bool parseUnsignedInt32(uint32_t& out) {
        skipWhitespace();
        if (atEnd() || std::isdigit(static_cast<unsigned char>(peek())) == 0) {
            return false;
        }

        uint64_t acc = 0ULL;
        const size_t start = pos_;
        while (!atEnd() && std::isdigit(static_cast<unsigned char>(src_[pos_])) != 0) {
            acc = acc * 10ULL + static_cast<uint64_t>(src_[pos_] - '0');
            if (acc > std::numeric_limits<uint32_t>::max()) {
                return false;
            }
            ++pos_;
        }

        if (pos_ == start) {
            return false;
        }

        // Reject fractional/exponential suffix when an integer is expected.
        const char next = peek();
        if (next == '.' || next == 'e' || next == 'E') {
            return false;
        }

        out = static_cast<uint32_t>(acc);
        return true;
    }

    bool skipValue(int depth = 0) {
        static constexpr int kMaxDepth = 16;
        if (depth > kMaxDepth) {
            return false;
        }

        skipWhitespace();
        const char ch = peek();
        if (ch == '"') {
            std::string ignored;
            return parseString(ignored);
        }
        if (ch == '{') {
            return skipObject(depth + 1);
        }
        if (ch == '[') {
            return skipArray(depth + 1);
        }
        if (src_.compare(pos_, 4U, "true") == 0) {
            pos_ += 4U;
            return true;
        }
        if (src_.compare(pos_, 5U, "false") == 0) {
            pos_ += 5U;
            return true;
        }
        if (src_.compare(pos_, 4U, "null") == 0) {
            pos_ += 4U;
            return true;
        }
        return skipNumber();
    }

private:
    bool skipObject(int depth) {
        if (!consume('{')) {
            return false;
        }
        skipWhitespace();
        if (peek() == '}') {
            ++pos_;
            return true;
        }
        while (true) {
            std::string key;
            if (!parseString(key) || !consume(':') || !skipValue(depth)) {
                return false;
            }
            skipWhitespace();
            if (peek() == '}') {
                ++pos_;
                return true;
            }
            if (!consume(',')) {
                return false;
            }
        }
    }

    bool skipArray(int depth) {
        if (!consume('[')) {
            return false;
        }
        skipWhitespace();
        if (peek() == ']') {
            ++pos_;
            return true;
        }
        while (true) {
            if (!skipValue(depth)) {
                return false;
            }
            skipWhitespace();
            if (peek() == ']') {
                ++pos_;
                return true;
            }
            if (!consume(',')) {
                return false;
            }
        }
    }

    bool skipNumber() {
        skipWhitespace();
        if (peek() == '-') {
            ++pos_;
        }
        if (atEnd() || std::isdigit(static_cast<unsigned char>(peek())) == 0) {
            return false;
        }
        while (!atEnd() && std::isdigit(static_cast<unsigned char>(src_[pos_])) != 0) {
            ++pos_;
        }
        if (!atEnd() && src_[pos_] == '.') {
            ++pos_;
            if (atEnd() || std::isdigit(static_cast<unsigned char>(src_[pos_])) == 0) {
                return false;
            }
            while (!atEnd() && std::isdigit(static_cast<unsigned char>(src_[pos_])) != 0) {
                ++pos_;
            }
        }
        if (!atEnd() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            ++pos_;
            if (!atEnd() && (src_[pos_] == '+' || src_[pos_] == '-')) {
                ++pos_;
            }
            if (atEnd() || std::isdigit(static_cast<unsigned char>(src_[pos_])) == 0) {
                return false;
            }
            while (!atEnd() && std::isdigit(static_cast<unsigned char>(src_[pos_])) != 0) {
                ++pos_;
            }
        }
        return true;
    }

    const std::string& src_;
    size_t pos_;
};

RemoteCommand mapCommandName(const std::string& cmdName) {
    if (cmdName == "poll_now") return RemoteCommand::PollNow;
    if (cmdName == "set_interval") return RemoteCommand::SetInterval;
    if (cmdName == "open_ap") return RemoteCommand::OpenAp;
    if (cmdName == "reboot") return RemoteCommand::Reboot;
    if (cmdName == "actuator") return RemoteCommand::Actuator;
    return RemoteCommand::Unknown;
}

}  // namespace

std::string encodeTelemetryJson(const TelemetrySnapshot& snap) {
    std::string out;
    out.reserve(220U);

    out.append("{\"node_id\":");
    appendEscapedString(out, snap.node_id);

    char numBuf[96];
    std::snprintf(numBuf,
                  sizeof(numBuf),
                  ",\"seq\":%u,\"uptime_s\":%u,\"rssi\":%d,\"sensors\":{\"co2_ppm\":%u,\"temperature_c\":",
                  static_cast<unsigned int>(snap.seq),
                  static_cast<unsigned int>(snap.uptime_s),
                  static_cast<int>(snap.rssi),
                  static_cast<unsigned int>(snap.co2_ppm));
    out.append(numBuf);

    appendFloat1Decimal(out, snap.temperature_c);
    out.append(",\"humidity_rh\":");
    appendFloat1Decimal(out, snap.humidity_rh);

    out.append("},\"valid\":{\"co2\":");
    out.append(snap.co2_valid ? "true" : "false");
    out.append(",\"th\":");
    out.append(snap.th_valid ? "true" : "false");
    out.append("}}");

    return out;
}

std::string encodeStatusJson(const std::string& nodeId,
                             bool online,
                             const std::string& ip,
                             const std::string& fwVersion) {
    std::string out;
    out.reserve(128U);

    out.append("{\"node_id\":");
    appendEscapedString(out, nodeId);
    out.append(",\"online\":");
    out.append(online ? "true" : "false");

    if (online || !ip.empty() || !fwVersion.empty()) {
        out.append(",\"ip\":");
        appendEscapedString(out, ip);
        out.append(",\"fw\":");
        appendEscapedString(out, fwVersion);
    }

    out.push_back('}');
    return out;
}

std::string encodeAckJson(const std::string& cmd, bool ok, const std::string& msg) {
    std::string out;
    out.reserve(128U);

    out.append("{\"cmd\":");
    appendEscapedString(out, cmd);
    out.append(",\"ok\":");
    out.append(ok ? "true" : "false");
    out.append(",\"message\":");
    appendEscapedString(out, msg);
    out.push_back('}');

    return out;
}

ParsedCommand parseCommandJson(const std::string& jsonStr) {
    ParsedCommand result{};
    JsonCursor cursor(jsonStr);

    if (!cursor.consume('{')) {
        return result;
    }

    cursor.skipWhitespace();
    if (cursor.peek() == '}') {
        return result;
    }

    bool hasCmd = false;
    while (true) {
        std::string key;
        if (!cursor.parseString(key) || !cursor.consume(':')) {
            return ParsedCommand{};
        }

        if (key == "cmd") {
            if (!cursor.parseString(result.cmd_name)) {
                return ParsedCommand{};
            }
            hasCmd = true;
        } else if (key == "poll_interval_ms") {
            if (!cursor.parseUnsignedInt32(result.poll_interval_ms)) {
                return ParsedCommand{};
            }
            result.has_poll_interval = true;
        } else if (key == "target") {
            if (!cursor.parseString(result.target)) {
                return ParsedCommand{};
            }
        } else if (key == "state") {
            if (!cursor.parseBool(result.actuator_state)) {
                return ParsedCommand{};
            }
            result.has_actuator_state = true;
        } else {
            if (!cursor.skipValue()) {
                return ParsedCommand{};
            }
        }

        cursor.skipWhitespace();
        if (cursor.peek() == '}') {
            cursor.consume('}');
            break;
        }
        if (!cursor.consume(',')) {
            return ParsedCommand{};
        }
    }

    cursor.skipWhitespace();
    if (!cursor.atEnd() || !hasCmd) {
        return ParsedCommand{};
    }

    result.type = mapCommandName(result.cmd_name);
    switch (result.type) {
        case RemoteCommand::PollNow:
        case RemoteCommand::OpenAp:
        case RemoteCommand::Reboot:
            result.valid = true;
            break;
        case RemoteCommand::SetInterval:
            result.valid = result.has_poll_interval;
            break;
        case RemoteCommand::Actuator:
            result.valid = !result.target.empty() && result.has_actuator_state;
            break;
        case RemoteCommand::Unknown:
        default:
            result.valid = false;
            break;
    }

    return result;
}

}  // namespace miot::core

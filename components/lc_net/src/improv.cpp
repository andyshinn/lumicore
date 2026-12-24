#include "improv.hpp"

#include <algorithm>

namespace lumicore::improv {

namespace {

constexpr std::string_view kHeader = "IMPROV\x01";  // the last byte is the protocol version
constexpr size_t kTypeAt = kHeader.size();
constexpr size_t kLengthAt = kTypeAt + 1;
constexpr size_t kDataAt = kLengthAt + 1;

std::string build_frame(Type type, std::string_view data) {
    std::string frame = "\n";
    frame += kHeader;
    frame += static_cast<char>(type);
    frame += static_cast<char>(data.size());
    frame += data;
    uint8_t checksum = 0;
    for (size_t i = 1; i < frame.size(); ++i) {
        checksum += static_cast<uint8_t>(frame[i]);
    }
    frame += static_cast<char>(checksum);
    frame += '\n';
    return frame;
}

// Reads a length-prefixed string from the front of `data`.
std::optional<std::string> take_string(std::span<const uint8_t>& data) {
    if (data.empty() || data.size() - 1 < data[0]) {
        return std::nullopt;
    }
    const auto text = data.subspan(1, data[0]);
    data = data.subspan(1 + text.size());
    return std::string(text.begin(), text.end());
}

}  // namespace

void Parser::reset() {
    position_ = 0;
    length_ = 0;
    data_.fill(0);
}

Parser::Result Parser::push(uint8_t byte) {
    if (position_ < kHeader.size()) {
        if (byte != static_cast<uint8_t>(kHeader[position_])) {
            position_ = 0;
        }
        if (byte == static_cast<uint8_t>(kHeader[position_])) {
            checksum_ = position_ == 0 ? byte : checksum_ + byte;
            ++position_;
        }
        return Result::Incomplete;
    }
    if (position_ == kDataAt + length_ && position_ >= kDataAt) {
        position_ = 0;
        return byte == checksum_ ? Result::Frame : Result::BadChecksum;
    }
    if (position_ == kTypeAt) {
        type_ = byte;
        length_ = 0;
    } else if (position_ == kLengthAt) {
        length_ = byte;
    } else {
        data_[position_ - kDataAt] = byte;
    }
    checksum_ += byte;
    ++position_;
    return Result::Incomplete;
}

std::optional<Rpc> parse_rpc(std::span<const uint8_t> data) {
    if (data.size() < 2 || data[1] != data.size() - 2) {
        return std::nullopt;
    }
    Rpc rpc{.command = static_cast<Command>(data[0]), .ssid = {}, .password = {}};
    switch (rpc.command) {
        case Command::WifiSettings:
            break;
        case Command::CurrentState:
        case Command::DeviceInfo:
        case Command::Scan:
            if (data.size() != 2) {
                return std::nullopt;
            }
            return rpc;
        default:
            return rpc;
    }
    data = data.subspan(2);
    auto ssid = take_string(data);
    auto password = take_string(data);
    if (!ssid || !password || !data.empty() || ssid->empty() || ssid->size() > 32 ||
        password->size() > 64) {
        return std::nullopt;
    }
    rpc.ssid = std::move(*ssid);
    rpc.password = std::move(*password);
    return rpc;
}

std::string build_state(State state) {
    const char value = static_cast<char>(state);
    return build_frame(Type::CurrentState, {&value, 1});
}

std::string build_error(Error error) {
    const char value = static_cast<char>(error);
    return build_frame(Type::ErrorState, {&value, 1});
}

std::string build_result(Command command, std::initializer_list<std::string_view> strings) {
    constexpr size_t kMaxData = 255;
    std::string data{static_cast<char>(command), 0};
    for (std::string_view text : strings) {
        if (data.size() >= kMaxData) {
            break;
        }
        text = text.substr(0, kMaxData - 1 - data.size());
        data += static_cast<char>(text.size());
        data += text;
    }
    data[1] = static_cast<char>(data.size() - 2);
    return build_frame(Type::RpcResult, data);
}

}  // namespace lumicore::improv

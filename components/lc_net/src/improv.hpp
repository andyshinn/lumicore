#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Improv Wi-Fi serial framing (https://www.improv-wifi.com/serial/). No ESP-IDF calls.
namespace lumicore::improv {

enum class Type : uint8_t { CurrentState = 1, ErrorState = 2, Rpc = 3, RpcResult = 4 };
enum class State : uint8_t { Stopped = 0, Ready = 2, Provisioning = 3, Provisioned = 4 };
enum class Error : uint8_t {
    None = 0,
    InvalidRpc = 1,
    UnknownRpc = 2,
    UnableToConnect = 3,
    Unknown = 0xFF,
};
// The serial protocol has no "identify": 0x02 means that only over Bluetooth.
enum class Command : uint8_t { WifiSettings = 1, CurrentState = 2, DeviceInfo = 3, Scan = 4 };

// Finds frames in a byte stream that may also contain other text.
class Parser {
   public:
    enum class Result { Incomplete, Frame, BadChecksum };

    Result push(uint8_t byte);
    // Also wipes the data, which may be a password. Call it once a result has been handled, and
    // when a frame stops halfway.
    void reset();
    // Valid after push() returns Frame, until the next push() or reset().
    Type type() const {
        return static_cast<Type>(type_);
    }
    std::span<const uint8_t> data() const {
        return {data_.data(), length_};
    }

   private:
    size_t position_ = 0;
    uint8_t checksum_ = 0;
    uint8_t type_ = 0;
    uint8_t length_ = 0;
    std::array<uint8_t, 255> data_ = {};
};

struct Rpc {
    Command command;
    std::string ssid;      // WifiSettings only
    std::string password;  // WifiSettings only; never log it
};

// Empty if the packet is malformed. The command may be one that is not listed above.
std::optional<Rpc> parse_rpc(std::span<const uint8_t> data);

// Each frame is on its own line, because clients look for frames at the start of a line.
std::string build_state(State state);
std::string build_error(Error error);
// Strings that do not fit in one frame are cut.
std::string build_result(Command command, std::initializer_list<std::string_view> strings);

}  // namespace lumicore::improv

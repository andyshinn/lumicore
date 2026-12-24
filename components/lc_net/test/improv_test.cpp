// c++ -std=c++20 -I../src improv_test.cpp ../src/improv.cpp -o /tmp/t && /tmp/t
#include "improv.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "printable.hpp"
#include "setup_ssid.hpp"

using namespace lumicore;
using namespace lumicore::improv;
using namespace std::string_literals;
using Result = Parser::Result;

#define CHECK(condition)                                           \
    do {                                                           \
        if (!(condition)) {                                        \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            exit(1);                                               \
        }                                                          \
    } while (0)

static std::string frame(uint8_t type, const std::string& data) {
    std::string out =
        "IMPROV\x01"s + static_cast<char>(type) + static_cast<char>(data.size()) + data;
    uint8_t sum = 0;
    for (char c : out) {
        sum += static_cast<uint8_t>(c);
    }
    return out + static_cast<char>(sum);
}

// Feeds everything and returns the results that were not Incomplete.
static std::vector<Result> feed(Parser& parser, const std::string& bytes) {
    std::vector<Result> results;
    for (char c : bytes) {
        if (Result result = parser.push(static_cast<uint8_t>(c)); result != Result::Incomplete) {
            results.push_back(result);
        }
    }
    return results;
}

static std::optional<Rpc> rpc(const std::string& data) {
    return parse_rpc({reinterpret_cast<const uint8_t*>(data.data()), data.size()});
}

static void test_parser() {
    const std::vector<Result> one{Result::Frame};
    const std::vector<Result> bad{Result::BadChecksum};
    const std::string request = frame(3, "\x02\x00"s);
    Parser parser;
    CHECK(feed(parser, request) == one);
    CHECK(parser.type() == Type::Rpc);
    CHECK(parser.data().size() == 2 && parser.data()[0] == 2);

    // Mixed with text, including a partial header directly before the real one.
    CHECK(feed(parser, "log line\nIMPIMPROV\x02IIMPRO" + request + "\n") == one);
    CHECK(feed(parser, request + request).size() == 2);

    std::string broken = request;
    broken.back() ^= 1;
    CHECK(feed(parser, broken) == bad);
    CHECK(feed(parser, request) == one);

    CHECK(feed(parser, frame(3, "")) == one);
    CHECK(parser.data().empty());
    CHECK(feed(parser, frame(3, std::string(255, '\xff'))) == one);
    CHECK(parser.data().size() == 255);

    // A cut-off frame swallows the next one unless the caller resets after a pause.
    CHECK(feed(parser, request.substr(0, 9)).empty());
    parser.reset();
    CHECK(feed(parser, request) == one);
}

static bool holds(const Parser& parser, std::string_view text) {
    return std::string_view(reinterpret_cast<const char*>(&parser), sizeof(parser)).find(text) !=
           std::string_view::npos;
}

static void test_wipe() {
    const std::string settings = frame(3, "\x01\x0b\x01"s + "a" + "\x08" + "hunter22");
    std::string broken = settings;
    broken.back() ^= 1;
    for (const std::string& bytes : {settings, broken, settings.substr(0, settings.size() - 1)}) {
        Parser parser;
        feed(parser, bytes);
        CHECK(holds(parser, "hunter22"));
        parser.reset();
        CHECK(!holds(parser, "hunter22"));
        CHECK(parser.data().empty());
        CHECK(feed(parser, settings) == std::vector<Result>{Result::Frame});
    }
}

static void test_printable() {
    CHECK(printable("Caf\xc3\xa9 5G") == "Caf\xc3\xa9 5G");
    CHECK(printable("a\n\r\x1b\x7f\x00z"s) == "a?????z");

    // A name that carries a forged reply no longer contains a frame.
    const std::string forged = "x" + build_state(State::Provisioned);
    Parser parser;
    CHECK(feed(parser, forged).size() == 1);
    CHECK(feed(parser, printable(forged)).empty());
}

static void test_rpc() {
    // The example from the specification.
    auto wifi = rpc("\x01\x1e\x0cMyWirelessAP\x10mysecurepassword"s);
    CHECK(wifi && wifi->command == Command::WifiSettings);
    CHECK(wifi->ssid == "MyWirelessAP" && wifi->password == "mysecurepassword");

    auto open = rpc("\x01\x05\x03"s + "abc" + "\x00"s);
    CHECK(open && open->ssid == "abc" && open->password.empty());

    CHECK(rpc("\x03\x00"s)->command == Command::DeviceInfo);
    CHECK(rpc("\x63\x00"s));  // unknown, but well formed

    CHECK(rpc("\x63\x01\x00"s));  // and its payload is unknown too

    // These take no payload.
    CHECK(!rpc("\x02\x01\x00"s));
    CHECK(!rpc("\x03\x01\x00"s));
    CHECK(!rpc("\x04\x01\x00"s));

    CHECK(!rpc(""));
    CHECK(!rpc("\x02"));
    CHECK(!rpc("\x02\x01"s));                            // length too long
    CHECK(!rpc("\x02\x00\x00"s));                        // length too short
    CHECK(!rpc("\x01\x00"s));                            // no SSID
    CHECK(!rpc("\x01\x02\x00\x00"s));                    // empty SSID
    CHECK(!rpc("\x01\x02\x05"s + "a"));                  // SSID past the end
    CHECK(!rpc("\x01\x02\x01"s + "a"));                  // no password length
    CHECK(!rpc("\x01\x04\x01"s + "a" + "\x05"s + "b"));  // password past the end
    CHECK(!rpc("\x01\x04\x01"s + "a" + "\x00"s + "b"));  // trailing data
    CHECK(!rpc("\x01\x23\x21"s + std::string(33, 'a') + "\x00"s));
    CHECK(!rpc("\x01\x44\x01"s + "a" + "\x41"s + std::string(65, 'b')));
}

static void test_build() {
    CHECK(build_state(State::Ready) == "\n" + frame(1, "\x02") + "\n");
    CHECK(build_error(Error::Unknown) == "\n" + frame(2, "\xff") + "\n");
    CHECK(build_result(Command::Scan, {}) == "\n" + frame(4, "\x04\x00"s) + "\n");
    CHECK(build_result(Command::DeviceInfo, {"ab", "", "c"}) ==
          "\n" + frame(4, "\x03\x06\x02"s + "ab" + "\x00\x01"s + "c") + "\n");

    // Oversized strings still give a valid frame.
    Parser parser;
    const std::string big(300, 'x');
    CHECK(feed(parser, build_result(Command::DeviceInfo, {big, big})).at(0) == Result::Frame);
    CHECK(parser.data().size() == 255 && parser.data()[1] == 253 && parser.data()[2] == 252);
}

static void test_setup_ssid() {
    const uint8_t mac[6] = {1, 2, 3, 4, 0x0A, 0xBC};
    CHECK(setup_ssid("Lumicore", mac) == "Lumicore-Setup-0ABC");
    CHECK(setup_ssid(std::string(21, 'a'), mac) == std::string(21, 'a') + "-Setup-0ABC");
    CHECK(setup_ssid(std::string(40, 'a'), mac).size() == 32);
    CHECK(setup_ssid(std::string(20, 'a') + "é", mac) == std::string(20, 'a') + "-Setup-0ABC");
}

int main() {
    test_parser();
    test_wipe();
    test_printable();
    test_rpc();
    test_build();
    test_setup_ssid();
    puts("improv: ok");
}

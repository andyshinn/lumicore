#include "lc_light/light.hpp"

#include <algorithm>
#include <atomic>
#include <new>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_private/esp_gpio_reserve.h"
#include "esp_task_wdt.h"
#include "frame_driver.hpp"
#include "frame_gate.hpp"

namespace lumicore {
namespace {

constexpr char TAG[] = "light";
constexpr BaseType_t kCore = 1;
constexpr UBaseType_t kPriority = 20;
constexpr uint32_t kStackBytes = 6144;
constexpr uint32_t kFirstFrameTimeoutMs = 2000;

constexpr int64_t kIdentifyUs = 4'000'000;
constexpr int64_t kIdentifyBlinkUs = 250'000;
constexpr uint8_t kIdentifyBrightness = 40;  // all pixels are white, so keep the current low

// One FastLED instance and one render task per device.
struct Shared {
    static_assert(std::atomic<LightState>::is_always_lock_free);
    std::atomic<LightState> state{LightState{}};
    std::atomic<bool> identify{false};
    std::atomic<float> fps{0};
    std::atomic<uint32_t> render_us{0};
    std::atomic<uint32_t> wire_us{0};
    std::atomic<uint32_t> max_late_us{0};
    FrameGate gate;
};
Shared shared;

struct StartArgs {
    DeviceConfig config;
    CRGB* pixels = nullptr;
};
StartArgs start_args;

// Result of the first frame. begin() may give up waiting, and its task may be gone by the time the
// render task has the answer, so neither refers to the other.
enum class Start : uint8_t { Pending, Running, Failed, TimedOut };
std::atomic<Start> start_result{Start::Pending};
StaticSemaphore_t start_done_storage;
SemaphoreHandle_t start_done = xSemaphoreCreateBinaryStatic(&start_done_storage);

bool settle_start(Start result) {
    Start expected = Start::Pending;
    return start_result.compare_exchange_strong(expected, result);
}

fl::EOrder to_fastled(ColorOrder order) {
    switch (order) {
        case ColorOrder::Rgb:
            return RGB;
        case ColorOrder::Rbg:
            return RBG;
        case ColorOrder::Grb:
            return GRB;
        case ColorOrder::Gbr:
            return GBR;
        case ColorOrder::Brg:
            return BRG;
        case ColorOrder::Bgr:
            return BGR;
    }
    return GRB;
}

template <typename Chipset>
fl::shared_ptr<FrameDriver> add_channel(const Chipset& chipset, const StartArgs& args) {
    using Bus = fl::BusTraits<fl::DefaultBus<Chipset>::value>;
    auto driver = fl::make_shared<FrameDriver>(Bus::instancePtr());
    fl::ChannelManager::registry().addDriver(0, driver);

    fl::ChannelOptions options;
    options.mDitherMode = DISABLE_DITHER;
    if (args.config.pixel_type == PixelType::Sk6812Rgbw) {
        options.mWhiteCfg = fl::Rgbw();  // moves the common part of R, G and B into W
    }
    FastLED.add(fl::ChannelConfig(chipset,
                                  fl::span<CRGB>(args.pixels, args.config.led_count),
                                  to_fastled(args.config.color_order),
                                  options));
    return driver;
}

fl::shared_ptr<FrameDriver> start_output(const StartArgs& args) {
    const DeviceConfig& config = args.config;
    switch (config.pixel_type) {
        case PixelType::Apa102:
            return add_channel(
                fl::SpiChipsetConfig(config.data_pin, config.clock_pin, fl::SpiEncoder::apa102()),
                args);
        case PixelType::Sk6812Rgbw:
            return add_channel(fl::makeClockless<fl::TIMING_SK6812>(config.data_pin), args);
        case PixelType::Ws2812:
            break;
    }
    return add_channel(fl::makeClockless<fl::TIMING_WS2812_800KHZ>(config.data_pin), args);
}

class Renderer {
   public:
    Renderer(const StartArgs& args)
        : pixels_(args.pixels),
          count_(args.config.led_count),
          driver_(start_output(args)) {}

    bool render_frame() {
        const int64_t now = esp_timer_get_time();
        const LightState state = shared.state;

        if (shared.identify.exchange(false)) {
            identify_until_ = now + kIdentifyUs;
        }
        if (now < identify_until_) {
            const bool lit = (identify_until_ - now) / kIdentifyBlinkUs % 2;
            fill_solid(pixels_, count_, CRGB::White);
            FastLED.setBrightness(lit ? kIdentifyBrightness : 0);
        } else {
            const uint8_t hue = now / 10'000;  // one step per 10 ms at any frame rate
            fill_rainbow(pixels_, count_, hue, 7);
            FastLED.setBrightness(state.on ? state.brightness : 0);
        }
        FastLED.show();

        shared.wire_us = driver_->wire_us();
        shared.render_us = esp_timer_get_time() - now - driver_->wire_us();
        return driver_->sent();
    }

    const char* driver_name() {
        name_ = driver_->getName();
        return name_.c_str();
    }

   private:
    CRGB* pixels_;
    int count_;
    fl::shared_ptr<FrameDriver> driver_;
    fl::string name_;
    int64_t identify_until_ = 0;
};

// Lateness is how much longer than one period ago the previous frame started.
class FrameClock {
   public:
    void frame_started() {
        const int64_t now = esp_timer_get_time();
        if (previous_start_ != 0) {
            const int64_t late = now - previous_start_ - period_us_;
            if (late > int64_t(shared.max_late_us.load())) {
                shared.max_late_us = late;
            }
        }
        previous_start_ = now;

        if (now - window_start_ >= 1'000'000) {
            shared.fps = frames_ * 1e6f / (now - window_start_);
            window_start_ = now;
            frames_ = 0;
        }
        ++frames_;
    }

    void wait_for_next() {
        const uint32_t fps = std::clamp<uint32_t>(shared.state.load().target_fps, 1, 1000);
        // Carry the remainder, so that 60 FPS is not rounded to 16 ms per frame.
        carry_ += configTICK_RATE_HZ % fps;
        TickType_t ticks = configTICK_RATE_HZ / fps;
        if (carry_ >= fps) {
            carry_ %= fps;
            ++ticks;
        }
        period_us_ = ticks * portTICK_PERIOD_MS * 1000;
        if (xTaskDelayUntil(&wake_, ticks) == pdFALSE) {
            wake_ = xTaskGetTickCount();  // behind: skip the missed frames
        }
    }

   private:
    TickType_t wake_ = xTaskGetTickCount();
    uint32_t carry_ = 0;
    int64_t period_us_ = 0;
    int64_t previous_start_ = 0;
    int64_t window_start_ = esp_timer_get_time();
    uint32_t frames_ = 0;
};

// Output stays off until a reboot. The task is kept, because a late LED interrupt may still notify
// it, and the gate is open, so flash writes carry on.
[[noreturn]] void stop_output() {
    shared.fps = 0;
    for (;;) {
        vTaskSuspend(nullptr);
    }
}

void render_task(void*) {
    static Renderer renderer(start_args);
    const bool first_sent = renderer.render_frame();
    const bool settled = settle_start(first_sent ? Start::Running : Start::Failed);
    xSemaphoreGive(start_done);
    if (!first_sent || !settled) {
        stop_output();
    }
    ESP_LOGI(TAG,
             "%u LEDs on GPIO%d, FastLED driver %s",
             start_args.config.led_count,
             start_args.config.data_pin,
             renderer.driver_name());

    esp_task_wdt_add(nullptr);
    FrameClock clock;
    for (;;) {
        esp_task_wdt_reset();
        if (!shared.gate.try_begin_frame()) {
            shared.gate.wait_while_paused(pdMS_TO_TICKS(1000));
            continue;
        }
        clock.frame_started();
        const bool sent = renderer.render_frame();
        shared.gate.end_frame();
        if (!sent) {
            ESP_LOGE(TAG, "A frame was not sent. LED output is off until a restart");
            esp_task_wdt_delete(nullptr);
            stop_output();
        }
        clock.wait_for_next();
    }
}

bool usable_pin(int pin) {
    return pin >= 0 && pin < GPIO_NUM_MAX && GPIO_IS_VALID_OUTPUT_GPIO(pin) &&
           !esp_gpio_is_reserved(BIT64(pin));  // flash and PSRAM
}

}  // namespace

esp_err_t Light::begin(const DeviceConfig& config, const LightState& state) {
    if (start_args.pixels != nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    if (config.led_count == 0 || config.led_count > kMaxPixels || !usable_pin(config.data_pin)) {
        return ESP_ERR_INVALID_ARG;
    }
#if CONFIG_IDF_TARGET_ESP32S3
    if (config.pixel_type == PixelType::Apa102) {
        // FastLED's LCD_SPI driver rebuilds its panel IO inside an interrupt for longer frames, and
        // also drives GPIO0 and GPIO21. A real SPI backend is planned for M8.
        ESP_LOGE(TAG, "APA102 is not supported on the ESP32-S3 yet");
        return ESP_ERR_NOT_SUPPORTED;
    }
#endif
    if (config.pixel_type == PixelType::Apa102 &&
        (!usable_pin(config.clock_pin) || config.clock_pin == config.data_pin)) {
        return ESP_ERR_INVALID_ARG;
    }

    shared.state = state;
    start_args.config = config;
    start_args.pixels = new (std::nothrow) CRGB[config.led_count];
    if (start_args.pixels == nullptr) {
        return ESP_ERR_NO_MEM;
    }

    if (xTaskCreatePinnedToCore(render_task,
                                "render",
                                kStackBytes,
                                nullptr,
                                kPriority,
                                nullptr,
                                kCore) != pdPASS) {
        delete[] start_args.pixels;
        start_args.pixels = nullptr;
        return ESP_ERR_NO_MEM;
    }
    xSemaphoreTake(start_done, pdMS_TO_TICKS(kFirstFrameTimeoutMs));
    if (settle_start(Start::TimedOut)) {
        return ESP_ERR_TIMEOUT;
    }
    return start_result == Start::Running ? ESP_OK : ESP_FAIL;
}

void Light::set_state(const LightState& state) {
    shared.state = state;
}

LightState Light::state() const {
    return shared.state;
}

LightStats Light::stats() const {
    return {
        .fps = shared.fps,
        .render_us = shared.render_us,
        .wire_us = shared.wire_us,
        .max_late_us = shared.max_late_us,
    };
}

void Light::identify() {
    shared.identify = true;
}

bool Light::pause_for_flash(uint32_t timeout_ms) {
    return shared.gate.pause(pdMS_TO_TICKS(timeout_ms));
}

void Light::resume_after_flash() {
    shared.gate.resume();
}

}  // namespace lumicore

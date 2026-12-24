#pragma once

#include "FastLED.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace lumicore {

// Wraps the FastLED driver for one chipset family and waits for the end of each transmission
// itself. FastLED's own wait has two problems: it asks lwIP on core 0 about WiFi every millisecond,
// and its end-of-frame interrupt callback runs from flash, which crashes if a frame ends while
// the flash cache is off.
class FrameDriver final : public fl::IChannelDriver {
   public:
    // Call from the render task: it is the one woken when a frame ends.
    explicit FrameDriver(fl::shared_ptr<fl::IChannelDriver> inner) : inner_(inner) {
        inner_->setPollNeededCallback({on_frame_done, xTaskGetCurrentTaskHandle()});
    }

    void enqueue(fl::ChannelDataPtr data) noexcept override {
        inner_->enqueue(data);
    }

    void show() noexcept override {
        sent_ = false;
        const int64_t start = esp_timer_get_time();
        inner_->show();
        wait();
        wire_us_ = esp_timer_get_time() - start;
    }

    DriverState poll() noexcept override {
        wait();
        return DriverState::READY;
    }

    fl::string getName() const noexcept override {
        return inner_->getName();
    }
    Capabilities getCapabilities() const noexcept override {
        return inner_->getCapabilities();
    }
    bool canHandle(const fl::ChannelDataPtr& data) const noexcept override {
        return inner_->canHandle(data);
    }

    // Whether the last frame reached the hardware: FastLED only logs a failed setup.
    bool sent() const {
        return sent_;
    }
    uint32_t wire_us() const {
        return wire_us_;
    }

   private:
    static void IRAM_ATTR on_frame_done(void* task) {
        BaseType_t woken = pdFALSE;
        vTaskNotifyGiveFromISR(static_cast<TaskHandle_t>(task), &woken);
        portYIELD_FROM_ISR(woken);
    }

    void wait() {
        for (;;) {
            const DriverState state = inner_->poll();
            if (state == DriverState::READY || state == DriverState::ERROR) {
                return;
            }
            sent_ = true;
            ulTaskNotifyTake(pdTRUE, 1);  // the I2S driver never notifies, so also poll
        }
    }

    fl::shared_ptr<fl::IChannelDriver> inner_;
    bool sent_ = false;
    uint32_t wire_us_ = 0;
};

}  // namespace lumicore

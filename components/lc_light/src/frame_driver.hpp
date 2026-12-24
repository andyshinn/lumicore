#pragma once

#include <atomic>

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
        inner_->setPollNeededCallback({on_frame_done, this});
    }

    void enqueue(fl::ChannelDataPtr data) noexcept override {
        frame_ = data;
        inner_->enqueue(data);
    }

    // Returns when the frame has been sent or has failed.
    void show() noexcept override {
        const int64_t start = esp_timer_get_time();
        done_ = false;
        inner_->show();
        sent_ = frame_ && wait(start);
        wire_us_ = esp_timer_get_time() - start;
    }

    DriverState poll() noexcept override {
        return DriverState::READY;  // show() has already waited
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

    // Whether the last frame was sent completely. After a failure, do not show another one.
    bool sent() const {
        return sent_;
    }
    uint32_t wire_us() const {
        return wire_us_;
    }

   private:
    static void IRAM_ATTR on_frame_done(void* context) {
        auto* self = static_cast<FrameDriver*>(context);
        self->done_ = true;
        BaseType_t woken = pdFALSE;
        vTaskNotifyGiveFromISR(self->task_, &woken);
        portYIELD_FROM_ISR(woken);
    }

    bool wait(int64_t start) {
        // At least 1.6 times the wire time, plus room for a slow flash write.
        const int64_t limit_us = int64_t(frame_->getSize()) * 8 * 2 + 250'000;
        // The I2S driver never calls on_frame_done, but marks only an accepted frame as in use.
        // The RMT driver marks every frame, and stays busy for ever if it could not start one.
        const bool accepted = frame_->isSpi() && frame_->isInUse();
        for (;;) {
            // Read the clock first: a flash write may stop this task between the two.
            const bool expired = esp_timer_get_time() - start > limit_us;
            const DriverState state = inner_->poll();
            if (state == DriverState::READY) {
                return accepted || done_;
            }
            if (state == DriverState::ERROR || expired) {
                return false;
            }
            ulTaskNotifyTake(pdTRUE, 1);
        }
    }

    fl::shared_ptr<fl::IChannelDriver> inner_;
    fl::ChannelDataPtr frame_;
    TaskHandle_t task_ = xTaskGetCurrentTaskHandle();
    std::atomic<bool> done_{false};
    bool sent_ = false;
    uint32_t wire_us_ = 0;
};

}  // namespace lumicore

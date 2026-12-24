#pragma once

#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace lumicore {

// Lets another task hold the render task between frames. The render side never waits for a lock:
// it only waits while a pause is actually in force.
class FrameGate {
   public:
    FrameGate() {
        xSemaphoreGive(callers_);
    }

    // Render task. False while paused; call again after wait_while_paused().
    bool try_begin_frame() {
        State expected = State::Idle;
        return state_.compare_exchange_strong(expected, State::Busy);
    }

    // Render task. Returns after at most `ticks`, so the caller can feed the watchdog.
    void wait_while_paused(TickType_t ticks) {
        if (state_ == State::Paused) {
            xSemaphoreTake(resumed_, ticks);
        }
    }

    // Render task.
    void end_frame() {
        for (;;) {
            State expected = State::Busy;
            if (state_.compare_exchange_strong(expected, State::Idle)) {
                return;
            }
            expected = State::Requested;
            if (state_.compare_exchange_strong(expected, State::Paused)) {
                xSemaphoreGive(paused_);
                return;
            }
        }
    }

    bool pause(TickType_t ticks) {
        const TickType_t start = xTaskGetTickCount();
        if (xSemaphoreTake(callers_, ticks) != pdTRUE) {
            return false;
        }
        xSemaphoreTake(resumed_, 0);  // left over if the render task did not wait last time
        for (;;) {
            State expected = State::Idle;
            if (state_.compare_exchange_strong(expected, State::Paused)) {
                return true;
            }
            expected = State::Busy;
            if (state_.compare_exchange_strong(expected, State::Requested)) {
                break;
            }
        }
        const TickType_t elapsed = xTaskGetTickCount() - start;
        if (xSemaphoreTake(paused_, elapsed < ticks ? ticks - elapsed : 0) == pdTRUE) {
            return true;
        }
        State expected = State::Requested;
        if (state_.compare_exchange_strong(expected, State::Busy)) {
            xSemaphoreGive(callers_);
            return false;
        }
        xSemaphoreTake(paused_, portMAX_DELAY);  // the frame ended just after the timeout
        return true;
    }

    void resume() {
        State expected = State::Paused;
        if (state_.compare_exchange_strong(expected, State::Idle)) {
            xSemaphoreGive(resumed_);
            xSemaphoreGive(callers_);
        }
    }

   private:
    enum class State : uint8_t { Idle, Busy, Requested, Paused };

    std::atomic<State> state_{State::Idle};
    StaticSemaphore_t storage_[3];
    SemaphoreHandle_t callers_ = xSemaphoreCreateBinaryStatic(&storage_[0]);
    SemaphoreHandle_t paused_ = xSemaphoreCreateBinaryStatic(&storage_[1]);
    SemaphoreHandle_t resumed_ = xSemaphoreCreateBinaryStatic(&storage_[2]);
};

}  // namespace lumicore

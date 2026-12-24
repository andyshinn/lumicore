#pragma once

namespace lumicore {

// A value and what flash holds of it. The caller does the locking.
template <typename T>
struct Saved {
    const char* path;
    const char* temp_path;
    T value{};
    T on_flash{};
    bool on_flash_valid = false;  // false if the file is missing or needed repair
    bool dirty = false;

    void set(const T& next) {
        value = next;
        update();
    }

    // The value may have changed again during the write, so dirty can still be true after this.
    void written(const T& stored) {
        on_flash = stored;
        on_flash_valid = true;
        update();
    }

   private:
    void update() {
        dirty = !on_flash_valid || value != on_flash;
    }
};

}  // namespace lumicore

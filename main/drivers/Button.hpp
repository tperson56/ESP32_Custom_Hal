#pragma once

#include <atomic>
#include <cstdint>

#include "hal/Gpio.hpp"
#include "core/Event.hpp"
#include "esp_timer.h"
#include "core/EventQueue.hpp"

static_assert(
    std::atomic<uint32_t>::is_always_lock_free,
    "Device generation must be lock-free"
);

class Button
{
public:
    using Callback = void (*)(void*);

    Button(
        uint32_t id,
        gpio_num_t pin,
        EventQueue& queue,
        Callback callback,
        void* context = nullptr,
        uint32_t debounceMs = 30);

    Button(const Button&) = delete;
    Button& operator=(const Button&) = delete;

    ~Button();

    void handleEvent(const Event& event);
    void recover();
    // Must be called from task context.
    //
    // The application must stop dispatching events to this
    // Button before destrying it.
    //
    // The EventQueue must outlive this Button.
    //
    // Do not destroy a Button while another task is
    // executing one of its methods.
    void stop();

    uint32_t id() const;
    uint32_t generation() const;


private:
    struct CallbackContext
    {
        EventQueue* queue = nullptr;
        uint32_t deviceId = 0;
        std::atomic<uint32_t> generation{1};
        std::atomic<bool> enabled{false};
    };

    static void isrHandler(void* arg);
    static void debounceCallback(void* arg);

    Gpio gpio_;
    gpio_num_t pin_;
    EventQueue& queue_;

    Callback callback_;
    void* context_;

    esp_timer_handle_t debounceTimer_ = nullptr;
    uint64_t debounceUs_;

    bool debouncing_ = false;
    bool wasPressed_ = false;

    int64_t lastEdgeUs_ = 0;
    bool active_ = true;

    const uint32_t id_;
    std::atomic<uint32_t> generation_{1};

    CallbackContext callbackContext_;
};
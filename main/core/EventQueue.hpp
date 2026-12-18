#pragma once

#include <atomic>

static_assert(
    std::atomic<uint32_t>::is_always_lock_free,
    "ISR drop counters must be lock-free"
);

#include <cstdint>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "core/Event.hpp"

class EventQueue
{
public:
    explicit EventQueue(UBaseType_t capacity = 32)
    {
        queue_ = xQueueCreate(capacity, sizeof(Event));
        configASSERT(queue_ != nullptr);
    }

    EventQueue(const EventQueue&) = delete;
    EventQueue& operator=(const EventQueue&) = delete;

    ~EventQueue()
    {
        vQueueDelete(queue_);
    }

    bool send(const Event& event)
    {
        if(xQueueSend(queue_, &event, 0) == pdPASS)
        {
            return true;
        }

        // Count task-context failures.
        droppedTask_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }

    bool sendFromISR(const Event& event, BaseType_t* taskWoken)
    {
        if(xQueueSendFromISR(queue_, &event, taskWoken) == pdPASS)
        {
            return true;
        }

        // ISR-side failures are counted separately.
        droppedISR_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }

    bool receive(Event& event, TickType_t timeout)
    {
        return xQueueReceive(queue_, &event, timeout) == pdPASS;
    }

    uint32_t droppedTask() const
    {
        return droppedTask_.load(
            std::memory_order_relaxed
        );
    }

    uint32_t droppedISR() const
    {
        return droppedISR_.load(
            std::memory_order_relaxed
        );
    }

private:
    QueueHandle_t queue_ = nullptr;

    std::atomic<uint32_t> droppedTask_{0};
    std::atomic<uint32_t> droppedISR_{0};
};
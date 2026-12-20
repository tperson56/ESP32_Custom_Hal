#pragma once

#include <cstdint>

enum class EventType
{
    ButtonEdge,
    ButtonCheck,
    TimerTick,
    TimerOnce
};

struct Event
{
    EventType type;
    uint32_t sourceId;
    uint32_t generation;
};
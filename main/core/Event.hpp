#pragma once

enum class EventType
{
    ButtonEdge,
    ButtonCheck,
    TimerTick
};

struct Event
{
    EventType type;
    void* source;
};
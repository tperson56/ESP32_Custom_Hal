#pragma once

#include <cstddef>
#include <cstdint>

#include "core/Event.hpp"
#include "drivers/Button.hpp"

class DeviceRegistry
{
    public:
        static constexpr size_t MaxDevices = 8;

        DeviceRegistry() = default;

        DeviceRegistry(const DeviceRegistry&) = delete;
        DeviceRegistry& operator=(const DeviceRegistry&) = delete;

        bool registerButton(Button& button)
        {
            if(findButton(button.id()) != nullptr)
            {
                return false;
            }

            for(auto& entry : entries_)
            {
                if(entry == nullptr)
                {
                    entry = &button;
                    return true;
                }
            }

            return false;
        }

        bool unregisterButton(uint32_t id)
        {
            for(auto& entry : entries_)
            {
                if(entry != nullptr && entry->id() == id)
                {
                    entry = nullptr;
                    return true;
                }
            }

            return false;
        }

        bool dispatch(const Event& event)
        {
            if(event.type != EventType::ButtonEdge &&
                event.type != EventType::ButtonCheck)
            {
                ++rejectedEvents_;
                return false;
            }

            Button* button = findButton(event.sourceId);

            if(button == nullptr ||
                button->generation() != event.generation)
            {
                ++rejectedEvents_;
                return false;
            }

            button->handleEvent(event);

            ++dispatchedEvents_;

            return true;
        }

        uint32_t rejectedEvents() const { return rejectedEvents_; }

        uint32_t dispatchedEvents() const { return dispatchedEvents_; }

    private:
        
        Button* findButton(uint32_t id)
        {
            for(auto* entry : entries_)
            {
                if(entry != nullptr && entry->id() == id)
                {
                    return entry;
                }
            }

            return nullptr;
        }

        Button* entries_[MaxDevices] = {};

        uint32_t rejectedEvents_ = 0;
        uint32_t dispatchedEvents_ = 0;
};
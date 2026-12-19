#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "core/Event.hpp"

#include "hal/Timer.hpp"

#include "drivers/Led.hpp"
#include "drivers/Button.hpp"

#include "core/DeviceRegistry.hpp"
#include "hal/GpTimer.hpp"


// Runs in task context, not interrupt context.
void onButtonPressed(void* context)
{
    auto* led = static_cast<Led*>(context);

    led->toggle();

    printf("Button pressed! LED: %s\n",
            led->isOn() ? "ON" : "OFF");
}

// Runs in the ESP timer task.
void onTimerTick(void* context)
{
    auto* queue = static_cast<EventQueue*>(context);

    Event event{
        EventType::TimerTick,
        0,
        0
    };

    queue->send(event);
}

bool onGpTimerAlarm(void* context)
{
    auto* queue = static_cast<EventQueue*>(context);

    Event event{
        EventType::TimerTick, 0,0
    };

    BaseType_t taskWoken = pdFALSE;

    queue->sendFromISR(
        event,
        &taskWoken
    );

    return taskWoken == pdTRUE;
}

extern "C" void app_main(void)
{
    EventQueue eventQueue(32);

    // Install GPIO ISR service once.
    esp_err_t err = gpio_install_isr_service(0);

    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
    {
        ESP_ERROR_CHECK(err);
    }

    Led led(GPIO_NUM_18);

    Button button(
        1,
        GPIO_NUM_19,
        eventQueue,
        onButtonPressed,
        &led
    );

    DeviceRegistry registry;

    configASSERT(
        registry.registerButton(button)
    );

    Timer heartbeat(
        "heartbeat",
        onTimerTick,
        &eventQueue
    );

    //heartbeat.startPeriodic(1000000);
    GpTimer hardwareTimer(
        1000000,
        onGpTimerAlarm,
        &eventQueue
    );

    hardwareTimer.startPeriodic(1000000);

    printf("Application started\n");

    Event event;

    static uint32_t previousDropped = 0;

    while (true)
    {
        if (eventQueue.receive(
            event,
            pdMS_TO_TICKS(20)))
        {
            switch (event.type)
            {
                case EventType::ButtonEdge:
                case EventType::ButtonCheck:
                {
                    registry.dispatch(event);
                    break;
                }

                case EventType::TimerTick:
                {
                    printf("Heartbeat\n");
                    break;
                }
            }
            button.recover();

            const uint32_t dropped =
                eventQueue.droppedTask() +
                eventQueue.droppedISR();
            
            if(dropped != previousDropped)
            {
                printf(
                    "WARNING: Dropped events: %lu\n",
                    static_cast<unsigned long>(dropped)
                );

                previousDropped = dropped;
            }
        }

        uint32_t dropped = eventQueue.droppedTask() + eventQueue.droppedISR();

        if(dropped != previousDropped)
        {
            printf("WARNING: Dropped events: %lu\n", static_cast<unsigned long>(dropped));

            previousDropped = dropped;
        }

    }
    
}

void stopButton(
    Button& button,
    DeviceRegistry& registry)
{
    // Prevent new hardware events.
    button.stop();

    // Remove the button from event dispatch.
    registry.unregisterButton(button.id());
}
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "core/Event.hpp"

#include "hal/Timer.hpp"

#include "drivers/Led.hpp"
#include "drivers/Button.hpp"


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
    QueueHandle_t queue =
        static_cast<QueueHandle_t>(context);

    Event event{
        EventType::TimerTick,
        nullptr
    };

    xQueueSend(queue, &event, 0);
}

extern "C" void app_main(void)
{
    QueueHandle_t eventQueue =
        xQueueCreate(32, sizeof(Event));

    configASSERT(eventQueue != nullptr);

    // Install GPIO ISR service once.
    esp_err_t err = gpio_install_isr_service(0);

    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
    {
        ESP_ERROR_CHECK(err);
    }

    Led led(GPIO_NUM_18);

    Button button(
        GPIO_NUM_19,
        eventQueue,
        onButtonPressed,
        &led
    );

    Timer heartbeat(
        "heartbeat",
        onTimerTick,
        eventQueue
    );

    heartbeat.startPeriodic(1000000);

    printf("Application started\n");

    Event event;

    while (true)
    {
        if (xQueueReceive(
            eventQueue,
            &event,
            portMAX_DELAY) == pdTRUE)
        {
            switch (event.type)
            {
                case EventType::ButtonEdge:
                case EventType::ButtonCheck:
                {
                    auto* source = 
                        static_cast<Button*>(event.source);
                    
                    if (source != nullptr)
                    {
                        source->handleEvent(event.type);
                    }

                    break;
                }

                case EventType::TimerTick:
                {
                    printf("Heartbeat\n");
                    break;
                }
            }
        }

    }
}
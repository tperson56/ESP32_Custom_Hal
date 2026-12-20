#include <stdio.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "core/Event.hpp"

#include "hal/Timer.hpp"
#include "hal/Pwm.hpp"
#include "hal/Uart.hpp"

#include "drivers/Led.hpp"
#include "drivers/Button.hpp"
#include "drivers/PwmLed.hpp"

#include "core/DeviceRegistry.hpp"
#include "core/LineParser.hpp"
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

bool onOneShotAlarm(void* context)
{
    auto* queue =
        static_cast<EventQueue*>(context);

    Event event{
        EventType::TimerOnce,
        0,
        0
    };

    BaseType_t taskWoken = pdFALSE;

    queue->sendFromISR(event, &taskWoken);
    return taskWoken == pdTRUE;
}

void onBrightnessButtonPressed(void* context)
{
    auto* led = static_cast<PwmLed*>(context);

    if(led == nullptr) { return; }

    led->nextBrightness();
    printf(
        "LED brightness: %u%%\n",
        static_cast<unsigned>(led->brightness())
    );
}

void testUartLoopback()
{
    printf("\n=== UART Loopback Test ===\n");

    Uart::Config config;
    config.port = UART_NUM_2;
    config.txPin = GPIO_NUM_17;
    config.rxPin = GPIO_NUM_16;
    config.baudRate = 115200;

    Uart uart(config);

    const char* message = "Hello from ESP32 UART!";
    const size_t messageLength = std::strlen(message);
    uint8_t rxBuffer[64] = {};

    // Transmit the test message
    int bytesWritten = uart.writeString(message);
    printf("Bytes written: %d\n", bytesWritten);

    if(bytesWritten != static_cast<int>(messageLength)){
        printf("UART TEST FAILED: Write error\n");
        return;
    }

    // Wait until transmission is complete
    if(!uart.flush(pdMS_TO_TICKS(1000))){
        printf("UART TEST FAILED: TX timeout\n");
        return;
    }

    // Receive the transmitted bytes
    size_t totalReceived = 0;
    while(totalReceived < messageLength){
        int bytesRead = uart.read(rxBuffer + totalReceived, messageLength - totalReceived, pdMS_TO_TICKS(1000));
        if(bytesRead <=0){
            printf("UART TEST FAILED: RX timeout/error\n");
            return;
        }
        totalReceived += static_cast<size_t>(bytesRead);
    }

    // Compare transmitted and received data
    if(std::memcmp(message, rxBuffer, messageLength) == 0){
        printf("UART LOOPBACK PASSED\n");
        printf("Received: %.*s\n", static_cast<int>(totalReceived), reinterpret_cast<const char*>(rxBuffer));
    }
    else{ printf("UART LOOPBACK FAILED: Data mismatch\n"); }
}

struct UartMessage{uint8_t data[64]; size_t length;};
struct UartTaskContext{Uart* uart; QueueHandle_t messageQueue; std::atomic<uint32_t> droppedMessages{0};
                        std::atomic<bool> stopRequested{false}; TaskHandle_t ownerTask = nullptr; };

void uartReceiverTask(void* parameter){
    auto* context = static_cast<UartTaskContext*>(parameter);
    Uart& uart = *context->uart;
    uart_event_t event;

    while(!context->stopRequested.load(std::memory_order_acquire)){
        // Wait for UART driver events
        if(!uart.receiveEvent(event, pdMS_TO_TICKS(100))){ continue; }
        if(event.type == UART_DATA){
            UartMessage message = {};
            int bytesRead = uart.read(message.data, sizeof(message.data), 0);
            if(bytesRead <= 0){ break; }
            message.length = static_cast<size_t>(bytesRead);
        // Copy the message into the application queue
            if(xQueueSend(context->messageQueue, &message, 0) != pdPASS){
                context->droppedMessages.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }
    // Notify the application task that UART reception
    // has stopped and shared resources are no longer used
    xTaskNotifyGive(context->ownerTask);

    // Delete this FreeRTOS task
    vTaskDelete(nullptr);
}

void stopUartReceiver(UartTaskContext& context){
    // Request the receiver task to exit
    context.stopRequested.store(true, std::memory_order_release);

    // Wait for the receiver task to ack shutdown
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}



extern "C" void app_main(void)
{
    Uart::Config uartConfig;
    uartConfig.port = UART_NUM_2;
    uartConfig.txPin = GPIO_NUM_17;
    uartConfig.rxPin = GPIO_NUM_16;
    uartConfig.baudRate = 115200;

    LineParser::Config parserConfig;

    parserConfig.mode = LineParser::Mode::SopEop;
    parserConfig.sop = '<';
    parserConfig.eop = '>';

    LineParser uartParser(parserConfig);

    Uart uart(uartConfig);

    TickType_t lastUartSend = xTaskGetTickCount();

    QueueHandle_t uartMessageQueue = xQueueCreate(8, sizeof(UartMessage));

    configASSERT(uartMessageQueue != nullptr);
    UartTaskContext uartTaskContext{};
    uartTaskContext.uart = &uart;
    uartTaskContext.messageQueue = uartMessageQueue;
    uartTaskContext.ownerTask = xTaskGetCurrentTaskHandle();

    BaseType_t taskCreated = xTaskCreate(
        uartReceiverTask, "uart_receiver", 4096, &uartTaskContext, 5, nullptr
    );
    configASSERT(taskCreated == pdPASS);

    //testUartLoopback();
    EventQueue eventQueue(32);

    // Install GPIO ISR service once.
    esp_err_t err = gpio_install_isr_service(0);

    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
    {
        ESP_ERROR_CHECK(err);
    }

   // Led led(GPIO_NUM_18);

    PwmLed led(
        GPIO_NUM_21,
        LEDC_CHANNEL_0,
        LEDC_TIMER_0,
        5000,
        LEDC_TIMER_10_BIT
    );

    Button button(
        1,
        GPIO_NUM_19,
        eventQueue,
        onBrightnessButtonPressed,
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
        onOneShotAlarm,
        &eventQueue
    );
    hardwareTimer.startOnce(3000000);
    //hardwareTimer.startPeriodic(1000000);

    printf("Application started\n");

    Event event;

    static uint32_t previousDropped = 0;

    Pwm pwm(
        GPIO_NUM_21,
        LEDC_CHANNEL_0,
        LEDC_TIMER_0,
        5000,
        LEDC_TIMER_10_BIT
    );

    /* ---To test brightness automatically
    const uint8_t brightnessLevels[] = {0, 25, 50, 75, 100 };

    for (uint8_t brightness : brightnessLevels)
    {
        printf(
            "PWM brightness: %u%%\n",
            static_cast<unsigned>(brightness)
        );

        pwm.setDutyPercent(brightness);

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    */

    // Leave the LED off after testing
    pwm.setDutyPercent(0);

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
                case EventType::TimerOnce:
                {
                    static uint32_t alarmCount = 0;

                    ++alarmCount;

                    printf("one-shot alarm #%lu\n", static_cast<unsigned long>(alarmCount));

                    if (alarmCount < 3)
                    {
                        hardwareTimer.stop();
                        hardwareTimer.startOnce(3000000);
                    }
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

        // Transmit a message every second
        if((xTaskGetTickCount() - lastUartSend) >= pdMS_TO_TICKS(1000)){
            uart.writeString("<LED ON><LED OFF><STATUS>");
            lastUartSend = xTaskGetTickCount();
        }
        
        UartMessage message;
        while(xQueueReceive(uartMessageQueue, &message, 0) == pdTRUE){
            for(size_t i = 0; i < message.length; ++i){
                if(uartParser.push(message.data[i])){
                    printf("UART complete message: %s\n", uartParser.line());
                }
            }
        }

        static uint32_t previousDropped = 0;
        uint32_t dropped = uartTaskContext.droppedMessages.load(std::memory_order_relaxed);
        if(dropped != previousDropped){
            printf("UART WARNING: %lu dropped messages\n", static_cast<unsigned long>(dropped));
            previousDropped = dropped;
        }
        /*
        // ------- For future use, when you need to shut down UART reception
        // Stop Uart Reception first
        stopUartReceiver(uartTaskContext);
        // Release the application message queue
        vQueueDelete(uartMessageQueue);
        // The Uart object's destructor can then
        // release the ESP-IDF UART Driver 
        */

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
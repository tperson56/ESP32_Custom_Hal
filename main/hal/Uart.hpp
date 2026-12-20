#pragma once

#include <cstddef>
#include <cstdint>

#include "driver/uart.h"
#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

class Uart
{
public:
    struct Config
    {
        uart_port_t port = UART_NUM_2;

        gpio_num_t txPin = GPIO_NUM_17;
        gpio_num_t rxPin = GPIO_NUM_16;

        uint32_t baudRate = 115200;

        uart_word_length_t dataBits = UART_DATA_8_BITS;
        uart_parity_t parity = UART_PARITY_DISABLE;
        uart_stop_bits_t stopBits = UART_STOP_BITS_1;

        size_t rxBufferSize = 1024;
        size_t txBufferSize = 1024;

        // Number of UART driver events to buffer
        // Zero disables the driver event queue
        int eventQueueSize = 10;
    };

    explicit Uart(const Config& config);

    ~Uart();

    Uart(const Uart&) = delete;
    Uart& operator=(const Uart&) = delete;

    Uart(Uart&&) = delete;
    Uart& operator=(Uart&&) = delete;

    // Transmit raw bytes
    int write(const uint8_t* data, size_t length);

    // Receive bytes with a timeout
    int read(uint8_t* buffer, size_t length, TickType_t timeout);

    // Transmit a null-terminated string
    int writeString(const char* text);

    // Wait for pending transmission to complete
    bool flush(TickType_t timeout);

    // Return the configured UART port
    uart_port_t port() const;

    // Wait for a UART driver event
    // Returns false on timeout or when events are disabled
    bool receiveEvent(uart_event_t& event, TickType_t timeout);

private:
    Config config_;

    bool initialized_ = false;
    QueueHandle_t uartEventQueue_ = nullptr; 
};
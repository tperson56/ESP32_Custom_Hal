#include "hal/Uart.hpp"

#include <cstring>
#include <limits>

#include "esp_check.h"

Uart::Uart(const Config& config)
    : config_(config)
{
    // Validate configuration
    configASSERT(config_.baudRate > 0);
    configASSERT(config_.rxBufferSize > UART_HW_FIFO_LEN(config_.port));
    configASSERT(config_.rxBufferSize <= static_cast<size_t>(std::numeric_limits<int>::max()));
    configASSERT(config_.txBufferSize <= static_cast<size_t>(std::numeric_limits<int>::max()));

    // Configure communication parameters
    uart_config_t uartConfig = {};

    uartConfig.baud_rate = static_cast<int>(config_.baudRate);
    uartConfig.data_bits = config_.dataBits;
    uartConfig.stop_bits = config_.stopBits;
    uartConfig.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uartConfig.source_clk = UART_SCLK_DEFAULT;

    ESP_ERROR_CHECK(
        uart_param_config(config_.port, &uartConfig)
    );

    // Assign TX and RX pins
    ESP_ERROR_CHECK(
        uart_set_pin(config_.port, config_.txPin, config_.rxPin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE)
    );

    // Install the UART driver
    ESP_ERROR_CHECK(
        uart_driver_install(config_.port, static_cast<int>(config_.rxBufferSize), static_cast<int>(config_.txBufferSize),
                            config_.eventQueueSize, config_.eventQueueSize > 0 ? &uartEventQueue_ : nullptr, 0)
    );
    initialized_ = true;
}

Uart::~Uart()
{
    if(initialized_){
        ESP_ERROR_CHECK(uart_driver_delete(config_.port));
        initialized_ = false;
    }
}

int Uart::write(const uint8_t* data, size_t length){
    if(!initialized_ || data == nullptr){return -1; }
    if(length == 0){ return 0; }
    if(length > static_cast<size_t>(std::numeric_limits<int>::max())){ return -1; }

    return uart_write_bytes(config_.port, data, length);
}

int Uart::read(uint8_t* buffer, size_t length, TickType_t timeout){
    if(!initialized_ || buffer == nullptr){ return -1; }
    if(length == 0) { return 0; }
    if(length > static_cast<size_t>(std::numeric_limits<int>::max())){ return -1; }

    return uart_read_bytes(config_.port, buffer, static_cast<uint32_t>(length), timeout);
}

int Uart::writeString(const char* text){
    if(text == nullptr){ return -1; }

    return write(reinterpret_cast<const uint8_t*>(text),std::strlen(text));
}

bool Uart::flush(TickType_t timeout){
    if(!initialized_){ return false; }

    return uart_wait_tx_done(config_.port, timeout) == ESP_OK;
}

bool Uart::receiveEvent(uart_event_t& event, TickType_t timeout){
    if(!initialized_ || uartEventQueue_ == nullptr){ return false; }

    return xQueueReceive(uartEventQueue_, &event, timeout) == pdTRUE;
}

uart_port_t Uart::port() const { return config_.port; }
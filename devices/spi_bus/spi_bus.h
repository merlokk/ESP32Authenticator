#pragma once

// The board's one SPI bus (SPI2): the e-ink panel's lines, with the SD card's
// MISO when the card shares them (boards::SpiBus). Each device holds the bus
// (spi_device_acquire_bus) for as long as its CS is low: the panel drives its
// CS by hand across transactions, sdspi per command.

#include <cstddef>

#include "driver/spi_master.h"
#include "esp_err.h"

namespace spi_bus {

inline constexpr spi_host_device_t kHost = SPI2_HOST;
// Largest DMA transfer: the panel's 40-row chunks (4000 bytes).
inline constexpr size_t kMaxTransfer = 4000;

// Sets the bus up once (main task, at boot); later calls return ESP_OK.
// ESP_ERR_NOT_SUPPORTED: the board has no SPI device.
esp_err_t Init();

}  // namespace spi_bus

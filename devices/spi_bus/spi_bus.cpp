#include "spi_bus.h"

#include "board.h"
#include "esp_log.h"

namespace spi_bus {

namespace {

constexpr const char *TAG = "spi_bus";
bool ready = false;

}  // namespace

esp_err_t Init() {
    if (ready) {
        return ESP_OK;
    }
    const boards::SpiBusPins p = boards::SpiBus(boards::kBoard);
    if (p.mosi == boards::kNoPin || p.sclk == boards::kNoPin) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    spi_bus_config_t bus = {};
    bus.mosi_io_num = p.mosi;
    bus.miso_io_num = p.miso;
    bus.sclk_io_num = p.sclk;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = kMaxTransfer;
    const esp_err_t err = spi_bus_initialize(kHost, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "%s", esp_err_to_name(err));
        return err;
    }
    ready = true;
    return ESP_OK;
}

}  // namespace spi_bus

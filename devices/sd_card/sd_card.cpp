#include "sd_card.h"

#include <cstdio>
#include <cstring>

#include "board.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "driver/sdspi_host.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sd_protocol_defs.h"
#include "sdmmc_cmd.h"
#include "spi_bus.h"

namespace sd_card {

namespace {

constexpr const char *TAG = "sd";
constexpr size_t kSectorSize = 512;

sdmmc_card_t *card = nullptr;
Outcome status = Outcome::kNoAnswer;
uint32_t card_khz = 0;           // the clock the mount came up at
sdmmc_card_t *lent = nullptr;    // the card without FAT, while a USB host has it

void (*change_hook)(bool in) = nullptr;
// Mount / unmount / lend: the main task (boot), the console (`sd mount`), the
// card reader and the card-detect watcher.
StaticSemaphore_t lock_storage;
SemaphoreHandle_t lock = nullptr;

class Guard {
public:
    Guard() {
        if (lock != nullptr) xSemaphoreTake(lock, portMAX_DELAY);
    }
    ~Guard() {
        if (lock != nullptr) xSemaphoreGive(lock);
    }
    Guard(const Guard &) = delete;
    Guard &operator=(const Guard &) = delete;
};

bool Spi() { return boards::kBoard.sd_pins.bus == boards::SdBus::kSpi; }

gpio_num_t Gpio(int8_t pin) { return static_cast<gpio_num_t>(pin); }

void Power(bool on) {
    const int8_t pin = boards::kBoard.sd_pins.power_enable;
    if (pin != boards::kNoPin) {
        const bool high = boards::kBoard.sd_pins.power_active_high;
        gpio_set_level(static_cast<gpio_num_t>(pin), on == high ? 1 : 0);
    }
}

Outcome Classify(esp_err_t err) {
    switch (err) {
        case ESP_OK: return Outcome::kOk;
        case ESP_FAIL: return Outcome::kNoFilesystem;  // the card is there, f_mount failed
        case ESP_ERR_TIMEOUT: return Outcome::kNoAnswer;
        default: return Outcome::kFailed;
    }
}

// A real sector read: card_init alone passes on a marginal data path that
// fails the first block read (FreeInk).
esp_err_t ReadSectorZero(sdmmc_card_t *c) {
    void *buf = heap_caps_malloc(kSectorSize, MALLOC_CAP_DMA);
    if (buf == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    const esp_err_t err = sdmmc_read_sectors(c, buf, 0, 1);
    heap_caps_free(buf);
    return err;
}

// The board's slot: 1-bit, its pins, at `khz`.
void Configure(uint32_t khz, sdmmc_host_t *host, sdmmc_slot_config_t *slot) {
    const boards::SdPins &pins = boards::kBoard.sd_pins;
    *host = SDMMC_HOST_DEFAULT();
    host->max_freq_khz = static_cast<int>(khz);
    *slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot->width = 1;
    slot->clk = static_cast<gpio_num_t>(pins.clk);
    slot->cmd = static_cast<gpio_num_t>(pins.cmd);
    slot->d0 = static_cast<gpio_num_t>(pins.d0);
    slot->d1 = GPIO_NUM_NC;
    slot->d2 = GPIO_NUM_NC;
    slot->d3 = GPIO_NUM_NC;
    slot->flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
}

// The bus lines low while the power is off: pulled up (as a driver leaves
// them) they feed the card and it never resets (mounted again after the card
// reader: no answer until a reboot).
void BusLow() {
    const boards::SdPins &pins = boards::kBoard.sd_pins;
    const int8_t lines[] = {pins.clk, pins.cmd, pins.d0};
    for (const int8_t p : lines) {
        const gpio_num_t g = Gpio(p);
        gpio_reset_pin(g);
        gpio_pullup_dis(g);
        gpio_set_direction(g, GPIO_MODE_OUTPUT);
        gpio_set_level(g, 0);
    }
}

// SPI: SCK / MOSI belong to the panel's bus (never reset here), so only CS
// and MISO go low while the power is off. MISO keeps its input routing to the
// bus (no pin reset): only its output is switched on and off again.
void SpiLinesLow(bool low) {
    const boards::SdPins &pins = boards::kBoard.sd_pins;
    gpio_set_direction(Gpio(pins.cs), GPIO_MODE_OUTPUT);
    gpio_set_level(Gpio(pins.cs), low ? 0 : 1);
    if (low) {
        gpio_set_direction(Gpio(pins.d0), GPIO_MODE_OUTPUT);
        gpio_set_level(Gpio(pins.d0), 0);
    } else {
        gpio_set_direction(Gpio(pins.d0), GPIO_MODE_INPUT);
    }
}

void PowerCycle() {
    if (Spi()) {
        SpiLinesLow(true);
    } else {
        BusLow();
    }
    Power(false);
    vTaskDelay(pdMS_TO_TICKS(kPowerOffMs));
    Power(true);  // and left on: switching it off later breaks every read
    vTaskDelay(pdMS_TO_TICKS(kPowerOnMs));
    if (Spi()) {
        SpiLinesLow(false);
    }
}

// SPI (sdspi) on the shared bus, at `khz`.
esp_err_t MountSpi(uint32_t khz, const esp_vfs_fat_mount_config_t &mount, sdmmc_card_t **c) {
    esp_err_t err = spi_bus::Init();
    if (err != ESP_OK) {
        return err;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = spi_bus::kHost;
    host.max_freq_khz = static_cast<int>(khz);
    sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.host_id = spi_bus::kHost;
    dev.gpio_cs = Gpio(boards::kBoard.sd_pins.cs);
    // Card detect: read here before an attempt (CardIn), not by sdspi.
    return esp_vfs_fat_sdspi_mount(kBasePath, &host, &dev, &mount, c);
}

// The card-detect line, low = a card (internal pull-up); none: assume one.
bool CardIn() {
    const int8_t pin = boards::kBoard.sd_pins.detect;
    return pin == boards::kNoPin || gpio_get_level(Gpio(pin)) == 0;
}

// The driver's own errors off for a look at an empty slot (every poll
// without a card) and for CMD13 to a card that may be gone, the levels put back after.
class QuietLogs {
public:
    QuietLogs() {
        for (size_t i = 0; i < kCount; ++i) {
            levels_[i] = esp_log_level_get(kTags[i]);
            esp_log_level_set(kTags[i], ESP_LOG_NONE);
        }
    }
    ~QuietLogs() {
        for (size_t i = 0; i < kCount; ++i) {
            esp_log_level_set(kTags[i], levels_[i]);
        }
    }
    QuietLogs(const QuietLogs &) = delete;
    QuietLogs &operator=(const QuietLogs &) = delete;

private:
    static constexpr const char *kTags[] = {"sdmmc_req",    "sdmmc_cmd",     "sdmmc_init",
                                            "sdmmc_common", "sdmmc_sd",      "sdmmc_periph",
                                            "SD_HOST",      "SD_TRANS",      "vfs_fat_sdmmc",
                                            "diskio_sdmmc"};
    static constexpr size_t kCount = sizeof kTags / sizeof kTags[0];
    esp_log_level_t levels_[kCount] = {};
};

Outcome Attempt(int i, bool quiet = false) {
    PowerCycle();
    const uint32_t khz = AttemptKhz(Spi(), i);

    esp_vfs_fat_mount_config_t mount = {};
    mount.format_if_mount_failed = false;  // never: the card holds the reader's books
    mount.max_files = 4;
    mount.allocation_unit_size = 0;

    sdmmc_card_t *c = nullptr;
    esp_err_t err;
    if (Spi()) {
        err = MountSpi(khz, mount, &c);
    } else {
        sdmmc_host_t host = {};
        sdmmc_slot_config_t slot = {};
        Configure(khz, &host, &slot);
        err = esp_vfs_fat_sdmmc_mount(kBasePath, &host, &slot, &mount, &c);
    }
    if (err == ESP_OK) {
        err = ReadSectorZero(c);
        if (err != ESP_OK) {
            esp_vfs_fat_sdcard_unmount(kBasePath, c);
            if (!quiet) {
                ESP_LOGW(TAG, "attempt %d: sector 0: %s", i + 1, esp_err_to_name(err));
            }
            return Outcome::kFailed;
        }
        card = c;
        card_khz = khz;
        return Outcome::kOk;
    }
    if (!quiet) {
        ESP_LOGW(TAG, "attempt %d at %u kHz: %s", i + 1, static_cast<unsigned>(khz),
                 esp_err_to_name(err));
    }
    return Classify(err);
}

void LogMounted();

// The mount plan (sd_policy.h): attempts, each after a power cycle.
esp_err_t Mount() {
    const int8_t pin = boards::kBoard.sd_pins.power_enable;
    if (pin != boards::kNoPin) {
        gpio_reset_pin(static_cast<gpio_num_t>(pin));
        gpio_set_direction(static_cast<gpio_num_t>(pin), GPIO_MODE_OUTPUT);
    }
    if (!CardIn()) {
        status = Outcome::kNoCard;
        Power(false);  // nothing to feed
        ESP_LOGW(TAG, "%s", Name(status));
        return ESP_FAIL;
    }
    int no_answer = 0;
    for (int i = 0; i < kMaxAttempts; ++i) {
        status = Attempt(i);
        no_answer = status == Outcome::kNoAnswer ? no_answer + 1 : 0;
        if (!Retry(i, status, no_answer)) {
            break;
        }
    }
    if (status != Outcome::kOk) {
        ESP_LOGW(TAG, "%s", Name(status));
        return ESP_FAIL;
    }
    LogMounted();
    return ESP_OK;
}

void LogMounted() {
    Info info = {};
    GetInfo(&info);
    char size[16];
    FormatBytes(info.bytes, size, sizeof size);
    ESP_LOGI(TAG, "%s %s at %s, %u kHz", info.name, size, kBasePath,
             static_cast<unsigned>(info.khz));
}

// The card gone: FAT off (open files fail from here), the power off.
void Unmount() {
    if (card != nullptr) {
        esp_vfs_fat_sdcard_unmount(kBasePath, card);
        card = nullptr;
    }
    status = Outcome::kNoCard;
    Power(false);
    if (!Spi()) {
        BusLow();  // a card put in later starts unpowered
    }
    ESP_LOGW(TAG, "card out: unmounted");
}

// The card-detect line, polled (sd_policy.h DetectFilter): a card put in is
// mounted, one pulled out unmounted; the hook first on the way out (the
// stores let go of their files), after the mount on the way in.
void Watch(void *) {
    DetectFilter filter(CardIn());
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(kDetectPollMs));
        if (!filter.Sample(CardIn())) {
            continue;
        }
        if (filter.In()) {
            ESP_LOGI(TAG, "card in");
            {
                Guard guard;
                if (card == nullptr && lent == nullptr) {
                    Mount();
                }
            }
            if (change_hook != nullptr) change_hook(true);
        } else {
            if (change_hook != nullptr) change_hook(false);
            Guard guard;
            Unmount();
        }
    }
}

// An empty slot, looked at (under the lock): one quiet attempt. No answer:
// the power and the lines off again, false. A card mounted, or one that
// answers (mounted then with the whole plan, logged): true.
bool Look() {
    Outcome o;
    {
        QuietLogs quiet;
        o = Attempt(0, true);
    }
    if (o == Outcome::kOk) {
        status = o;
        LogMounted();
        return true;
    }
    if (o == Outcome::kNoAnswer) {
        BusLow();
        Power(false);
        return false;
    }
    ESP_LOGI(TAG, "a card answers (%s): mounting", Name(o));
    Mount();
    return true;
}

// CMD13, asked again once after kProbeRetryMs (under the lock).
bool Answers() {
    QuietLogs quiet;
    if (sdmmc_get_status(card) == ESP_OK) {
        return true;
    }
    vTaskDelay(pdMS_TO_TICKS(kProbeRetryMs));
    return sdmmc_get_status(card) == ESP_OK;
}

// No card-detect line (X4 Pro): the card itself polled (sd_policy.h
// NextProbe). A mounted card that stops answering CMD13 is out: the hook
// first, then the unmount; an empty slot is looked at.
void Poll(void *) {
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(kProbePollMs));
        bool out = false;
        bool in = false;
        {
            Guard guard;
            switch (NextProbe(card != nullptr, lent != nullptr, status)) {
                case Probe::kStatus:
                    out = !Answers();
                    break;
                case Probe::kLook:
                    in = Look();
                    break;
                case Probe::kNone:
                    break;
            }
        }
        if (out) {
            ESP_LOGW(TAG, "the card does not answer: out");
            if (change_hook != nullptr) change_hook(false);
            Guard guard;
            if (card != nullptr) {
                Unmount();
            }
        }
        if (in) {
            ESP_LOGI(TAG, "card in");
            if (change_hook != nullptr) change_hook(true);
        }
    }
}

}  // namespace

esp_err_t Init() {
    if (!boards::kBoard.has_sd_card || card != nullptr) {
        return card != nullptr ? ESP_OK : ESP_ERR_NOT_SUPPORTED;
    }
    lock = xSemaphoreCreateMutexStatic(&lock_storage);
    const int8_t detect = boards::kBoard.sd_pins.detect;
    if (detect != boards::kNoPin) {
        gpio_reset_pin(Gpio(detect));
        gpio_set_direction(Gpio(detect), GPIO_MODE_INPUT);
        gpio_set_pull_mode(Gpio(detect), GPIO_PULLUP_ONLY);  // none fitted (Sticky R45)
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    const esp_err_t err = Mount();
    // Mount / unmount and the change hook (vault::Lock) run here: the line
    // watched, or without one (SDMMC) the card itself polled.
    if (detect != boards::kNoPin) {
        xTaskCreate(Watch, "sd_watch", 4096, nullptr, 2, nullptr);
    } else if (!Spi()) {
        xTaskCreate(Poll, "sd_watch", 4096, nullptr, 2, nullptr);
    }
    return err;
}

void SetChangeHook(void (*hook)(bool in)) { change_hook = hook; }

esp_err_t Lend(sdmmc_card_t **out) {
    if (Spi()) {
        return ESP_ERR_NOT_SUPPORTED;  // the card reader is SDMMC only (no USB on the Sticky)
    }
    Guard guard;
    if (card == nullptr) {
        return lent != nullptr ? ESP_ERR_INVALID_STATE : ESP_ERR_NOT_FOUND;
    }
    // FAT off (the host and the card go with it), then the card alone again,
    // at the clock the mount had; the power stays on.
    esp_vfs_fat_sdcard_unmount(kBasePath, card);
    card = nullptr;
    sdmmc_host_t host = {};
    sdmmc_slot_config_t slot = {};
    Configure(card_khz, &host, &slot);
    auto *c = static_cast<sdmmc_card_t *>(heap_caps_calloc(1, sizeof(sdmmc_card_t),
                                                           MALLOC_CAP_INTERNAL));
    esp_err_t err = c != nullptr ? ESP_OK : ESP_ERR_NO_MEM;
    if (err == ESP_OK) {
        err = sdmmc_host_init();
    }
    if (err == ESP_OK) {
        err = sdmmc_host_init_slot(host.slot, &slot);
        if (err == ESP_OK) {
            err = sdmmc_card_init(&host, c);
        }
        if (err != ESP_OK) {
            sdmmc_host_deinit();
        }
    }
    if (err != ESP_OK) {
        heap_caps_free(c);
        ESP_LOGE(TAG, "the card for USB: %s", esp_err_to_name(err));
        Mount();  // FAT back if it can be
        return err;
    }
    lent = c;
    *out = c;
    ESP_LOGI(TAG, "FAT unmounted: the card is a USB drive");
    return ESP_OK;
}

esp_err_t TakeBack() {
    Guard guard;
    if (lent == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    sdmmc_host_deinit();
    heap_caps_free(lent);
    lent = nullptr;
    return Mount();
}

bool Lent() { return lent != nullptr; }

esp_err_t Remount() {
    Guard guard;
    if (card != nullptr || lent != nullptr || !boards::kBoard.has_sd_card) {
        return card != nullptr ? ESP_OK : ESP_ERR_INVALID_STATE;
    }
    return Mount();
}

bool Mounted() { return card != nullptr; }

Outcome Status() { return status; }

esp_err_t GetInfo(Info *out) {
    if (card == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    *out = Info{};
    memcpy(out->name, card->cid.name, sizeof card->cid.name);
    out->name[sizeof out->name - 1] = '\0';
    out->bytes = static_cast<uint64_t>(card->csd.capacity) * card->csd.sector_size;
    out->khz = static_cast<uint32_t>(card->real_freq_khz);
    out->high_capacity = (card->ocr & SD_OCR_SDHC_CAP) != 0;
    return esp_vfs_fat_info(kBasePath, &out->fs_total, &out->fs_free);
}

void PrintInfo() {
    if (!boards::kBoard.has_sd_card) {
        printf("sd card    none on this board\n");
        return;
    }
    Info info = {};
    if (card == nullptr) {
        printf("sd card    %s\n", lent != nullptr ? "a USB drive (usb reader): FAT unmounted"
                                                    : Name(status));
        return;
    }
    const esp_err_t err = GetInfo(&info);
    char size[16];
    FormatBytes(info.bytes, size, sizeof size);
    printf("sd card    %s, %s%s, %s, %u kHz\n", info.name, size,
           info.high_capacity ? " (SDHC/SDXC)" : "", boards::Name(boards::kBoard.sd_pins.bus),
           static_cast<unsigned>(info.khz));
    printf("mounted    %s (FAT)\n", kBasePath);
    if (err != ESP_OK) {
        printf("fs         %s\n", esp_err_to_name(err));
        return;
    }
    char total[16];
    char free_text[16];
    FormatBytes(info.fs_total, total, sizeof total);
    FormatBytes(info.fs_free, free_text, sizeof free_text);
    printf("fs         %s free of %s\n", free_text, total);
}

}  // namespace sd_card

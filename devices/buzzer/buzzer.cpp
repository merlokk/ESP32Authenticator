#include "buzzer.h"

#include <cinttypes>
#include <cstdio>

#include "board.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace buzzer {

namespace {

constexpr const char *TAG = "buzzer";
constexpr ledc_mode_t kMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kTimer = LEDC_TIMER_1;
constexpr ledc_channel_t kChannel = LEDC_CHANNEL_2;
constexpr ledc_timer_bit_t kResolution = LEDC_TIMER_10_BIT;
constexpr uint32_t kHalfDuty = 1u << (kResolution - 1);  // a square wave
constexpr uint32_t kTaskStackBytes = 2048;
constexpr int kTaskPriority = 3;

QueueHandle_t queue = nullptr;
uint32_t played = 0;
const char *last = "none";

esp_err_t Start(uint16_t hz) {
    esp_err_t err = ledc_set_freq(kMode, kTimer, hz);
    if (err == ESP_OK) err = ledc_set_duty(kMode, kChannel, kHalfDuty);
    if (err == ESP_OK) err = ledc_update_duty(kMode, kChannel);
    return err;
}

void Stop() {
    ledc_set_duty(kMode, kChannel, 0);  // the line low: the FET off
    ledc_update_duty(kMode, kChannel);
}

// Waits `ms`; true: a new sound came (it cuts this one).
bool Wait(uint32_t ms) {
    Melody next;
    return ms > 0 && xQueuePeek(queue, &next, pdMS_TO_TICKS(ms)) == pdTRUE;
}

void Task(void *) {
    Melody m;
    for (;;) {
        xQueueReceive(queue, &m, portMAX_DELAY);
        bool cut = false;
        for (size_t i = 0; i < m.count && !cut; ++i) {
            const Tone &t = m.tones[i];
            if (t.hz != 0 && Start(t.hz) != ESP_OK) {
                break;
            }
            cut = Wait(t.on_ms);
            Stop();
            if (!cut) {
                cut = Wait(t.off_ms);
            }
        }
    }
}

void Queue(const Melody &m, const char *name) {
    if (queue == nullptr) {
        return;
    }
    xQueueOverwrite(queue, &m);
    ++played;
    last = name;
}

}  // namespace

esp_err_t Init() {
    const int8_t pin = boards::kBoard.buzzer_pin;
    if (pin == boards::kNoPin) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (queue != nullptr) {
        return ESP_OK;
    }
    ledc_timer_config_t timer = {};
    timer.speed_mode = kMode;
    timer.timer_num = kTimer;
    timer.duty_resolution = kResolution;
    timer.freq_hz = kMainHz;
    timer.clk_cfg = LEDC_AUTO_CLK;
    esp_err_t err = ledc_timer_config(&timer);
    if (err == ESP_OK) {
        ledc_channel_config_t c = {};
        c.gpio_num = pin;
        c.speed_mode = kMode;
        c.channel = kChannel;
        c.timer_sel = kTimer;
        c.duty = 0;  // silent
        c.hpoint = 0;
        err = ledc_channel_config(&c);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LEDC: %s", esp_err_to_name(err));
        return err;
    }
    QueueHandle_t q = xQueueCreate(1, sizeof(Melody));
    if (q == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    queue = q;
    if (xTaskCreate(&Task, "buzzer", kTaskStackBytes, nullptr, kTaskPriority, nullptr) != pdPASS) {
        vQueueDelete(q);
        queue = nullptr;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

bool Present() { return queue != nullptr; }

void Play(Sound sound) { Queue(MelodyFor(sound), Name(sound)); }

esp_err_t Beep(uint16_t hz, uint16_t ms) {
    if (queue == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    if (hz < kMinHz || hz > kMaxHz || ms == 0 || ms > kMaxMs) {
        return ESP_ERR_INVALID_ARG;
    }
    Queue({{{hz, ms, 0}}, 1}, "beep");
    return ESP_OK;
}

void PrintInfo() {
    const int8_t pin = boards::kBoard.buzzer_pin;
    if (pin == boards::kNoPin) {
        printf("buzzer     none on this board\n");
        return;
    }
    printf("buzzer     GPIO%d, LEDC square wave (%u Hz main), %s\n", pin,
           static_cast<unsigned>(kMainHz), Present() ? "ready" : "not running");
    printf("played     %" PRIu32 ", last %s\n", played, last);
}

}  // namespace buzzer

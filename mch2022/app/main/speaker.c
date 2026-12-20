// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "speaker.h"
#include <stdatomic.h>
#include "bsp/audio.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "noise.h"
#include "plat.h"
#include "sound.h"

#define FRAMES 256  // 5.8 ms; the driver holds twice as much
#define VOLUME 40   // at the start: somebody may be asleep

static const char*       TAG = "speaker";
static i2s_chan_handle_t to;
static SemaphoreHandle_t lock;
static atomic_int        volume = VOLUME, busy, worst, pieces, late;
static atomic_bool       stops;

void plat_lock(void) {
    xSemaphoreTake(lock, portMAX_DELAY);
}
void plat_unlock(void) {
    xSemaphoreGive(lock);
}
static void run(void* nothing) {
    (void)nothing;
    static int16_t stereo[2 * FRAMES];
    while (true) {
        const int64_t from = esp_timer_get_time();
        noise_mix(stereo, FRAMES, stops ? 0 : volume);
        const int took = (int)(esp_timer_get_time() - from);
        busy += took;
        pieces++;
        if (took > worst) worst = took;
        if (took > FRAMES * 1000000LL / NOISE_HZ) late++;
        size_t sent;
        i2s_channel_write(to, stereo, sizeof(stereo), &sent, portMAX_DELAY);
    }
}
esp_err_t speaker_start(void) {
    lock = xSemaphoreCreateMutex();  // first: the story asks for music, whether one hears it or not
    if (!lock) return ESP_ERR_NO_MEM;
    const esp_err_t res = bsp_audio_get_i2s_handle(&to);
    if (res != ESP_OK || !to) return res == ESP_OK ? ESP_ERR_INVALID_STATE : res;
    return xTaskCreatePinnedToCore(run, "speaker", 6144, NULL, 10, NULL, 1) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
void speaker_stop(void) {
    stops = true;
    vTaskDelay(pdMS_TO_TICKS(40));
}
void speaker_louder(int by) {
    const int v = volume + by;
    volume      = v < 0 ? 0 : v > 100 ? 100 : v;
    sound_event(SOUND_KEY);
    ESP_LOGI(TAG, "volume %d", volume);
}
void speaker_report(void) {
    const int n = atomic_exchange(&pieces, 0), all = atomic_exchange(&busy, 0), most = atomic_exchange(&worst, 0), l = atomic_exchange(&late, 0);
    if (n) ESP_LOGI(TAG, "%d us for %d us of sound, the longest %d, %d too long", all / n, (int)(FRAMES * 1000000LL / NOISE_HZ), most, l);
}

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: CC0-1.0
//
// >>> badger: the badge's side. From the port kit's example: the crash record
// first, then the SD log, the pictures through the mailbox, the sound ring that
// paces the loop, and leaving in the right order.
//
// Keys: what one types goes to the prompt, Ctrl-C stops a line, F1 plays the
// film again, Esc or the power button leaves. A line with a
// '!' before it over the USB console is typed too: a test with nobody there.
//
// This file is CC0-1.0, to copy into a port. The app is MIT.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "badge_hid_host.h"
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/led.h"
#include "bsp/orientation.h"
#include "bsp/power.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hal/usb_serial_jtag_ll.h"
#include "nvs_flash.h"
#include "conduct.h"
#include "demo.h"
#include "driver/gpio.h"
#include "driver/ppa.h"
#include "driver/uart.h"
#include "esp_rom_gpio.h"
#include "soc/gpio_sig_map.h"
#include "plat.h"
#include "round.h"
#include "sound.h"
#include "tpk_audio.h"
#include "tpk_audio_ring.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

static char const TAG[] = "badger";

#define SD_ROOT  "/sd"
#define DATA_DIR SD_ROOT "/badger"
#define PIC_W    SCREEN_W
#define PIC_H    SCREEN_H
#define WIRE        UART_NUM_1
// The middle row of CATT: both its pins say the same, so a plug there cannot be wrong.
// D2 and D6: tanmatsu_hardware.h of badge-bsp has them, but does not give them away.
#define WIRE_PIN    5
#define WIRE_PIN_TOO 4
// D4, the second row from below on the left: what the other badges answer. They share that wire and only
// pull it low; 4.7 kilohm to 3.3 V pulls it up, ours inside is too weak for more than a hand of cable
#define WIRE_BACK    12
#define VOLUME   40  // at the start; tpk_audio's own is 100, which wakes people up

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        err = bsp_storage_mount(BSP_STORAGE_TYPE_SDCARD, SD_ROOT);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

// plat.h
static SemaphoreHandle_t lock;
static void (*python)(void);
static volatile bool exiting;

void* plat_alloc(size_t size) {  // on a cache line of 128, so that the PPA may read and write it
    return heap_caps_aligned_calloc(128, 1, (size + 127) & ~(size_t)127, MALLOC_CAP_SPIRAM);
}

// The fade with the Pixel Processing Accelerator: black, as much of it as is not kept, over the
// picture. Its own client; the foreground is A4 with one alpha for all, so its bytes do not count
static ppa_client_handle_t fader;
static void*               black;  // the foreground's place: w * h / 2 bytes
static size_t              black_size;
bool plat_fade(uint16_t* to, const uint16_t* from, int w, int h, unsigned keep) {
    const size_t need = ((size_t)w * (size_t)h / 2 + 127) & ~(size_t)127;
    if (((uintptr_t)to & 127) != 0 || ((size_t)w * (size_t)h * 2) % 128 != 0 || (w & 1) != 0) return false;
    if (fader == NULL) {
        const ppa_client_config_t config = {.oper_type = PPA_OPERATION_BLEND};
        if (ppa_register_client(&config, &fader) != ESP_OK) return false;
    }
    if (black_size < need) {
        heap_caps_free(black);
        black      = heap_caps_aligned_calloc(128, 1, need, MALLOC_CAP_SPIRAM);
        black_size = black != NULL ? need : 0;
        if (black == NULL) return false;
    }
    const ppa_blend_oper_config_t op = {
        .in_bg = {.buffer = from, .pic_w = (uint32_t)w, .pic_h = (uint32_t)h, .block_w = (uint32_t)w, .block_h = (uint32_t)h, .blend_cm = PPA_BLEND_COLOR_MODE_RGB565},
        .in_fg = {.buffer = black, .pic_w = (uint32_t)w, .pic_h = (uint32_t)h, .block_w = (uint32_t)w, .block_h = (uint32_t)h, .blend_cm = PPA_BLEND_COLOR_MODE_A4},
        .out   = {.buffer = to, .buffer_size = (uint32_t)(w * h * 2), .pic_w = (uint32_t)w, .pic_h = (uint32_t)h, .blend_cm = PPA_BLEND_COLOR_MODE_RGB565},
        .bg_alpha_update_mode = PPA_ALPHA_NO_CHANGE,
        .fg_alpha_update_mode = PPA_ALPHA_FIX_VALUE,
        .fg_alpha_fix_val     = keep >= 256 ? 0 : 255 - (keep * 255 + 128) / 256,
        .fg_fix_rgb_val       = {.r = 0, .g = 0, .b = 0},
        .mode                 = PPA_TRANS_MODE_BLOCKING,
    };
    return ppa_do_blend(fader, &op) == ESP_OK;
}
// At the start, once: the PPA's fade against the CPU's, how long and how alike
static void fade_test(void) {
    enum { W = 400, H = 240 };
    uint16_t *in = plat_alloc(W * H * 2), *cpu = plat_alloc(W * H * 2), *ppa = plat_alloc(W * H * 2);
    if (in == NULL || cpu == NULL || ppa == NULL) return;
    for (int i = 0; i < W * H; i++) in[i] = (uint16_t)(i * 2654435761u >> 16);
    const unsigned keep = 6 * 256 / 32;  // the dark of the end: 6 of 32
    int64_t        t0   = esp_timer_get_time();
    for (int i = 0; i < W * H; i++) cpu[i] = (uint16_t)(((in[i] & 0xF81F) * 6 >> 5 & 0xF81F) | ((in[i] & 0x07E0) * 6 >> 5 & 0x07E0));
    int64_t    t1 = esp_timer_get_time();
    const bool ok = plat_fade(ppa, in, W, H, keep);
    int64_t    t2 = esp_timer_get_time();
    int        dr = 0, dg = 0, db = 0;
    for (int i = 0; ok && i < W * H; i++) {
        const int r = abs((cpu[i] >> 11) - (ppa[i] >> 11)), g = abs((cpu[i] >> 5 & 63) - (ppa[i] >> 5 & 63)), b = abs((cpu[i] & 31) - (ppa[i] & 31));
        dr = r > dr ? r : dr, dg = g > dg ? g : dg, db = b > db ? b : db;
    }
    ESP_LOGI(TAG, "fade: CPU %d us, PPA %s %d us; most apart: red %d, green %d, blue %d", (int)(t1 - t0), ok ? "" : "FAILED", (int)(t2 - t1), dr, dg, db);
    heap_caps_free(in), heap_caps_free(cpu), heap_caps_free(ppa);
}
uint32_t plat_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}
void plat_sleep_ms(uint32_t ms) {
    const TickType_t ticks = pdMS_TO_TICKS(ms);
    vTaskDelay(ticks > 0 ? ticks : 1);
}
// The BMI270 in the badge: its Y reads -9.8 when the left side hangs down
bool plat_tilt(int* lean) {
    static int state;  // 0: never asked; -1: it does not answer
    if (state == 0) state = bsp_orientation_enable_accelerometer() == ESP_OK ? 1 : -1;
    bool  ready = false;
    float y     = 0;
    if (state < 0 || bsp_orientation_get(NULL, &ready, NULL, NULL, NULL, NULL, &y, NULL) != ESP_OK || !ready) return false;
    const int l = (int)(y * 1.6f);  // 30 degrees is all the way
    *lean       = l < -8 ? -8 : l > 8 ? 8 : l;
    return true;
}
void plat_exit(void) {
    exiting = true;
}
void plat_log(const char* text, size_t len) {
    printf("%.*s", (int)len, text);
}
void plat_lock(void) {
    xSemaphoreTake(lock, portMAX_DELAY);
}
void plat_unlock(void) {
    xSemaphoreGive(lock);
}
static void python_task(void* arg) {
    (void)arg;
    python();
    vTaskDelete(NULL);
}
void plat_thread(void (*run)(void), size_t stack) {
    python = run;
    // below the main task, on the other core: a busy line may not take the picture's time
    if (xTaskCreatePinnedToCore(python_task, "python", stack, NULL, 1, NULL, 1 - xPortGetCoreID()) != pdPASS) ESP_LOGE(TAG, "No memory for Python");
}

// What comes in over the USB cable is typed too, when the line starts with '!':
// a tty that echoes sends our own log back. !^C stops a line, !^D leaves, !^F is
// the film
static void leave(void);
static void read_console(void) {
    static char line[160];
    static int  length;
    static bool waits;  // a whole line, for when the prompt is back
    static uint32_t last;
    uint8_t     c;
    // half a line and then nothing: an echo, not somebody's
    if (usb_serial_jtag_ll_rxfifo_data_available()) {
        if (plat_ms() - last > 300) length = 0;
        last = plat_ms();
    }
    while (!waits && usb_serial_jtag_ll_rxfifo_data_available() && usb_serial_jtag_ll_read_rxfifo(&c, 1) == 1) {
        if (c == '\n' || c == '\r') {
            line[length] = '\0';
            length       = 0;
            waits        = line[0] == '!';
        } else if (length < (int)sizeof(line) - 1) {
            line[length++] = (char)c;
        }
    }
    if (!waits) return;
    const char what = line[1] == '^' ? line[2] : 0;
    if (what == 0 && !demo_ready()) return;
    waits = false;
    if (what == 'C') demo_key(KEY_BREAK);
    if (what == 'D') leave();
    if (what == 'F') demo_key(KEY_FILM);
    if (what != 0) return;
    for (const char* k = line + 1; *k; k++) demo_key(*k);
    demo_key(KEY_ENTER);
}
static void read_key(const bsp_input_event_t* event) {
    if (event->type == INPUT_EVENT_TYPE_KEYBOARD) {
        // .ascii does not know AltGr; .utf8 does
        const bsp_input_event_args_keyboard_t* k = &event->args_keyboard;
        const char c = k->utf8[0] != 0 && k->utf8[1] == 0 ? k->utf8[0] : k->ascii;
        if ((k->modifiers & BSP_INPUT_MODIFIER_CTRL) && (c == 'c' || c == 'C' || c == 3)) demo_key(KEY_BREAK);
        else if (c >= 32 && c < 127) demo_key(c);
    }
    if (event->type != INPUT_EVENT_TYPE_NAVIGATION) return;
    if (!event->args_navigation.state) {  // who steers must know it
        switch (event->args_navigation.key) {
            case BSP_INPUT_NAVIGATION_KEY_LEFT: demo_key(KEY_LEFT + KEY_LET_GO); break;
            case BSP_INPUT_NAVIGATION_KEY_RIGHT: demo_key(KEY_RIGHT + KEY_LET_GO); break;
            case BSP_INPUT_NAVIGATION_KEY_UP: demo_key(KEY_UP + KEY_LET_GO); break;
            case BSP_INPUT_NAVIGATION_KEY_DOWN: demo_key(KEY_DOWN + KEY_LET_GO); break;
            default: break;
        }
        return;
    }
    switch (event->args_navigation.key) {
        case BSP_INPUT_NAVIGATION_KEY_RETURN: demo_key(KEY_ENTER); break;
        case BSP_INPUT_NAVIGATION_KEY_BACKSPACE: demo_key(KEY_BACKSPACE); break;
        case BSP_INPUT_NAVIGATION_KEY_TAB: demo_key(KEY_TAB); break;
        case BSP_INPUT_NAVIGATION_KEY_LEFT: demo_key(KEY_LEFT); break;
        case BSP_INPUT_NAVIGATION_KEY_RIGHT: demo_key(KEY_RIGHT); break;
        case BSP_INPUT_NAVIGATION_KEY_UP: demo_key(KEY_UP); break;
        case BSP_INPUT_NAVIGATION_KEY_DOWN: demo_key(KEY_DOWN); break;
        case BSP_INPUT_NAVIGATION_KEY_F1: demo_key(KEY_FILM); break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP: tpk_audio_set_volume(tpk_audio_get_volume() + 5); break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN: tpk_audio_set_volume(tpk_audio_get_volume() - 5); break;
        default: break;
    }
}
static void show_leds(void) {
    static uint32_t was[6] = {1, 1, 1, 1, 1, 1};
    bool            changed = false;
    for (int i = 0; i < 6; i++) {
        const uint32_t now = sound_led(i);
        if (now != was[i]) bsp_led_set_pixel((uint32_t)i, was[i] = now), changed = true;
    }
    if (changed) bsp_led_send();
}

// Leave to the launcher in the order the SNES port worked out: nothing is
// left running that could keep the badge on a light-blue screen.
static void leave(void) {
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Leaving");
    tpk_sdlog_flush();
    tpk_audio_stop();
    if (!tpk_display_present_wait_ms(500)) {
        ESP_LOGW(TAG, "The last picture did not finish in 500 ms");
    }
    // With a device in, badge_hid_deinit() refuses and the power stays on: the
    // restart takes it down.
    if (badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
    ESP_LOGI(TAG, "To the launcher");
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
}

void app_main(void) {
    const bool crashed = tpk_crashlog_pending();
#if !CONFIG_TPK_CRASHLOG
    // Without the panic wrapper nothing clears the app slot after a crash:
    // go to the launcher instead of starting again.
    if (tpk_crashlog_previous_reset_crashed()) {
        bsp_device_restart_to_launcher();
    }
#endif

    esp_err_t res = nvs_flash_init();
    if (res == ESP_ERR_NVS_NO_FREE_PAGES || res == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        return;
    }

    const bool have_card = mount_sd_card() == ESP_OK;
    if (have_card) {
        mkdir(DATA_DIR, 0777);
        tpk_sdlog_start(DATA_DIR "/log.txt", DATA_DIR "/log.old.txt");
    }
    // Every gamepad report otherwise logs a line, about 45 a second.
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    // The build stamp changes at every link: sha256sum of the saved ELF files
    // finds the build that wrote this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "badger %s, ELF %s", app->version, elf);

    // A crash early in start-up must not take its own report with it.
    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    tpk_sdlog_flush();
    if (crashed) {
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }
    tpk_crashlog_watch();
    // it costs pictures and sound while it writes: only when somebody asks, with a file
    // The file may hold the second to begin at (a heavy scene), else it is the start; it runs 5 s
    int   profile_at = -1;
    FILE* asked      = have_card ? fopen(DATA_DIR "/profile.txt", "r") : NULL;
    if (asked != NULL) {
        if (fscanf(asked, "%d", &profile_at) != 1 || profile_at < 0) profile_at = 0;
        fclose(asked);
    }

    // Picture
    uint16_t* pictures[3];
    for (int i = 0; i < 3; i++) {
        pictures[i] = tpk_display_alloc_buffer(PIC_W, PIC_H);
        if (pictures[i] == NULL) {
            ESP_LOGE(TAG, "No memory for the pictures");
            leave();
        }
    }
    if (tpk_display_init(PIC_W, PIC_H) != ESP_OK) {
        ESP_LOGE(TAG, "The display did not start");
        leave();
    }

    // Sound: start before the first frame, measure, then mix at that rate.
    tpk_audio_set_volume(VOLUME);
    if (tpk_audio_ring_start() != ESP_OK) {
        ESP_LOGE(TAG, "The sound did not start");
        leave();
    }
    const uint32_t rate = tpk_audio_ring_measure_rate();

    // USB
    QueueHandle_t input = NULL;
    bsp_input_get_queue(&input);
    if (bsp_power_set_usb_host_boost_enabled(true) == ESP_OK && badge_hid_init(input) != ESP_OK) {
        ESP_LOGW(TAG, "No USB host");
        bsp_power_set_usb_host_boost_enabled(false);
    }
    tpk_sdlog_flush();

    static int16_t sound[2 * 1200];  // one frame of stereo at up to 72 kHz
    unsigned       frame      = 0;
    unsigned       made       = 0;  // frames since the last heartbeat
    unsigned       last_shown = 0;
    int64_t        beat_us    = esp_timer_get_time();
    const int64_t  start_us   = beat_us;
    bool           profiling  = false;
    int64_t        profile_began = 0;

    // The other badges: one wire to all of them, and one back
    const uart_config_t to_them = {.baud_rate = LINE_BAUD, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1, .source_clk = UART_SCLK_DEFAULT};
    const bool wire = uart_driver_install(WIRE, 256, 512, 0, NULL, 0) == ESP_OK && uart_param_config(WIRE, &to_them) == ESP_OK &&
                      uart_set_pin(WIRE, WIRE_PIN, WIRE_BACK, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK;
    if (!wire) ESP_LOGW(TAG, "No wire to the other badges");
    gpio_set_pull_mode(WIRE_BACK, GPIO_PULLUP_ONLY);
    const gpio_config_t too = {.pin_bit_mask = BIT64(WIRE_PIN_TOO), .mode = GPIO_MODE_OUTPUT};  // this makes it a GPIO first
    if (wire && gpio_config(&too) == ESP_OK) esp_rom_gpio_connect_out_signal(WIRE_PIN_TOO, UART1_TXD_PAD_OUT_IDX, false, false);

    lock = xSemaphoreCreateMutex();
    bsp_led_set_mode(false);
    fade_test();
    demo_init(false);
    int64_t frame_us = 0, sound_us = 0, worst_us = 0;

    for (;;) {
        // Events: the badge's keys, and what badge_hid posts for a USB keyboard
        bsp_input_event_t event;
        while (input != NULL && xQueueReceive(input, &event, 0) == pdTRUE) {
            if (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON &&
                event.args_action.state) {
                leave();
            }
            if (event.type == INPUT_EVENT_TYPE_NAVIGATION && event.args_navigation.state &&
                event.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_ESC) {
                leave();
            }
            read_key(&event);
        }
        read_console();
        if (exiting) leave();
        badge_hid_state_t usb;
        badge_hid_take_state(&usb, true, true);
        if (usb.gamepad_pressed != 0 || usb.mouse_pressed != 0) {
            ESP_LOGI(TAG, "USB pressed: pad 0x%08lx (named 0x%08lx), mouse 0x%02x",
                     (unsigned long)usb.gamepad_pressed, (unsigned long)usb.gamepad.buttons.val,
                     (unsigned)usb.mouse_pressed);
        }
        tpk_crashlog_progress();  // from the event pump, not from the present call

        // One frame of sound. The ring's high mark makes this wait, which paces
        // the loop.
        const uint32_t frames = (rate + FPS / 2) / FPS;
        const int64_t  t0     = esp_timer_get_time();
        sound_mix(sound, (int)frames, (int)rate);
        sound_us += esp_timer_get_time() - t0;
        tpk_audio_ring_write(sound, frames);
        uint8_t   told[64];
        const int back = wire ? uart_read_bytes(WIRE, told, sizeof(told), 0) : 0;
        if (back > 0) {
            plat_lock();
            for (int i = 0; i < back; i++) round_byte(told[i]);
            plat_unlock();
        }
        uint8_t   tell[CONDUCT_MOST];
        const int bytes = conduct(tell);
        if (wire && bytes > 0) uart_write_bytes(WIRE, tell, (size_t)bytes);  // it waits in a buffer: 0.5 ms for a message

        // One picture: draw into one the mailbox does not hold
        uint16_t* pic = NULL;
        for (int i = 0; i < 3 && pic == NULL; i++) {
            uint16_t* candidate = pictures[(frame + i) % 3];
            if (!tpk_display_picture_busy(candidate)) {
                pic = candidate;
            }
        }
        if (tpk_audio_ring_low()) pic = NULL;
        const int64_t t1 = esp_timer_get_time();
        demo_frame(pic);
        const int64_t took = esp_timer_get_time() - t1;
        frame_us += took;
        if (took > worst_us) worst_us = took;
        if (pic != NULL) tpk_display_present_async(pic);
        show_leds();
        frame++;
        made++;

        const int64_t now = esp_timer_get_time();
        if (profile_at >= 0 && now - start_us >= (int64_t)profile_at * 1000000) {
            ESP_LOGI(TAG, "profile: from second %d, 5 s", profile_at);
            tpk_profiler_start(xTaskGetCurrentTaskHandle(), xPortGetCoreID());
            profiling = true, profile_at = -1, profile_began = now;
        } else if (profiling && now - profile_began > 5000000) {
            profiling = false;
            tpk_profiler_stop(DATA_DIR "/profile.bin");
        }
        if (now - beat_us >= 5000000) {
            tpk_display_stats_t shown;
            tpk_display_get_stats(&shown);
            uint32_t underruns, consumed;
            tpk_audio_ring_stats(&underruns, &consumed);
            const float secs = (now - beat_us) / 1e6f;
            ESP_LOGI(TAG,
                     "%.1f frames/s made, %.1f shown, %lu replaced, %lu flips without signal; ring %lu, %lu "
                     "underruns; internal %u free, PSRAM %u free",
                     made / secs, (shown.presented - last_shown) / secs, (unsigned long)shown.replaced,
                     (unsigned long)shown.signal_timeouts, (unsigned long)tpk_audio_ring_level(),
                     (unsigned long)underruns, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
            ESP_LOGI(TAG, "DEMO at %d s: frame %.2f ms, worst %.2f; sound %.2f ms, volume %d", (int)((now - start_us) / 1000000), frame_us / 1000.0f / made, worst_us / 1000.0f,
                     sound_us / 1000.0f / made, tpk_audio_get_volume());
            frame_us = sound_us = worst_us = 0;
            last_shown = shown.presented;
            made       = 0;
            beat_us    = now;
        }
    }
}

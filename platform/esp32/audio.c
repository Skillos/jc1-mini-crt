/*
 *  JC-1 Mini CRT: audio over I2S to a MAX98357A
 *
 *  One channel as in the original: a new sound replaces the one playing.
 *  Input 8 bit unsigned, mono; output is 16 bit stereo
 *  (left = right), the MAX98357A mixes both channels.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "audio.h"
#include "board.h"

#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "audio";

static i2s_chan_handle_t tx = NULL;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static const uint8_t *sndPtr = NULL;
static uint32_t sndRemaining = 0;
static volatile int volume = 60;      // percent
static const char *problem = "not set up yet";
static uint32_t rate = 0;


static void audioTask(void *arg)
{
    int16_t buf[2 * 256];

    while (1) {
        int n = 0;


        portENTER_CRITICAL(&lock);
        const uint8_t *p = sndPtr;
        uint32_t avail = sndRemaining;
        n = avail < 256 ? avail : 256;
        sndPtr += n;
        sndRemaining -= n;
        portEXIT_CRITICAL(&lock);

        // Volume is quadratic, like the ear: 10 % is -40 dB, 30 % about -21 dB
        int gain = volume * volume;         // 0 to 10000
        for (int i=0; i < 256; i++) {
            int16_t s = 0;
            if (i < n)
                s = (int16_t) (((int) p[i] - 128) * 256 * gain / 10000);
            buf[2 * i] = s;
            buf[2 * i + 1] = s;
        }

        size_t written;
        i2s_channel_write(tx, buf, sizeof(buf), &written, portMAX_DELAY);
    }
}


static bool fail(const char *what)
{
    problem = what;
    ESP_LOGE(TAG, "%s (internal free %u bytes, largest block %u)", what,
             (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    return false;
}


/* Already called in app_main() before Wi-Fi so internal memory
 * for I2S is surely available. The second call from the engine
 * (platSoundInit) finds everything ready. */
bool audioInit(uint32_t sampleRate)
{
    if (rate)
        return rate == sampleRate;

    i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    if (i2s_new_channel(&chanCfg, &tx, NULL) != ESP_OK) {
        tx = NULL;
        return fail("I2S channel not created");
    }

    i2s_std_config_t stdCfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sampleRate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = BOARD_I2S_BCLK,
            .ws = BOARD_I2S_WS,
            .dout = BOARD_I2S_DOUT,
            .din = I2S_GPIO_UNUSED,
        },
    };
    if (i2s_channel_init_std_mode(tx, &stdCfg) != ESP_OK)
        return fail("I2S not configured");
    if (i2s_channel_enable(tx) != ESP_OK)
        return fail("I2S not started");
    if (xTaskCreatePinnedToCore(audioTask, "audio", 4096, NULL, 5, NULL, 0) != pdPASS)
        return fail("audio task not started");

    rate = sampleRate;
    problem = NULL;
    ESP_LOGI(TAG, "I2S ready (%u Hz)", (unsigned) sampleRate);
    return true;
}


const char *audioProblem(void)
{
    return problem;
}


void audioPlay(const uint8_t *data, uint32_t length)
{
    portENTER_CRITICAL(&lock);
    sndPtr = data;
    sndRemaining = length;
    portEXIT_CRITICAL(&lock);
}




/* Two short tones (660 and 880 Hz) at the current volume */
void audioTestTone(void)
{
    static uint8_t tone[11025 / 2];
    static int ready = 0;
    if (!ready) {
        int half = (int) sizeof(tone) / 2;
        for (int i=0; i < (int) sizeof(tone); i++) {
            int period = (i < half) ? 11025 / 660 : 11025 / 880;
            int fade = (i % half) < 200 ? (i % half) : (half - i % half) < 200 ? half - i % half : 200;
            int v = ((i % period) < period / 2 ? 100 : -100) * fade / 200;
            tone[i] = (uint8_t) (128 + v);
        }
        ready = 1;
    }
    if (problem) {
        ESP_LOGE(TAG, "Test tone: %s", problem);
        return;
    }
    ESP_LOGI(TAG, "Test tone, volume %d %%", volume);
    audioPlay(tone, sizeof(tone));
}


void audioSetVolume(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    volume = percent;
}

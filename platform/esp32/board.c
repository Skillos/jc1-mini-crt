/*
 *  JC-1 Mini CRT: basic board functions (I2C, port expander,
 *  backlight, SD card)
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "board.h"

#include <stdio.h>
#include <string.h>

#include "driver/ledc.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdmmc_cmd.h"

static const char *TAG = "board";

#define TCA9554_ADDR        0x20
#define TCA9554_REG_OUTPUT  0x01
#define TCA9554_REG_CONFIG  0x03

i2c_master_bus_handle_t boardI2c = NULL;
static i2c_master_dev_handle_t tca = NULL;
static uint8_t exioState = 0x00;


static void tcaWrite(uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = { reg, value };
    esp_err_t err = i2c_master_transmit(tca, buf, 2, 100);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "TCA9554 write: %s", esp_err_to_name(err));
}


void boardSetExio(int pin, bool high)
{
    if (high)
        exioState |= (1 << (pin - 1));
    else
        exioState &= ~(1 << (pin - 1));
    tcaWrite(TCA9554_REG_OUTPUT, exioState);
}


void boardInit(void)
{
    i2c_master_bus_config_t busCfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = BOARD_I2C_SDA,
        .scl_io_num = BOARD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&busCfg, &boardI2c));

    i2c_device_config_t devCfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = TCA9554_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(boardI2c, &devCfg, &tca));

    // All eight lines as outputs. Buzzer silent, display in reset,
    // touch controller running, SD card stays in SD mode (DAT3 high)
    exioState = (1 << (EXIO_TOUCH_RESET - 1)) | (1 << (EXIO_SD_DAT3 - 1));
    tcaWrite(TCA9554_REG_OUTPUT, exioState);
    tcaWrite(TCA9554_REG_CONFIG, 0x00);
    vTaskDelay(pdMS_TO_TICKS(100));

    // Log all devices on the bus (helps with debugging)
    char found[128] = "";
    for (int a=0x08; a < 0x78; a++)
        if (i2c_master_probe(boardI2c, a, 50) == ESP_OK)
            snprintf(found + strlen(found), sizeof(found) - strlen(found), " 0x%02x", a);
    ESP_LOGI(TAG, "I2C devices:%s", found[0] ? found : " none");

    // Backlight via PWM, off at first
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 20000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t channel = {
        .gpio_num = BOARD_LCD_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
}


void boardBacklight(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, percent * 1023 / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}


bool boardMountSd(void)
{
    boardSetExio(EXIO_SD_DAT3, true);   // DAT3 high: card in SD mode

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.slot = SDMMC_HOST_SLOT_1;
    host.flags = SDMMC_HOST_FLAG_1BIT;
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = BOARD_SD_CLK;
    slot.cmd = BOARD_SD_CMD;
    slot.d0 = BOARD_SD_D0;
    slot.width = 1;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    esp_vfs_fat_sdmmc_mount_config_t mountCfg = {
        .format_if_mount_failed = false,
        .max_files = 6,
        .allocation_unit_size = 16 * 1024,
    };

    sdmmc_card_t *card = NULL;
    esp_err_t err = esp_vfs_fat_sdmmc_mount("/sd", &host, &slot, &mountCfg, &card);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SD card not readable: %s", esp_err_to_name(err));
        return false;
    }

    sdmmc_card_print_info(stdout, card);
    return true;
}

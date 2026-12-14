/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/display/cfb.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/fs/fs.h>
#include <ff.h>

LOG_MODULE_REGISTER(blink_led, LOG_LEVEL_INF);

#define BME_NODE DT_COMPAT_GET_ANY_STATUS_OKAY(bosch_bme280)
static const struct i2c_dt_spec bme_i2c = I2C_DT_SPEC_GET(BME_NODE);

/* 1000 msec = 1 sec */
#define SLEEP_TIME_MS   1000

/* The devicetree node identifier for the "led0" alias. */
#define LED0_NODE DT_ALIAS(led0)
#define BME280_NODE DT_ALIAS(bme280)
#define DISPLAY_NODE DT_CHOSEN(zephyr_display)

/*
 * A build error on this line means your board is unsupported.
 * See the sample documentation for information on how to fix this.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);

#define FONT_FIRST_CHAR 32
#define FONT_LAST_CHAR 'k'
#define SD_MOUNT_POINT "/SD:"
#define LOG_INTERVAL_MS (60 * MSEC_PER_SEC)
#define LOG_FILENAME_PREFIX "LOG"
#define LOG_FILENAME_EXTENSION ".CSV"
#define LOG_FILENAME_LENGTH 12
#define LOG_MAX_INDEX 99999U

static uint8_t display_font[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][16];
static char current_log_path[sizeof(SD_MOUNT_POINT) + LOG_FILENAME_LENGTH + 1];
static uint32_t record_count;
static FATFS sd_fat_fs;
static struct fs_mount_t sd_mount = {
	.type = FS_FATFS,
	.flags = FS_MOUNT_FLAG_NO_FORMAT,
	.mnt_point = SD_MOUNT_POINT,
	.fs_data = &sd_fat_fs,
};

static const uint8_t display_font_rows[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][7] = {
	['A' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
	['B' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e},
	['C' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e},
	['D' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e},
	['E' - FONT_FIRST_CHAR] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f},
	['F' - FONT_FIRST_CHAR] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10},
	['H' - FONT_FIRST_CHAR] = {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
	['I' - FONT_FIRST_CHAR] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f},
	['K' - FONT_FIRST_CHAR] = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
	['L' - FONT_FIRST_CHAR] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},
	['M' - FONT_FIRST_CHAR] = {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11},
	['N' - FONT_FIRST_CHAR] = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
	['O' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
	['P' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10},
	['R' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11},
	['S' - FONT_FIRST_CHAR] = {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e},
	['T' - FONT_FIRST_CHAR] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
	['U' - FONT_FIRST_CHAR] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
	[':' - FONT_FIRST_CHAR] = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00},
	['/' - FONT_FIRST_CHAR] = {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10},
	['%' - FONT_FIRST_CHAR] = {0x19, 0x1a, 0x04, 0x08, 0x0b, 0x13, 0x00},
	['.' - FONT_FIRST_CHAR] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c},
	['0' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e},
	['1' - FONT_FIRST_CHAR] = {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e},
	['2' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f},
	['3' - FONT_FIRST_CHAR] = {0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e},
	['4' - FONT_FIRST_CHAR] = {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02},
	['5' - FONT_FIRST_CHAR] = {0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x1e},
	['6' - FONT_FIRST_CHAR] = {0x0e, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x0e},
	['7' - FONT_FIRST_CHAR] = {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
	['8' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e},
	['9' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x0e},
	['a' - FONT_FIRST_CHAR] = {0x00, 0x00, 0x0e, 0x01, 0x0f, 0x11, 0x0f},
	['k' - FONT_FIRST_CHAR] = {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},
};

FONT_ENTRY_DEFINE(blink_font, 8, 16, CFB_FONT_MONO_VPACKED, display_font,
		  FONT_FIRST_CHAR, FONT_LAST_CHAR);

static void init_display_font(void)
{
	for (size_t character = 0; character < ARRAY_SIZE(display_font_rows); character++) {
		for (size_t row = 0; row < ARRAY_SIZE(display_font_rows[character]); row++) {
			for (size_t column = 0; column < 5; column++) {
				if ((display_font_rows[character][row] & BIT(4 - column)) == 0) {
					continue;
				}

				const size_t x = column + 1;
				const size_t y = row * 2 + 1;

				for (size_t duplicate = 0; duplicate < 2; duplicate++) {
					const size_t pixel_y = y + duplicate;

					display_font[character][x * 2 + pixel_y / 8] |=
						BIT(pixel_y % 8);
				}
			}
		}
	}
}

static int format_sensor_value(char *buffer, size_t buffer_size, const char *label,
			       const struct sensor_value *value, const char *unit)
{
	int32_t deci = (int32_t)sensor_value_to_deci(value);
	int32_t magnitude = (deci < 0) ? -deci : deci;
	int ret = snprintf(buffer, buffer_size, "%s%s%d.%d%s", label,
			   (deci < 0) ? "-" : "", magnitude / 10, magnitude % 10, unit);

	if (ret < 0) {
		return ret;
	}
	return (size_t)ret >= buffer_size ? -ENOSPC : 0;
}

static int write_log_text(struct fs_file_t *file, const char *text, size_t length)
{
	ssize_t written = fs_write(file, text, length);

	if (written < 0) {
		return written;
	}

	return (size_t)written == length ? 0 : -EIO;
}

static int get_log_file_index(const char *filename, uint32_t *index)
{
	uint32_t value = 0;

	if (strlen(filename) != LOG_FILENAME_LENGTH ||
	    strncmp(filename, LOG_FILENAME_PREFIX, strlen(LOG_FILENAME_PREFIX)) != 0 ||
	    strcmp(filename + LOG_FILENAME_LENGTH - strlen(LOG_FILENAME_EXTENSION),
		   LOG_FILENAME_EXTENSION) != 0) {
		return -ENOENT;
	}

	for (size_t i = strlen(LOG_FILENAME_PREFIX);
	     i < LOG_FILENAME_LENGTH - strlen(LOG_FILENAME_EXTENSION); i++) {
		if (filename[i] < '0' || filename[i] > '9') {
			return -ENOENT;
		}

		value = value * 10U + (uint32_t)(filename[i] - '0');
	}

	*index = value;
	return 0;
}

static int create_new_log_file(void)
{
	struct fs_dir_t directory;
	struct fs_dirent entry;
	struct fs_file_t file;
	uint32_t highest_index = 0;
	int ret;

	fs_dir_t_init(&directory);
	ret = fs_opendir(&directory, SD_MOUNT_POINT);
	if (ret < 0) {
		LOG_ERR("Failed to open SD-card root directory: %d", ret);
		return ret;
	}

	while (true) {
		ret = fs_readdir(&directory, &entry);
		if (ret < 0) {
			LOG_ERR("Failed to read SD-card root directory: %d", ret);
			break;
		}
		if (entry.name[0] == '\0') {
			ret = 0;
			break;
		}

		uint32_t index;

		if (entry.type == FS_DIR_ENTRY_FILE &&
		    get_log_file_index(entry.name, &index) == 0 &&
		    index > highest_index) {
			highest_index = index;
		}
	}

	int close_ret = fs_closedir(&directory);
	if (ret == 0 && close_ret < 0) {
		LOG_ERR("Failed to close SD-card root directory: %d", close_ret);
		ret = close_ret;
	}
	if (ret < 0) {
		return ret;
	}
	if (highest_index >= LOG_MAX_INDEX) {
		LOG_ERR("No unused indexed log filename is available");
		return -ENOSPC;
	}

	uint32_t next_index = highest_index + 1U;
	ret = snprintk(current_log_path, sizeof(current_log_path),
		       SD_MOUNT_POINT "/" LOG_FILENAME_PREFIX "%05u" LOG_FILENAME_EXTENSION,
		       next_index);
	if (ret < 0 || (size_t)ret >= sizeof(current_log_path)) {
		return -ENAMETOOLONG;
	}

	fs_file_t_init(&file);
	ret = fs_open(&file, current_log_path, FS_O_CREATE | FS_O_WRITE);
	if (ret < 0) {
		LOG_ERR("Failed to create log file %s: %d", current_log_path, ret);
		return ret;
	}

	ret = fs_close(&file);
	if (ret < 0) {
		LOG_ERR("Failed to close new log file %s: %d", current_log_path, ret);
		return ret;
	}

	record_count = 0;
	LOG_INF("Created log file %s", current_log_path);
	return 0;
}

static int log_sensor_data(const struct sensor_value *temperature,
			   const struct sensor_value *pressure,
			   const struct sensor_value *humidity,
			   bool humidity_available)
{
	struct fs_dirent entry;
	struct fs_file_t file;
	char temperature_text[16];
	char pressure_text[16];
	char humidity_text[16];
	char record[64];
	int ret;

	ret = format_sensor_value(temperature_text, sizeof(temperature_text), "",
				  temperature, "");
	if (ret < 0) {
		return ret;
	}

	ret = format_sensor_value(pressure_text, sizeof(pressure_text), "", pressure, "");
	if (ret < 0) {
		return ret;
	}

	if (humidity_available) {
		ret = format_sensor_value(humidity_text, sizeof(humidity_text), "", humidity, "");
		if (ret < 0) {
			return ret;
		}
	}

	ret = fs_stat(current_log_path, &entry);
	if (ret != 0 && ret != -ENOENT) {
		LOG_ERR("Failed to inspect log file: %d", ret);
		return ret;
	}
	bool write_header = ret == -ENOENT || entry.size == 0;

	fs_file_t_init(&file);
	ret = fs_open(&file, current_log_path, FS_O_CREATE | FS_O_WRITE | FS_O_APPEND);
	if (ret < 0) {
		LOG_ERR("Failed to open log file %s: %d", current_log_path, ret);
		return ret;
	}

	if (write_header) {
		const char *header = humidity_available
					     ? "temperature_c,pressure_kpa,humidity_percent\r\n"
					     : "temperature_c,pressure_kpa\r\n";

		ret = write_log_text(&file, header, strlen(header));
		if (ret < 0) {
			LOG_ERR("Failed to write log header: %d", ret);
			goto close_file;
		}
	}

	int length = humidity_available
			     ? snprintk(record, sizeof(record), "%s,%s,%s\r\n",
					temperature_text, pressure_text, humidity_text)
			     : snprintk(record, sizeof(record), "%s,%s\r\n",
					temperature_text, pressure_text);

	if (length < 0 || (size_t)length >= sizeof(record)) {
		ret = -ENOSPC;
		goto close_file;
	}

	ret = write_log_text(&file, record, (size_t)length);
	if (ret < 0) {
		LOG_ERR("Failed to append sensor sample: %d", ret);
	}

close_file:
	{
		int close_ret = fs_close(&file);

		if (ret == 0 && close_ret < 0) {
			LOG_ERR("Failed to close log file: %d", close_ret);
			ret = close_ret;
		}
	}

	if (ret == 0) {
		record_count++;
	}

	return ret;
}

static int show_sensor_data(const struct device *display, const struct device *sensor,
			    bool save_log)
{
	struct sensor_value temperature;
	struct sensor_value humidity;
	struct sensor_value pressure;
	char temperature_text[16];
	char humidity_text[16];
	char pressure_text[16];
	char record_count_text[16];
	bool humidity_available = true;
	int ret;

	ret = sensor_sample_fetch(sensor);
	if (ret < 0) {
		LOG_ERR("BME280 sample fetch failed: %d", ret);
		return ret;
	}

	ret = sensor_channel_get(sensor, SENSOR_CHAN_AMBIENT_TEMP, &temperature);
	if (ret < 0) {
		LOG_ERR("BME280 temperature read failed: %d", ret);
		return ret;
	}

	ret = sensor_channel_get(sensor, SENSOR_CHAN_HUMIDITY, &humidity);
	if (ret == -ENOTSUP) {
		humidity_available = false;
	} else if (ret < 0) {
		LOG_ERR("BME280 humidity read failed: %d", ret);
		return ret;
	}

	ret = sensor_channel_get(sensor, SENSOR_CHAN_PRESS, &pressure);
	if (ret < 0) {
		LOG_ERR("BME280 pressure read failed: %d", ret);
		return ret;
	}

	ret = format_sensor_value(temperature_text, sizeof(temperature_text), "T: ",
				  &temperature, "C");
	if (ret < 0) {
		return ret;
	}

	if (humidity_available) {
		ret = format_sensor_value(humidity_text, sizeof(humidity_text), "H: ",
					  &humidity, "%");
		if (ret < 0) {
			return ret;
		}
	} else {
		snprintk(humidity_text, sizeof(humidity_text), "H: N/A");
		LOG_WRN("Humidity channel is unsupported by this sensor");
	}

	ret = format_sensor_value(pressure_text, sizeof(pressure_text), "P: ",
				  &pressure, "kPa");
	if (ret < 0) {
		return ret;
	}

	if (save_log) {
		ret = log_sensor_data(&temperature, &pressure, &humidity, humidity_available);
		if (ret < 0) {
			LOG_ERR("Failed to log sensor sample: %d", ret);
		}
	}

	ret = cfb_framebuffer_clear(display, false);
	if (ret < 0) {
		return ret;
	}

	ret = cfb_print(display, temperature_text, 0, 0);
	if (ret < 0) {
		return ret;
	}

	ret = cfb_print(display, humidity_text, 0, 16);
	if (ret < 0) {
		return ret;
	}

	ret = cfb_print(display, pressure_text, 0, 32);
	if (ret < 0) {
		return ret;
	}

	snprintk(record_count_text, sizeof(record_count_text), "REC: %u", record_count);
	ret = cfb_print(display, record_count_text, 0, 48);
	if (ret < 0) {
		return ret;
	}

	return cfb_framebuffer_finalize(display);
}

int main(void)
{
	const struct device *display = DEVICE_DT_GET(DISPLAY_NODE);
	const struct device *sensor = DEVICE_DT_GET(BME280_NODE);
	int ret;
	bool led_state = true;
	int64_t next_log_time = k_uptime_get() + LOG_INTERVAL_MS;

	uint8_t id = 0;
	ret = i2c_reg_read_byte_dt(&bme_i2c, 0xD0, &id);
	printk("chip id read: ret=%d id=0x%02x (0x60=BME280, 0x58=BMP280)\n", ret, id);

	if (!device_is_ready(display)) {
		LOG_ERR("Display device is not ready");
		return -ENODEV;
	}

	if (!device_is_ready(sensor)) {
		LOG_ERR("BME280 sensor is not ready");
		return -ENODEV;
	}

	ret = fs_mount(&sd_mount);
	if (ret < 0) {
		LOG_ERR("Failed to mount FAT32 SD card: %d", ret);
		return ret;
	}
	LOG_INF("SD card mounted at %s", SD_MOUNT_POINT);

	ret = create_new_log_file();
	if (ret < 0) {
		return ret;
	}

	ret = display_set_pixel_format(display, PIXEL_FORMAT_MONO10);
	if (ret < 0) {
		ret = display_set_pixel_format(display, PIXEL_FORMAT_MONO01);
		if (ret < 0) {
			LOG_ERR("Failed to set display pixel format: %d", ret);
			return ret;
		}
	}

	ret = cfb_framebuffer_init(display);
	if (ret < 0) {
		LOG_ERR("Failed to initialize display framebuffer: %d", ret);
		return ret;
	}

	ret = display_blanking_off(display);
	if (ret < 0) {
		LOG_ERR("Failed to enable display: %d", ret);
		return ret;
	}

	init_display_font();

	if (!gpio_is_ready_dt(&led)) {
		LOG_ERR("LED GPIO device is not ready");
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
		LOG_ERR("Failed to configure LED GPIO: %d", ret);
		return ret;
	}

	ret = show_sensor_data(display, sensor, false);
	if (ret < 0) {
		LOG_ERR("Failed to read sensor or update display: %d", ret);
		return ret;
	}

	while (1) {
		ret = gpio_pin_toggle_dt(&led);
		if (ret < 0) {
			LOG_ERR("Failed to toggle LED: %d", ret);
			return ret;
		}

		led_state = !led_state;
		LOG_INF("LED state: %s", led_state ? "ON" : "OFF");
		int64_t now = k_uptime_get();
		bool save_log = now >= next_log_time;

		if (save_log) {
			next_log_time += LOG_INTERVAL_MS;
		}

		ret = show_sensor_data(display, sensor, save_log);
		if (ret < 0) {
			LOG_ERR("Failed to read sensor or update display: %d", ret);
			return ret;
		}

		k_msleep(SLEEP_TIME_MS);
	}
}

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

static uint8_t display_font[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][16];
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

static int show_sensor_data(const struct device *display, const struct device *sensor,
			    bool led_state)
{
	struct sensor_value temperature;
	struct sensor_value humidity;
	struct sensor_value pressure;
	char temperature_text[16];
	char humidity_text[16];
	char pressure_text[16];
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

	ret = cfb_print(display, led_state ? "LED: ON" : "LED: OFF", 0, 48);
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

	ret = show_sensor_data(display, sensor, led_state);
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
		ret = show_sensor_data(display, sensor, led_state);
		if (ret < 0) {
			LOG_ERR("Failed to read sensor or update display: %d", ret);
			return ret;
		}

		k_msleep(SLEEP_TIME_MS);
	}
}

/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/display.h>
#include <zephyr/display/cfb.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(blink_led, LOG_LEVEL_INF);

/* 1000 msec = 1 sec */
#define SLEEP_TIME_MS   1000

/* The devicetree node identifier for the "led0" alias. */
#define LED0_NODE DT_ALIAS(led0)
#define DISPLAY_NODE DT_CHOSEN(zephyr_display)

/*
 * A build error on this line means your board is unsupported.
 * See the sample documentation for information on how to fix this.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);

#define FONT_FIRST_CHAR 32
#define FONT_LAST_CHAR 85

static uint8_t display_font[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][16];
static const uint8_t display_font_rows[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][7] = {
	['A' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
	['B' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e},
	['D' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e},
	['E' - FONT_FIRST_CHAR] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f},
	['F' - FONT_FIRST_CHAR] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10},
	['I' - FONT_FIRST_CHAR] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f},
	['K' - FONT_FIRST_CHAR] = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
	['L' - FONT_FIRST_CHAR] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},
	['N' - FONT_FIRST_CHAR] = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
	['O' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
	['S' - FONT_FIRST_CHAR] = {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e},
	['T' - FONT_FIRST_CHAR] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
	['U' - FONT_FIRST_CHAR] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
	[':' - FONT_FIRST_CHAR] = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00},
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

static int show_led_state(const struct device *display, bool led_state)
{
	int ret;

	ret = cfb_framebuffer_clear(display, false);
	if (ret < 0) {
		return ret;
	}

	ret = cfb_print(display, "BLINK LED", 0, 0);
	if (ret < 0) {
		return ret;
	}

	ret = cfb_print(display, led_state ? "STATUS: ON" : "STATUS: OFF", 0, 16);
	if (ret < 0) {
		return ret;
	}

	return cfb_framebuffer_finalize(display);
}

int main(void)
{
	const struct device *display = DEVICE_DT_GET(DISPLAY_NODE);
	int ret;
	bool led_state = true;

	if (!device_is_ready(display)) {
		LOG_ERR("Display device is not ready");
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

	ret = show_led_state(display, led_state);
	if (ret < 0) {
		LOG_ERR("Failed to update display: %d", ret);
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
		ret = show_led_state(display, led_state);
		if (ret < 0) {
			LOG_ERR("Failed to update display: %d", ret);
			return ret;
		}

		k_msleep(SLEEP_TIME_MS);
	}
}

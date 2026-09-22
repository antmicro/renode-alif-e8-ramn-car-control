/*
 * Copyright (c) 2026 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/can.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/atomic.h>

#include "warning_screen.h"

#define CAN_NODE DT_CHOSEN(zephyr_canbus)

#define WARNING_SCREEN_ID 0x400

static atomic_t warning_color = ATOMIC_INIT(WARNING_SCREEN_COLOR_DARK);

void warning_screen_set_color(enum warning_screen_color color)
{
	atomic_set(&warning_color, (atomic_val_t)color);
}

enum warning_screen_color warning_screen_get_color(void)
{
	return (enum warning_screen_color)atomic_get(&warning_color);
}

int warning_screen_send(bool active)
{
	const struct device *const can = DEVICE_DT_GET(CAN_NODE);
	struct can_frame frame = {.id = WARNING_SCREEN_ID, .dlc = 1};

	frame.data[0] = active ? (uint8_t)warning_screen_get_color() : WARNING_SCREEN_CLEAR;

	return can_send(can, &frame, K_MSEC(100), NULL, NULL);
}

static const char *color_name(enum warning_screen_color color)
{
	return color == WARNING_SCREEN_COLOR_LIGHT ? "light" : "dark";
}

static int cmd_warning_screen_color(const struct shell *sh, size_t argc, char **argv)
{
	enum warning_screen_color color;

	if (argc == 1) {
		shell_print(sh, "%s", color_name(warning_screen_get_color()));
		return 0;
	}

	if (strcmp(argv[1], "dark") == 0) {
		color = WARNING_SCREEN_COLOR_DARK;
	} else if (strcmp(argv[1], "light") == 0) {
		color = WARNING_SCREEN_COLOR_LIGHT;
	} else {
		shell_error(sh, "Invalid color: %s (expected 'dark' or 'light')", argv[1]);
		return -EINVAL;
	}

	warning_screen_set_color(color);
	shell_print(sh, "Warning screen color set to %s", argv[1]);

	return 0;
}

static int cmd_warning_screen_send(const struct shell *sh, size_t argc, char **argv)
{
	int ret;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	ret = warning_screen_send(true);
	if (ret < 0) {
		shell_error(sh, "Failed to send warning: %d", ret);
		return ret;
	}

	shell_print(sh, "Warning sent");

	return 0;
}

static int cmd_warning_screen_clear(const struct shell *sh, size_t argc, char **argv)
{
	int ret;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	ret = warning_screen_send(false);
	if (ret < 0) {
		shell_error(sh, "Failed to clear the warning: %d", ret);
		return ret;
	}

	shell_print(sh, "Warning cleared");

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(warning_screen_cmds,
	SHELL_CMD_ARG(color, NULL,
		      "Get or set the warning screen color\n"
		      "Usage: warning_screen color [dark|light]",
		      cmd_warning_screen_color, 1, 1),
	SHELL_CMD(send, NULL, "Send a warning with the configured color",
		  cmd_warning_screen_send),
	SHELL_CMD(clear, NULL, "Clear the warning", cmd_warning_screen_clear),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(warning_screen, &warning_screen_cmds, "Warning screen control",
		   NULL);

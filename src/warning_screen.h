/*
 * Copyright (c) 2026 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef WARNING_SCREEN_H_
#define WARNING_SCREEN_H_

#include <stdbool.h>

/* Warning screen color theme values sent over CAN. */
enum warning_screen_color {
	WARNING_SCREEN_CLEAR = 0,
	WARNING_SCREEN_COLOR_DARK,
	WARNING_SCREEN_COLOR_LIGHT,
};

void warning_screen_set_color(enum warning_screen_color color);
enum warning_screen_color warning_screen_get_color(void);
int warning_screen_send(bool active);

#endif /* WARNING_SCREEN_H_ */

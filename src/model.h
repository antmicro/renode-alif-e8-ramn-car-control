/*
 * Copyright (c) 2026 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_MODEL_H_
#define APP_MODEL_H_

#include <stddef.h>
#include <stdint.h>

/* Vela model input: [1, 80, 3] int8. */
#ifndef MODEL_INPUT_SIZE
#define MODEL_INPUT_SIZE (80 * 3)
#endif

#define MODEL_OUTPUT_SIZE 2

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize the embedded Vela-compiled TFLite Micro model. */
int model_init(void);

/* Run one inference and return two dequantized scores in output. */
int model_run(const int8_t *input, size_t input_size, float output[MODEL_OUTPUT_SIZE]);

#ifdef __cplusplus
}
#endif

#endif /* APP_MODEL_H_ */

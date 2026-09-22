/*
 * Copyright (c) 2026 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <math.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/timing/timing.h>

#include "model.h"
#include "warning_screen.h"

#define SENSOR_NODE DT_NODELABEL(adxl372)
#define CAN_NODE    DT_CHOSEN(zephyr_canbus)

#define QUANTIZATION_INPUT_SCALE 0.06901705265045166f
#define QUANTIZATION_INPUT_ZERO  10

#define POLLING_INTERVAL_MS 50
#define WARNING_SCREEN_MS 2000
#define WARNING_SCREEN_CYCLES (WARNING_SCREEN_MS / POLLING_INTERVAL_MS)

RING_BUF_DECLARE(imu_buffer, MODEL_INPUT_SIZE);

static int8_t model_input[MODEL_INPUT_SIZE] __aligned(16);

static const float input_scale[3] = {
	0.8776022f,
	0.22701505f,
	0.01625156f,
};

static const float input_zero[3] = {
	0.0f,
	0.0f,
	9.809596f,
};

/* CAN 0x372: X, Y, Z in 0.1 m/s^2 (signed LE16), sequence (LE16). */
static int16_t decimeters_per_second_squared(const struct sensor_value *value)
{
	return value->val1 * 10 + value->val2 / 100000;
}

/* Print 0.1 m/s^2 values using fixed-point representation. */
static void print_axis(const char *name, int16_t value)
{
	uint16_t magnitude = value < 0 ? -value : value;

	printk(" %s %s%u.%u", name, value < 0 ? "-" : "",
	       magnitude / 10, magnitude % 10);
}

void preprocess_input(int16_t input[3], int8_t output[3])
{
	for (uint32_t i = 0; i < 3; i++) {
		int16_t param = input[i];
		float value = param / 10.0f;
		float normalized = asinhf((value - input_zero[i]) / input_scale[i]);
		int8_t quantized = (int8_t)(normalized / QUANTIZATION_INPUT_SCALE) +
				   QUANTIZATION_INPUT_ZERO;

		output[i] = quantized;
	}
}

int main(void)
{
	const struct device *const sensor = DEVICE_DT_GET(SENSOR_NODE);
	const struct device *const can = DEVICE_DT_GET(CAN_NODE);
	struct sensor_value acceleration[3];
	struct can_frame frame = {
		.id = 0x372,
		.dlc = 8,
	};
	int16_t scaled[3];
	int8_t prepared[3];
	float processed_output[MODEL_OUTPUT_SIZE];
	bool wait_for_first_sample = true;
	uint16_t sequence = 0;
	int ret;
	int64_t t_start;
	int warning_screen_counter = 0;

	timing_init();
	timing_start();

	if (model_init() != 0) {
		printk("Model initialization failed\n");
		return 1;
	}

	if (!device_is_ready(sensor) || !device_is_ready(can)) {
		printk("Sensor or CAN controller is not ready\n");
		return 0;
	}

	ret = can_start(can);
	if (ret != 0) {
		printk("CAN start failed: %d\n", ret);
		return 0;
	}

	printk("ADXL372 -> CAN 0x372 at 20 Hz\n");

	t_start = k_uptime_get();

	while (true) {
		ret = sensor_sample_fetch(sensor);
		if (ret == 0) {
			ret = sensor_channel_get(sensor, SENSOR_CHAN_ACCEL_XYZ,
						 acceleration);
		}

		if (ret == 0) {
			for (int axis = 0; axis < 3; axis++) {
				scaled[axis] =
					decimeters_per_second_squared(&acceleration[axis]);
				sys_put_le16(scaled[axis], &frame.data[2 * axis]);
			}

			if (IS_ENABLED(CONFIG_APP_PRINT_ACCELERATION)) {
				printk("#%u", sequence);
				print_axis("X", scaled[0]);
				print_axis("Y", scaled[1]);
				print_axis("Z", scaled[2]);
				printk(" m/s^2\n");
			}

			/* Fill the buffer with the first sample to avoid latency. */
			if (wait_for_first_sample) {
				preprocess_input(scaled, prepared);

				for (uint8_t i = 0; i < MODEL_INPUT_SIZE / 3; i++) {
					ring_buf_put(&imu_buffer, (uint8_t *)prepared, 3);
				}

				wait_for_first_sample = false;
			}

			if (ring_buf_space_get(&imu_buffer) == 0) {
				timing_t start_time;
				timing_t end_time;
				uint64_t total_cycles;
				uint64_t total_ns;
				int model_ret;

				ring_buf_peek(&imu_buffer, (uint8_t *)model_input,
					      MODEL_INPUT_SIZE);

				start_time = timing_counter_get();
				model_ret = model_run(model_input, sizeof(model_input),
						      processed_output);
				end_time = timing_counter_get();

				if (model_ret != 0) {
					printk("Model invocation failed: %d\n", model_ret);
					continue;
				}

				if (IS_ENABLED(CONFIG_APP_PRINT_MODEL_OUTPUT)) {
					total_cycles = timing_cycles_get(&start_time, &end_time);
					total_ns = timing_cycles_to_ns(total_cycles);

					printk("Model executed in time: %llu us.\n",
					       (unsigned long long)(total_ns / 1000));

					printk("Outputs %i : %i\n",
					       (int32_t)(processed_output[0] * 1000),
					       (int32_t)(processed_output[1] * 1000));
				}

				/* Remove one sample from the buffer. */
				ring_buf_get(&imu_buffer, (uint8_t *)model_input, 3);

				if (processed_output[0] > processed_output[1]) {
					if (IS_ENABLED(CONFIG_APP_PRINT_MODEL_OUTPUT)) {
						printk("No anomalies\n");
					}

					if(warning_screen_counter > 0) {
						warning_screen_counter--;
					}
				} else {
					if (IS_ENABLED(CONFIG_APP_PRINT_MODEL_OUTPUT)) {
						printk("Anomaly detected\n");
					}
					warning_screen_counter = WARNING_SCREEN_CYCLES;
				}

				warning_screen_send(warning_screen_counter > 0);
			}

			/* Preprocess and store the accelerometer sample. */
			preprocess_input(scaled, prepared);
			ring_buf_put(&imu_buffer, (uint8_t *)prepared, 3);

			sys_put_le16(sequence++, &frame.data[6]);
			ret = can_send(can, &frame, K_MSEC(2), NULL, NULL);
		}

		if (ret != 0) {
			printk("Sample/CAN error: %d\n", ret);
		}

		t_start += POLLING_INTERVAL_MS;
		k_sleep(K_TIMEOUT_ABS_MS(t_start));
	}
}

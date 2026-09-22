/*
 * Copyright (c) 2026 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "model.h"

#include <errno.h>
#include <string.h>

#include <tensorflow/lite/micro/micro_interpreter.h>
#include <tensorflow/lite/micro/micro_mutable_op_resolver.h>
#include <tensorflow/lite/micro/system_setup.h>
#include <tensorflow/lite/schema/schema_generated.h>

#include <zephyr/devicetree.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/sys_io.h>

/* Generated from the Vela-compiled .tflite file. Defines model_data[]. */
#include "model_data.inc"

#ifndef MODEL_ARENA_SIZE
#define MODEL_ARENA_SIZE (64 * 1024)
#endif

namespace {
alignas(16) uint8_t arena[MODEL_ARENA_SIZE];
tflite::MicroMutableOpResolver<5> resolver;
tflite::MicroInterpreter *interpreter = nullptr;
} /* namespace */

extern "C" int model_init(void)
{
	const tflite::Model *model;
	const TfLiteTensor *input;
	const TfLiteTensor *output;

	if (interpreter != nullptr) {
		return 0;
	}

	tflite::InitializeTarget();

	model = tflite::GetModel(model_data);
	if (model->version() != TFLITE_SCHEMA_VERSION) {
		printk("TFLM: unsupported schema version\n");
		return -EINVAL;
	}

	if (resolver.AddEthosU() != kTfLiteOk) {
		printk("TFLM: AddEthosU failed\n");
		return -EINVAL;
	}

	resolver.AddQuantize();
	resolver.AddDequantize();
	resolver.AddElu();
	resolver.AddStridedSlice();

	static tflite::MicroInterpreter instance(model, resolver, arena, sizeof(arena));

	if (instance.AllocateTensors() != kTfLiteOk) {
		printk("TFLM: AllocateTensors failed\n");
		return -ENOMEM;
	}

	input = instance.input(0);
	output = instance.output(0);

	if (!input || !output || input->type != kTfLiteInt8 ||
	    input->bytes != MODEL_INPUT_SIZE || output->type != kTfLiteInt8 ||
	    output->bytes != MODEL_OUTPUT_SIZE ||
	    instance.inputs_size() != 1 || instance.outputs_size() != 1) {
		printk("TFLM: unexpected tensor type, size or count\n");
		return -EINVAL;
	}

	interpreter = &instance;

	printk("TFLM: ready, arena used: %u bytes\n",
	       (unsigned int)instance.arena_used_bytes());

	return 0;
}

extern "C" int model_run(const int8_t *input, size_t input_size,
			 float output[MODEL_OUTPUT_SIZE])
{
	TfLiteTensor *input_tensor;
	const TfLiteTensor *output_tensor;

	if (interpreter == nullptr || input == nullptr || output == nullptr ||
	    input_size != MODEL_INPUT_SIZE) {
		return -EINVAL;
	}

	input_tensor = interpreter->input(0);
	memcpy(input_tensor->data.int8, input, input_size);

	if (interpreter->Invoke() != kTfLiteOk) {
		printk("TFLM: Invoke failed\n");
		return -EIO;
	}

	output_tensor = interpreter->output(0);

	for (size_t i = 0; i < MODEL_OUTPUT_SIZE; i++) {
		output[i] = (output_tensor->data.int8[i] - output_tensor->params.zero_point) *
			    output_tensor->params.scale;
	}

	return 0;
}

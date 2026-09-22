/*
 * Copyright (c) 2026 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>

#define LOCAL_DTCM_START  0x20000000ULL
#define LOCAL_DTCM_END    0x20040000ULL
#define GLOBAL_DTCM_START 0x58800000ULL

#define LOCAL_ITCM_START  0x00000000ULL
#define LOCAL_ITCM_END    0x00040000ULL
#define GLOBAL_ITCM_START 0x58000000ULL

uint64_t ethosu_address_remap(uint64_t address, int index)
{
	(void)index;

	/* RTSS-HE DTCM: local CPU address to system-wide address. */
	if (address >= LOCAL_DTCM_START && address < LOCAL_DTCM_END) {
		return address - LOCAL_DTCM_START + GLOBAL_DTCM_START;
	}

	/* RTSS-HE ITCM: local CPU address to system-wide address. */
	if (address >= LOCAL_ITCM_START && address < LOCAL_ITCM_END) {
		return address - LOCAL_ITCM_START + GLOBAL_ITCM_START;
	}

	return address;
}

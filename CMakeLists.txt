cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(adxl372_can)

target_sources(app PRIVATE src/main.c src/warning_screen.c src/model.cpp src/ethosu_address_remap.c)

zephyr_compile_definitions(
	NPU_REGIONCFG_0=3
	NPU_REGIONCFG_1=0
	NPU_REGIONCFG_2=0
	NPU_QCONFIG=3
)

add_subdirectory(drivers)

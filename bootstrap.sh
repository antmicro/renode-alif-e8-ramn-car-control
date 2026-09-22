#!/usr/bin/env bash

set -euxo pipefail

if [[ ! -d sources/zephyr ]]; then
    mkdir -p sources/zephyr
    git clone --branch v4.5.0-rc1 --single-branch https://github.com/zephyrproject-rtos/zephyr.git sources/zephyr
    cd sources/zephyr
    git apply ../../patches/zephyr-adxl372-decoder.patch
    cd ../..
fi

cd sources
# The binary is used by Renode script and launch.json configuration.
wget https://dl.antmicro.com/projects/renode/ensemble_e8_ak--zephyr-samples_ethos_ramn_carla_adxl_prints.elf-s_1597100-76f370e989d99426eaa60a7a672a0a50763257e4
cd ..
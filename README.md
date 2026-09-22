# Alif Ensemble E8 with RAMN and CARLA in Renode

Copyright (c) 2022-2026 [Antmicro](https://www.antmicro.com)

This repository contains a demo showcasing an automotive event detection system simulated in Renode.

This work has been carried out in collaboration with [Analog Devices](https://www.analog.com/en/index.html) as part of the [Project Solas](https://www.analog.com/en/ai/project-solas.html) effort.

The demo shows how an Alif Ensemble E8 processor can detect driving anomalies transmitted over a simulated CAN network. As shown in [Figure 1](#figure-1), CARLA simulates the vehicle and streams its accelerometer readings into an emulated ADXL372 sensor connected to the Alif E8. A neural network running on the E8's Ethos-U55 NPU analyzes this data to detect anomalies, and the Zephyr application reports them over CAN to the RAMN ECUs.

Everything except CARLA runs in Renode, so the whole setup works without physical hardware.

<a id="figure-1"></a>
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="ALIF_RAMN_CARLA_dark.png">
  <source media="(prefers-color-scheme: light)" srcset="ALIF_RAMN_CARLA_light.png">
  <img alt="Architectural overview of Alif, RAMN, and CARLA interaction" src="ALIF_RAMN_CARLA_light.png">
</picture>

## Setting up RAMN and CARLA

### Prerequisites

First, install the required packages. On Ubuntu, they can be installed using:

```sh
sudo apt update
sudo apt install -y ca-certificates wget git python3 python3-venv can-utils iproute2 kmod fontconfig libsdl2-2.0-0 libvulkan1 libomp5 xdg-user-dirs
```

Next, download RAMN and CARLA:

```sh
git clone --branch=alif_setup https://github.com/antmicro/RAMN RAMN
mkdir CARLA_0.9.16
wget -q -O- https://downloads.carlasim.com/Linux/CARLA_0.9.16.tar.gz -O CARLA_0.9.16.tar.gz
tar -xf CARLA_0.9.16.tar.gz -C CARLA_0.9.16 && rm CARLA_0.9.16.tar.gz
```

Then, create the CAN interface:

```sh
sudo modprobe vcan
sudo ip link add vcan0 type vcan
sudo ip link set vcan0 mtu 16
sudo ip link set vcan0 up
```

## Connecting CARLA to Renode

If you don't already have Renode installed, install the latest [nightly build](https://github.com/renode/renode#nightly-builds).

Start Renode with:

```sh
renode renode/run.resc --robot-server-port 5555
```

The `--robot-server-port 5555` option is required. The CARLA script connects to Renode's Robot server on that port and uses it to advance virtual time. Renode never advances time on its own, so the simulation stays paused until the CARLA script starts it.

`run.resc` sets up everything that runs in Renode:

- It downloads prebuilt firmware for Alif and ECUA, so you don't need to build anything.
  To use your own build of the Zephyr app instead, see the section about [building the app from source](#build-from-source).
  For building the ECUs' firmware, see the section on [RAMN](#ramn).
- It includes Renode's `scripts/multi-node/ramn.resc`, which creates the four RAMN ECUs (ECUA-ECUD) on a shared CAN hub.
- It connects Alif's CAN controller to that hub, which is bridged to the host's `vcan0`, where the CARLA script reads and writes CAN frames.
- It opens two windows in addition to the Renode Monitor:
  - **Alif `uart2`**: the Zephyr shell of the app. Available options are `help`, `can`, `sensor`, `i2c`, or `warning_screen`.
  - **ECUA `spi2.screen`**: the ST7789 display of RAMN's gateway ECU (ECUA).

### CARLA setup

Start CARLA with:

```sh
./CARLA_0.9.16/CarlaUE4.sh -RenderOffScreen -quality-level=Low &
```

Give CARLA a couple of seconds to start before proceeding.

Then, enter the RAMN script folder:

```sh
cd RAMN/scripts/carla/
```
**NOTE**
To run the scripts, you need to have `uv` installed. It will automatically install the Python interpreter in a version supported by CARLA with all required packages. To install `uv`, follow its [installation instructions](https://docs.astral.sh/uv/getting-started/installation/).

This folder has two scripts to choose from:

- `RAMN_CARLA_Automatic` runs the autopilot.
- `RAMN_CARLA_Manual` lets you control the vehicle with a keyboard.

Use

```sh
uv run RAMN_CARLA_Automatic.py -l --CAN --renode-port 5555 &
```

or

```sh
uv run RAMN_CARLA_Manual.py --CAN --renode-port 5555 &
```

The `--renode-port` must match the Renode `--robot-server-port` option.

The `-l` (`--loop`) option makes the autopilot pick a new random destination each time it reaches the current one, so the car keeps driving.
The manual script doesn't have this option.

In manual mode, the control scheme will be printed on the terminal from which the `RAMN_CARLA_Manual.py` script was started.

## Controlling CARLA from Renode's UI

Start Renode with the new UI using:
```sh
./renode zephyr-app/renode/run.resc --robot-server-port 5555 --ui
```

Start the **manual** CARLA script as described in the  [Setting up RAMN and CARLA](#setting-up-ramn-and-carla) section.
Focus the `Displays` tab in the Renode UI. From there, the following controls are available:
  * `W` - increase throttle (releasing `W` releases the throttle)
  * `S` - increase braking (releasing `S` releases the brake)
  * `A` - steer left
  * `D` - steer right

 **NOTE**: The shortcuts only work when the `Displays` tab is focused in the Renode UI.

To start driving, you need to hold `W` for a moment, at least until the `Gear` value in the CARLA window changes from `N` (neutral) to `1` (first gear).

## The Zephyr App

The target platform for the app is the Alif Ensemble E8 DevKit RTSS-HE core (`ensemble_e8_dk/ae822fa0e5597ls0/rtss_he`).
CAN uses the E8's CAN-FD controller (CAST CAN-CTRL IP) through the out-of-tree `drivers/can/can_cast.c` driver, ported from [Alif's Zephyr fork](https://github.com/alifsemi/zephyr_alif) to upstream Zephyr.

### Shell commands

The `warning_screen` shell command configures and tests the warning screen:

- `warning_screen color [dark|light]` prints or selects the color used by `warning_screen_send()`.
- `warning_screen send` sends a warning with the selected color.
- `warning_screen clear` clears the warning.

### Build from source

Run the setup and build the commands from the parent directory of the cloned app repository.

```sh
west init -l /path/to/zephyr-app
west update
west packages pip --install
west zephyr-export
```

Apply the app's patch series before building. It fixes the ADXL372 `sensor get` shell command and adds the SETOOLS flash runner for the DevKit.

```sh
west patch apply
west build -p always -b ensemble_e8_dk/ae822fa0e5597ls0/rtss_he /path/to/this/repo -d build
```

You can additionally pass `-DCONFIG_APP_PRINT_ACCELERATION` to the build command to make the app echo acceleration values received from CARLA, which is useful for debugging.

To run your build instead of the prebuilt firmware, set `$alif_bin` before `run.resc` is loaded:

```sh
renode --robot-server-port 5555 -e '$alif_bin=@/path/to/zephyr-app/build/zephyr/zephyr.elf' -e 'include @/path/to/zephyr-app/renode/run.resc'
```

### Flash Ensemble E8 DevKit

Set `ALIF_SE_TOOLS_DIR` to your Alif Security Toolkit installation.

```sh
export ALIF_SE_TOOLS_DIR=/path/to/SETOOLS
```

Connect the DevKit through PRG USB and set SW4 to SEUART for programming, then flash it using:

```sh
west flash -r alif_flash -d build --port=/dev/ttyACM0
```

### Changing TFLite model

The application comes with a pre-compiled model in `src/model_data.inc`.

If you'd like to use a different model for the application, convert it to TensorFlow Lite format (e.g. `./model.tflite`) and create a new `src/model_data.inc` file with `xxd` as follows:

```bash
xxd -i -n model_data model.tflite |
  sed 's/^unsigned /const unsigned /' |
  sed 's/^const unsigned char /alignas(16) const unsigned char /' > ./src/model_data.inc
```

The `sed` commands add alignment attribute and const keyword to the model data.

After that, simply rebuild the app.

### Zephelin tracing

To enable Zephelin tracing, you need to first apply the following patches:

```sh
west patch -sm zephelin -dm zephyr -b "zephyr/patches-releases/v4.5.0-rc1" -l "zephyr/patches-releases/v4.5.0-rc1.yml" apply
west patch -sm zephelin -dm tflite-micro -b "zephyr/patches-releases/v4.5.0-rc1" -l "zephyr/patches-releases/v4.5.0-rc1.yml" apply
```

Then, install Zephelin dependencies:

```sh
uv pip install -r /path/to/zephyr-app/../zephelin/requirements.txt
```

After this, build the application with the `zpl.conf` option enabled:

```sh
west build -p always -b ensemble_e8_dk/ae822fa0e5597ls0/rtss_he /path/to/zephyr-app -d build -- -DEXTRA_CONF_FILE=zpl.conf
```

This config enables TFLM tracing through `uart4`.

To collect traces, run the `west zpl-uart-capture` command:

```sh
west zpl-uart-capture <serial-port> 115200 ./trace.ctf
```

On the Alif Ensemble E8 DevKit, switch SW4 to UART4, open the capture and reset the board.
In Renode, load the script, then open `/tmp/zpl-trace-uart` before starting emulation.

Press Ctrl-C in the capture terminal to flush and close the trace.

In Renode, pause emulation before stopping capture and quit Renode after the capture command exits.

After capture, to be able to load it in the viewer, convert it to TEF format as follows:

```sh
west zpl-prepare-trace trace.ctf --tflm-model-paths src/models/model_fast.tflite -o trace.tef
```

The produced file can be visualized with [Zephelin Trace Viewer](https://antmicro.github.io/zephelin-trace-viewer/).

#### Live tracing

Zephelin provides live tracing features for the running application.
To enable live tracing, install Zephelin server dependencies:

```sh
uv pip install -r /path/to/zephyr-app/../zephelin/server/requirements.txt
```

And start it with:

```sh
west zpl-live-server --tcp-server-port 5001 --backend-port 8001 --tflm-model-paths src/models/model_fast.tflite
```

The Zephelin Trace Viewer frontend should be available under `localhost:8001`.
After you open it in a browser, click "Enable streaming".

Then, run or reset the Zephyr application and the capture script with additional parameters:

```sh
west zpl-uart-capture <serial-port> 115200 ./trace.ctf --send-to-remote 127.0.0.1:5001
```

After that, traces should start appearing in the Zephelin Trace Viewer in realtime.

## RAMN

To build the ECUs' firmware, enter the RAMN root directory with:

```sh
cd RAMN/
```

and then build it using:

```sh
podman run --rm -e STM32_IMPORT_FLAG -e NAME_SUFFIX=-watchdog -v "$PWD":/workspace docker.io/xanderhendriks/stm32cubeide:15.0 /workspace/scripts/build/BUILD_Clean_Debug_elf.sh -DWATCHDOG_ENABLE
```

You can also use Docker, in which case you can omit the leading `docker.io/`, as it is implied.

Each ECU can be built in two variants. The `run.resc` loads the watchdog variants by default.

- With the watchdog, an ECU resets if its firmware hangs for about a second, as a real ECU's watchdog would.
- Without it, a hung ECU stays hung, which makes debugging easier.

To build without the watchdog, omit the `-e NAME_SUFFIX=-watchdog` and `-DWATCHDOG_ENABLE` options.

To run your build instead of the prebuilt firmware, set `$ecua_bin` before `run.resc` is loaded:

```sh
renode --robot-server-port 5555 -e '$ecua_bin=@/path/to/RAMN/build/ECUA-watchdog.elf' -e 'include @/path/to/zephyr-app/renode/run.resc'
```

## Developing with a virtual platform

[Renode VS Code Extension](https://marketplace.visualstudio.com/items?itemName=Antmicro.renode)
brings Renode integration to Visual Studio Code.

After opening this project in VS Code, you will be prompted to install the Renode extension, if it is not already installed.

### Running the pre-configured setup

After connecting to a Renode instance, you can press Ctrl+F5 to launch the pre-configured setup.

### Debugging the pre-configured setup

To fetch resources required for debugging, run the `bootstrap.sh` script.
This script clones the Zephyr repository to `sources/zephyr` for source level debugging.
GDB with support for ARM Cortex-M must be installed on the system.
By default, `gdb-multiarch` is assumed, but it can be customized in `launch.json`.
After connecting to a Renode instance, you can press F5 to start debugging.

![Debugging the demo](assets/demo.gif)

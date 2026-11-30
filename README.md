# MA2304PNS Linux ALSA SoC driver

This repository holds the Linux drivers I wrote for the MA2304PNS Class-D amplifier on a Raspberry Pi. It has three parts that together turn a Raspberry Pi amplifier HAT (the MERUS Amp piHAT Max) into an ALSA sound card:

- an ALSA SoC **codec driver** for the MA2304PNS (`ma2304xx`),
- a **machine driver** (`merus-amp-max`) that links the Raspberry Pi's I²S controller to the amplifier,
- a **device-tree overlay** that describes the HAT to the kernel.

## Repository layout

The files sit at the paths they take in the Raspberry Pi kernel tree, because the makefile copies them there:

```
linux/sound/soc/codecs/ma2304xx.c                       codec driver
linux/sound/soc/codecs/ma2304xx.h                       register map used by both drivers
linux/sound/soc/bcm/merus-amp-max.c                     machine driver
linux/arch/arm/boot/dts/overlays/merus-amp-max-overlay.dts   device-tree overlay
makefile                                                patches, builds and installs the kernel
```

## The codec driver

The codec driver talks to the amplifier over I²C through a regmap with 16-bit register addresses and 8-bit values. When the component probes, it loads the amplifier's DSP program: it takes the program as 16-bit words, splits it into bytes and writes it to the DSP memory at address `0x1000` with a single bulk write.

The digital audio interface accepts I²S, left-justified and right-justified data, with any combination of bit-clock and frame-sync polarity. The amplifier always runs as the clock slave. It supports 16-, 20-, 24- and 32-bit samples at rates from 32 kHz to 192 kHz, and the TDM slot callback maps the incoming slots to the DSP's input channels. Muting puts the amplifier into standby and drives its mute line. The driver also requests the amplifier's enable, mute, mode-select and error GPIOs and its `VDD`, `VDD_IO` and `PVDD` supplies.

### The DSP program is not included

The DSP program is exported from the MERUS Amplifier Configurator as a `PROGRAM_CODE` array of 16-bit words. That export is not part of this repository. In `ma2304xx.c`, `PROGRAM_CODE[PROGRAM_PACK_SIZE]` is an empty placeholder (`{ 0 }`); paste the Configurator's export there before building, otherwise the driver loads an all-zero program into the DSP.

## The machine driver

The machine driver registers the `snd_rpi_merus_amp_max` sound card. Its DAI link connects the BCM2708 I²S controller to the `ma2304xx` codec at address `0x20` on I²C bus 1, in I²S format with inverted bit clock and frame sync. For every stream it sets the I²S bit-clock ratio to twice the sample width. The driver requests the GPIOs of the HAT: enable, mute, mode-select and error lines for two amplifiers, plus the enable line of the MP3428A boost converter. When the card starts, it sets the mode-select lines for the PBTL or four-channel modes, then enables and unmutes the first amplifier.

## The device-tree overlay

The overlay enables the I²S controller, adds the amplifier on `i2c1` at address `0x20` (mute on GPIO 22, enable on GPIO 5) and points the `sound` node at the `merus,merus-amp-max` machine driver. It has four parameters that select how the amplifier channels are used:

| Parameter       | Mode                                          |
|-----------------|-----------------------------------------------|
| `2ch-btl`       | two channels, bridge-tied load (the default)  |
| `2ch-pbtl`      | two channels, parallel bridge-tied load       |
| `4ch-btl`       | four channels, bridge-tied load               |
| `4ch-biamp-btl` | four channels, bridge-tied load, bi-amplified |

Each parameter sets the matching `merus-amp-max,<mode>` property on the sound node, for example `dtoverlay=merus-amp-max,2ch-pbtl` in `config.txt`. In this version, the code in the machine driver that reads those properties is commented out, so the driver always runs in the default two-channel BTL mode with only the first amplifier enabled.

## Building and installing

The makefile patches a Raspberry Pi kernel source tree in `/home/$(USER)/linux`. It copies the drivers and the overlay into the tree, appends the `SND_SOC_MA2304XX` and `SND_BCM2708_SOC_MERUS_AMP_MAX` Kconfig and Makefile entries, adds `merus-amp-max.dtbo` to the overlay Makefile and enables both drivers as modules in `.config`. Set `KERNEL` at the top of the makefile to your kernel source version (it ships with `5.15.28-v7l+`, and the `-v7l+` suffix stays for a Raspberry Pi 4).

- `make all` builds natively on a Raspberry Pi 4: it configures `bcm2711_defconfig`, builds the kernel image, modules and device trees, installs them into `/lib/modules` and `/boot`, and reboots.
- `make crossall` (also the default target) cross-compiles on a Linux host with `arm-linux-gnueabihf-` and installs the result onto a Raspberry Pi SD card mounted at `/media/$(USER)/rootfs` and `/media/$(USER)/boot`.
- `make patch` only patches the kernel tree.
- `make install_pi` and `make clean_pi` copy the two modules and the overlay to, or remove them from, a Raspberry Pi over SSH (`REMOTE_RPI`, `pi@raspberrypi.local` by default).

Several targets run `sudo` and delete existing files in the kernel tree, `/boot` or the SD card, so read the makefile before you run it.

## License

The codec driver is GPL-2.0-or-later and the machine driver is GPL-2.0, as stated in their SPDX headers. The full GPL-2.0 text is in [LICENSE](LICENSE).

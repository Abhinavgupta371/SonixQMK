# Redragon K551 Mitra

104-key ANSI RGB mechanical keyboard based on the SN32F248B MCU.

* Keyboard Maintainer: Abhinav Gupta
* Hardware Supported: Redragon K551 Mitra RGB (SN32F248B variant)
* Features: Native RGB Matrix effects, SignalRGB, deferred EEPROM saving and hardware lighting ownership switching.

## Build firmware

    qmk compile -kb redragon/k551 -km default -e SIGNALRGB_SUPPORT_ENABLE=yes -e LTO_ENABLE=yes -e VIA_ENABLE=no

## Bootloader

Press Fn+Esc to enter the bootloader and flash using Sonix Flasher.

Based on the original SonixQMK Redragon K556 target.

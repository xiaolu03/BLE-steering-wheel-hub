# BLE Steering Wheel Hub

BLE steering wheel hub for an OpenFFB direct-drive base, built around an nRF52840 SuperMini / Nice!Nano V2 compatible module.

This project focuses on the wheel-side electronics and firmware: a battery-powered BLE HID gamepad, a dual-board input architecture, shift-register expansion for the right-side button cluster, battery monitoring, and low-power management. The repository also includes the current manufacturing package for the PCB and the latest enclosure export used for mechanical validation.

## Project Summary

- `MCU`: nRF52840 SuperMini, using the Nice!Nano-compatible PlatformIO support package
- `Wireless protocol`: BLE HID Gamepad
- `Power`: single-cell 3.7 V / 4.2 V Li-ion or LiPo battery
- `Architecture`: dual-board wheel hub
- `Left board`: MCU + direct GPIO inputs
- `Right board`: two cascaded 74HC165 shift registers returning button states over SPI

## Current Status

The repository is in a usable prototype state:

- BLE gamepad firmware builds and uploads from PlatformIO
- battery voltage is sampled and reported through the BLE Battery Service
- left-side direct buttons, left rotary encoder, right-side front buttons, and both paddles are integrated
- right-side 7-way rotary encoder is exposed as pulse buttons
- system idle timeout and System OFF wake-up are implemented

The current daily-use firmware intentionally masks the 7-way directional and center-push inputs while keeping rotary behavior enabled. That choice reflects the present hardware validation state and is left explicit in firmware rather than hidden in documentation.

## Repository Layout

```text
.
+-- hardware/
|   +-- README.md
|   `-- release-2026-04-20/
+-- mechanical/
|   +-- README.md
|   `-- release-2026-04-20/
+-- src/
+-- include/
+-- lib/
+-- test/
+-- platformio.ini
`-- README.md
```

## Firmware Highlights

- direct GPIO scan for the left-side buttons and paddle
- SPI scan of dual 74HC165 devices for the right-side inputs
- pulse-button abstraction for both rotary encoders
- BLE HID gamepad report packing for 24 logical buttons
- BLE UART debug channel for field validation
- battery sampling via ADC on `P0.31` through a `1M + 1M` divider
- inactivity timeout with BLE shutdown and System OFF entry
- multi-pin wake-up from the left-side direct inputs

## Build Targets

`platformio.ini` provides three environments:

- `hub`: daily-use firmware
- `hub_debug`: same firmware with more verbose debug behavior
- `hwtest`: hardware validation firmware for bring-up

Typical commands:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& "$pio" run -e hub
& "$pio" run -e hub -t upload --upload-port COM6
```

## Hardware Package

The current hardware release contains:

- schematic PDF
- BOM spreadsheet
- Gerber and drill outputs for fabrication

These files are stored under [hardware/README.md](hardware/README.md) and versioned by release date to keep manufacturing outputs reproducible.

## Mechanical Package

The current mechanical release contains the latest wheel-side shell export in `3mf` format for fit checking and printing workflow handoff.

See [mechanical/README.md](mechanical/README.md) for the package structure.

## Technical Notes

- NFC pins `P0.09` and `P0.10` are configured for GPIO use through `CONFIG_NFCT_PINS_AS_GPIOS`
- TinyUSB and Bluefruit initialization order is handled in firmware setup
- the shift-register read path latches inputs through `PL` before SPI transfer
- battery percentage is currently derived from a simple voltage-based mapping and should be treated as an estimate, not a fuel gauge

## Roadmap

Planned next steps are straightforward and hardware-driven:

- correct the known PCB footprint/package mistakes in the next board revision
- complete and validate the wireless charging path
- add addressable LED support
- add OLED display support
- revisit the 7-way directional input path after the next hardware revision

## Development Approach

This repository is intentionally documented as an engineering project rather than a marketing artifact. The goal is to show the real integration work involved in taking a custom steering wheel hub from bring-up to a stable daily-use prototype: embedded firmware, power behavior, manufacturable PCB output, and enclosure iteration.

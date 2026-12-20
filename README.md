# OpenBlink Demo M5

[![English](https://img.shields.io/badge/language-English-blue.svg)](README.md)
[![中文](https://img.shields.io/badge/language-中文-red.svg)](README.zh-CN.md)
[![日本語](https://img.shields.io/badge/language-日本語-green.svg)](README.ja.md)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/OpenBlink/openblink-demo-m5)

## What is OpenBlink

**_OpenBlink_** is an open source project forked from **_ViXion Blink_**.

- Ruby, a highly productive lightweight language, can be used to develop embedded devices.
- Program rewriting and debugging console are completely wireless. (BluetoothLE)
- Rewriting time is less than 0.1 second and does not involve a microprocessor restart. (We call it "Blink".)

## Build and flash

Use ESP-IDF 5.5 or newer through `idf.py` or the ESP-IDF VS Code extension. CI uses ESP-IDF 5.5.7. PlatformIO was removed; clean builds for both boards were not verified with it.

Use Component Manager **3.1.3** for the development Git overrides in `src/idf_component.yml`. If using ESP-IDF 5.5, use a separate SDK installation: its requirements pin Component Manager 2.x. In the activated ESP-IDF environment, replace `idf-component-manager~=2.2` with `idf-component-manager==3.1.3` in `$IDF_PATH/tools/requirements/requirements.core.txt`, then run:

```sh
export IDF_PYTHON_CHECK_CONSTRAINTS=no
python -m pip install idf-component-manager==3.1.3
```

Build host `mrbc` from the [mruby 4.1.1 release archive](https://github.com/mruby/mruby/releases/download/4.1.1/mruby-4.1.1.tar.gz) with `rake`. Add its `bin` directory to `PATH` and check that `mrbc --version` reports `RITE0400`. The build generates all embedded Ruby bytecode.

```sh
git clone https://github.com/OpenBlink/openblink-demo-m5.git
cd openblink-demo-m5
idf.py set-target esp32s3  # M5 StampS3; use esp32 for M5 ATOM
idf.py build
idf.py -p PORT flash monitor
```

Do not erase flash when upgrading or rolling back. New downloads go to NVS keys `openblink/slot1_v4` and `openblink/slot2_v4`. The old `openblink/slot2` is read-only and is only consulted if the new slot 2 is absent and no factory reset was recorded. RITE0300, corrupt data, and read errors fall back to factory programs without erasing stored data. `Blink.factory_reset!` clears only the new slots, disables legacy fallback, and reboots. `R` only reboots. The legacy NVS partition is unchanged; 15 KiB is the per-transfer limit, not a guarantee that two maximum-size downloads fit in NVS.

Use trusted **RITE0400** bytecode only. These development pins precede the upstream [CVE-2026-86547 fix](https://www.cve.org/CVERecord?id=CVE-2026-86547); do not use this firmware with untrusted bytecode or peers. The Registry release is on hold.

## Documentation

For more detailed documentation, please check the [doc directory](./doc)
For AI-powered comprehensive documentation that helps you understand the codebase, visit [DeepWiki](https://deepwiki.com/OpenBlink/openblink-demo-m5).

## mruby/c LED Control API

OpenBlink provides a simple API for controlling the onboard RGB LED through mruby/c.

### Available Classes and Methods

#### LED Class

- `LED.set([r, g, b])` - Sets the RGB LED color. Each value should be between 0-255.

### Example: LED Blinking Code

Here's a simple example that makes the LED blink in different colors:

```ruby
# RGB LED Blinking Example
while true do
  # Red
  LED.set([255, 0, 0])
  sleep 1

  # Green
  LED.set([0, 255, 0])
  sleep 1

  # Blue
  LED.set([0, 0, 255])
  sleep 1

end
```

This example demonstrates:

- Setting RGB LED colors using the `LED.set` method
- Using arrays to specify RGB values

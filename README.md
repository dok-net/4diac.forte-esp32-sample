# Eclipse 4diac FORTE on Zephyr RTOS

This is an example project that builds without modification for wired Ethernet, Wi-Fi, and ARM Cortex-M7 boards running Zephyr RTOS, including Wireless-Tag WT32-ETH01, Espressif ESP32-Ethernet-Kit, Espressif ESP32-C3-DevKitM-1, Waveshare ESP32-P4-ETH, and PJRC Teensy 4.1.

Setup Zephyr (release 4.5 or later) according to the [Zephyr Getting Started Guide](https://zephyrproject.org).

Next, clone the example project (with submodules) such that you have a standard directory layout for Zephyr applications like this:

```text
zephyrproject/
    zephyr/
    4diac.forte-esp32-sample/    <- this sample application
```

Next, run inside `zephyrproject/`:

```sh
west update
```

The latest 4diac FORTE requires C++20 support available in **Zephyr SDK 1.0.1** or later.

## HW modification (WT32-ETH01)

The WT32-ETH01, at least until version 1.4, doesn't reset the PHY. This can result in a hanging PHY on occasion, which cannot be remedied by a reset of the ESP32, but only by a full power cycle. The verified fix proposed here utilizes the 50 MHz oscillator-enable toggling performed by the standard driver implementation to drive the PHY reset line as well. This makes sure that resetting the Ethernet library completely initializes the PHY.

In order to support full HW reset of the PHY, amend the WT32-ETH01 hardware according to the following steps:

Connect `IO16_OSC_EN` (`EN` of `OSC50MHZ`) to `nRST` of the LAN8720A PHY:
- Completely remove `R43`
- Solder a lead from either pad connected to the trace between `C18` and `R43` to either pad at the trace between `R50` and `OSC50MHZ` `EN`

## Building the firmware image

Run the following commands from inside `zephyrproject/` (note that `-DBOARD_ROOT=.` only needs to be passed for out-of-tree boards `wt32_eth01` and `esp32_p4_eth`):

* **WT32-ETH01:**
  ```sh
  west build -p always -b wt32_eth01/esp32/procpu -d build-wt32-eth01 --sysbuild -s 4diac.forte-esp32-sample -- -DBOARD_ROOT=.
  ```
* **ESP32-Ethernet-Kit:**
  ```sh
  west build -p always -b esp32_ethernet_kit/esp32/procpu -d build-esp32-ethkit --sysbuild -s 4diac.forte-esp32-sample
  ```
* **ESP32-C3-DevKitM-1:**
  ```sh
  west build -p always -b esp32c3_devkitm -d build-esp32c3 --sysbuild -s 4diac.forte-esp32-sample
  ```
* **Waveshare ESP32-P4-ETH:**
  ```sh
  west build -p always -b esp32_p4_eth/esp32p4/hpcore -d build-esp32p4 --sysbuild -s 4diac.forte-esp32-sample -- -DBOARD_ROOT=.
  ```
* **Teensy 4.1:**
  ```sh
  west build -p always -b teensy41 -d build-teensy41 -s 4diac.forte-esp32-sample
  ```

For fast incremental rebuilds after configuration or source edits:

```sh
west build -d <build-dir>
```

## Automatic `ZephyrIO` Function Block Generation (`.fbt` & C++)

During the build, FORTE's Zephyr module (`modules/zephyr/scripts/generate_zephyr_io.py`) automatically inspects the target board's compiled devicetree (`edt.pickle`) and generates:
1. **Board-specific C++ I/O descriptors (`forte_zephyr_io_gen.inc`)** compiled into `eclipse4diac::io::zephyr::ZephyrIO`. Any pin left unassigned (`""`) in `.fboot` or 4diac IDE is skipped at runtime, and periodic ADC polling suspends automatically when no analog channels are assigned.
2. **A matching IEC 61499 Function Block Type (`4diac.forte-esp32-sample/Type Library/ZephyrIO_<BOARD>.fbt`)** written directly into `4diac.forte-esp32-sample/Type Library/` alongside `ZephyrWDT.fbt` (unless overridden via `-DFORTE_ZEPHYR_IO_FB_NAME`).

Refresh (`F5`) `4diac.forte-esp32-sample/Type Library/` in 4diac IDE to pick up the generated `ZephyrIO_<BOARD>.fbt` for your target board, wire your I/O channels in `IO_CONFIG_RES`, and either deploy live over TCP port `61499` or export `forte.fboot` into `4diac.forte-esp32-sample/lfs_root/forte.fboot`.

## Flashing Firmware & LittleFS Boot Image

If `4diac.forte-esp32-sample/lfs_root/` exists (and either `mklittlefs` or Python's `littlefs-python` package is installed), the build automatically packs `4diac.forte-esp32-sample/lfs_root/` into `littlefs.bin`. Use the cross-board flash script (accepts `<build-dir>` or `-d <build-dir>`, auto-detects the serial port, and passes `--no-rebuild` by default; pass `--rebuild` to rebuild first):

* **Espressif targets (flashes MCUboot, signed app, and `littlefs.bin`):**
  ```sh
  python 4diac.forte-esp32-sample/scripts/flash.py build-wt32-eth01 -p <PORT>
  ```
* **Teensy 4.1 (triggers 1200-baud HalfKay bootloader entry automatically and flashes merged `zephyr_with_lfs.hex`):**
  ```sh
  python 4diac.forte-esp32-sample/scripts/flash.py build-teensy41
  ```

Pass `-p <PORT>` to override auto-detection when multiple candidate serial ports are connected, or `--no-lfs` to skip flashing LittleFS.

## Serial Console Monitor

Use the cross-board monitor script to open the UART console (accepts `<build-dir>` or `-d <build-dir>`, auto-detects the build directory and serial port, resets the target on connect so boot logs are captured from the very beginning unless `--no-reset` is passed, and supports `Ctrl+R` to reset / `Ctrl+C` to exit):

```sh
python 4diac.forte-esp32-sample/scripts/monitor.py build-wt32-eth01 -p <PORT>
```

## Wi-Fi Configuration (`esp32c3_devkitm`)

On `esp32c3_devkitm`, open the serial console monitor and press **Enter** to bring up the `uart:~$` shell prompt. Wi-Fi credentials are stored persistently in NVS and configured once via the Zephyr serial shell:

```sh
wifi scan
wifi cred add -k 1 -s "<SSID>" -p "<PASSPHRASE>"
wifi cred auto_connect
wifi status
```

Key management (`-k`) values:
- `0` — Open (no passphrase)
- `1` — WPA2-PSK (most common)
- `2` — WPA2-PSK-SHA256
- `3` — WPA3-SAE

To list or remove stored credentials later:

```sh
wifi cred list
wifi cred delete "<SSID>"
```

## 4diac IDE Download

To download a 4diac IDE that matches the development branch of FORTE, you can find nightly development builds at:

`https://eclipse.dev/4diac/`

It is easiest to use if you download the full application archive and run the contained executable.

## Fail-Safe I/O, Watchdog, QDEC & Multi-App Pin Sharing
- **`ZephyrSafeIO_<BOARD>` & `Watchdog` (`modules/wdt`):** Per-output ISR-safe fail-safe states (`SAFE_CFG`) enforced on `eclipse4diac::io::Watchdog` expiry, with `WDT_DEV_MODE` and `SWAP_TIMEOUT` across `DEV_MGR` redeploys.
- **QDEC & Multi-App Pin Sharing:** Exposes `qdec0` (`DINT`), runtime `pinctrl` switching, and `STATUS = "Pin conflict: <PortA> vs <OwnerFB>.<PortB>, ..."`.

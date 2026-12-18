# AI Agent & Developer Hand-Off Guide

## 1. Repository Layout & Remotes
- **Workspace Root:** `E:\Repositories\zephyrproject` (Zephyr `v4.5.0-dev` workspace).
- **Sample App Repo:** `4diac.forte-esp32-sample/` (keep folder name on disk to preserve `build-*` CMake caches and `ccache` hits) -> remote `origin`: `https://github.com`.
- **FORTE Submodule:** `4diac.forte-esp32-sample/lib/org.eclipse.4diac.forte/` -> fork remote `dok-net`: `https://github.com`, upstream remote `origin`: `https://github.com`.
- **Git Identity (Eclipse ECA):** Always commit/amend/cherry-pick in `org.eclipse.4diac.forte` as `Dirk O. Kaar <dok@dok-net.net>` with `Signed-off-by: Dirk O. Kaar <dok@dok-net.net>`.

## 2. Shell & Tooling Conventions
- **Windows `cmd.exe`:** Always provide single-line `python -c "..."` commands. Never emit raw `<` or `>` inside double-quoted `cmd.exe` strings (use `chr(60)` / `chr(62)`). Never open the same file for `'w'` in an outer call while reading it inside an argument list.
- **Build Commands (`--sysbuild`):**
  - `wt32_eth01`: `west build -b wt32_eth01/esp32/procpu -d build-wt32-eth01 --sysbuild -s 4diac.forte-esp32-sample -- -DBOARD_ROOT=.`
  - `esp32c3_devkitm`: `west build -b esp32c3_devkitm -d build-esp32c3 --sysbuild -s 4diac.forte-esp32-sample`
  - `esp32_ethernet_kit`: `west build -b esp32_ethernet_kit/esp32/procpu -d build-esp32-eth-kit --sysbuild -s 4diac.forte-esp32-sample`
  - `esp32_p4_eth`: `west build -b esp32_p4_eth/esp32p4/hpcore -d build-esp32p4 --sysbuild -s 4diac.forte-esp32-sample`
  - `teensy41`: `west build -b teensy41 -d build-teensy41 --sysbuild -s 4diac.forte-esp32-sample`

## 3. Architecture & Hardware Invariants
- **Watchdog Swap Supervisor (`modules/wdt` & `core/arch/*/wdt_backend.cpp`):** Once armed (`QI=TRUE`), deleting/stopping the last active `Watchdog` FB arms an internal supervisor channel for `SWAP_TIMEOUT` (default `5000 ms`) that forces `SafeIOHandle::forceAllSafe()` and cold-reboots on expiry unless `WDT_DEV_MODE := TRUE` is set on `ZephyrIO_<BOARD>`.
- **ESP32-C3 RAM Budget (`boards/esp32c3_devkitm.conf`):** 400 KB SRAM total, no PSRAM. Keep `CONFIG_HEAP_MEM_POOL_SIZE=65536` (64 KB kernel heap, ~9 KB headroom above Zephyr's 56384 B subsystem minimum for dynamic `CZephyrThread` stacks), leaving `133 kB` for C++ `libc` heap alongside `CMonitoringHandler::reserve()`.
- **Physical Smoke-Test Buttons (`sw0`):**
  - `wt32_eth01`: `GPIO0` (`IO0` -> ESP-Prog `BOOT` button).
  - `esp32_ethernet_kit`: `GPIO0` (`IO0` -> ESP-Prog `BOOT` button).
  - `esp32c3_devkitm`: `GPIO9` (onboard `BOOT` button; use right-hand CH340 USB-C port).
  - `esp32_p4_eth`: `GPIO35` (`&gpio1 3`, onboard `BOOT` button).
  - `teensy41`: Pin 2 (`&gpio4 4`, jumper to GND; do not press center `PROG` button).
- **Hardware QDEC (`qdec0`):** Enabled via `CONFIG_SENSOR=y` + `&pcnt` on `wt32_eth01` (`GPIO4`/`14`), `esp32_ethernet_kit` (`GPIO4`/`14`), and `esp32_p4_eth` (`GPIO4`/`5`).

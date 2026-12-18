# Session Checkpoint & Hand-Off (`STATUS.md`)

**Last Updated:** 2026-12-18 17:02 CET

## 1. Active Git State (`lib/org.eclipse.4diac.forte`)
- **Checked Out:** `zephyr_port_w_memeff` (stacks `zephyr-pr1` -> `zephyr-ci` -> `zephyr-pr2` + all 4 `perf/*` commits)
- **Recent Commits:**
```text
dd9a58677 (HEAD -> zephyr_port_w_memeff, dok-net/zephyr_port_w_memeff) system: Reuse RESP buffer and shrink RQST buffer in DEV_MGR
038e7a79c core: Store interned StringIds in sorted vector to save heap
b0a48b666 core: Pre-reserve watch response buffer to avoid heap fragmentation
a269df7c2 system: Wrap monitor response in place to avoid duplicate heap allocation
cff5a3a47 (dok-net/zephyr-pr2, zephyr-pr2) core & modules/wdt: Generalize SafeIOHandle and multi-channel Watchdog across platforms
cab894620 (dok-net/zephyr-ci, zephyr-ci) buildsupport/zephyr: Add Zephyr build harness and nightly CI check
4c6bea015 (dok-net/zephyr-pr1, zephyr-pr1) core/arch/zephyr & modules/zephyr: Restore Zephyr RTOS port and devicetree I/O
4a8d9a9fc (origin/develop, develop) Test joins across a thread restart
```
- **Upstream PRs (`eclipse-4diac/4diac.forte` -> `develop`):**
  1. **PR `#1274`** (`dok-net:zephyr-pr1`): `core/arch/zephyr` & `modules/zephyr` (FORTE 3.0 `include/` + `src/`, restart-safe `CZephyrThread`, weak `__atomic_*_1` fallbacks, devicetree GPIO/ADC/PWM/LEDStrip/QDEC + `.gitignore`).
  2. **PR `#1278`** (`dok-net:zephyr-ci`): `buildsupport/zephyr` & CI (`qemu_cortex_m3` build harness + nightly/path-filtered CI check).
  3. **PR `#1275`** (`dok-net:zephyr-pr2`): `core` & `modules/wdt` (generalized `SafeIOHandle` + cross-platform multi-channel `Watchdog` FB for Zephyr, POSIX, Win32).
  4. **PR `#1263`** (`dok-net:perf/commandparser-inplace-monitor-response`): In-place monitor response wrapping in `CommandParser`.
  5. **PR `#1279`** (`dok-net:perf/monitoring-reserve-watch-response`): `CMonitoringHandler::estimateResponseSize()` + `paResponse.reserve(...)`.
  6. **PR `#1280`** (`dok-net:perf/stringid-flat-storage`): Sorted `std::vector<std::string_view>` + monotonic arena in `core/src/stringid.cpp` (~25–30 KB heap saved).
  7. **PR `#1281`** (`dok-net:perf/devmgr-shrink-rqst-buffer`): Reuses `RESP()` buffer across `executeMGMCommand()` and resets `RQST()` after `sendResponse()`.

## 2. Sample Repo State (`4diac.forte-esp32-sample` / `dok-net/4diac.forte-zephyr-sample`)
- Verified building, flashing, and running deployments on ESP32-C3 (`esp32c3_devkitm`, `build-esp32c3`).
- `src/main.cpp`: Fail-safe `k_sys_fatal_error_handler` calling `forte::io::SafeIOHandle::forceAllSafe()`, `LOG_PANIC()`, and `sys_reboot(SYS_REBOOT_COLD)`.
- `prj.conf`: `CONFIG_NET_CONNECTION_MANAGER=n` and `CONFIG_REBOOT=y`.

## 3. Companion 4diac IDE PR (`eclipse-4diac/4diac-ide` -> `develop`)
- **PR `#3334`** (`dok-net:io-watchdog-and-zephyr-cleanup`): Adds `data/typelibrary/io-3.0.0/typelib/Watchdog.fbt` (`eclipse4diac::io::Watchdog`) and removes superseded static `data/typelibrary/io-3.0.0/typelib/zephyr/{Esp32EthernetKitIO,ZephyrIO}.fbt`.

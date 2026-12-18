# Session Checkpoint & Hand-Off (`STATUS.md`)

**Last Updated:** 2026-12-18 13:18 CET

## 1. Active Git State (`lib/org.eclipse.4diac.forte`)
- **Checked Out:** `zephyr_port_w_memeff` (stacks `zephyr-pr2` + all 4 `perf/*` commits)
- **Recent Commits:**
```text
2f0a4dcca (HEAD -> zephyr_port_w_memeff, dok-net/zephyr_port_w_memeff) system: Reuse RESP buffer and shrink RQST buffer in DEV_MGR
13022b93b core: Store interned StringIds in sorted vector to save heap
f7053db14 core: Pre-reserve watch response buffer to avoid heap fragmentation
e5592faf2 system: Wrap monitor response in place to avoid duplicate heap allocation
b0b12b3ee (dok-net/zephyr-pr2, zephyr-pr2) core & modules/wdt: Generalize SafeIOHandle and multi-channel Watchdog across platforms
3498bf45a (dok-net/zephyr-pr1, zephyr-pr1) core/arch/zephyr & modules/zephyr: Restore Zephyr RTOS port and add devicetree hardware I/O
```
- **Branch Stack (all pushed to `dok-net`):**
  1. `zephyr-pr1` (`3498bf45a`, upstream PR `#1274`): Zephyr RTOS port + devicetree hardware I/O + `buildsupport/zephyr/` CI harness (`cpp-linter` passed).
  2. `zephyr-pr2` (`b0b12b3ee`, upstream PR `#1275`): Generalized `SafeIOHandle` + multi-channel `Watchdog` (`cpp-linter` passed).
  3. `perf/commandparser-inplace-monitor-response` (`8c82324e9`, upstream PR `#1263`): In-place monitor response wrapping.
  4. `perf/monitoring-reserve-watch-response` (based on `develop`): `CMonitoringHandler::estimateResponseSize()` + `paResponse.reserve()` (`72` B/port).
  5. `perf/stringid-flat-storage` (based on `develop`): Sorted `std::vector<std::string_view>` in `core/src/stringid.cpp` (~25–30 KB heap saved on 32-bit MCUs).
  6. `perf/devmgr-shrink-rqst-buffer` (based on `develop`): Reuses `RESP()` buffer across `executeMGMCommand` and resets `RQST()` after sending.
  7. `zephyr_port_w_memeff`: Stacks `zephyr-pr2` + all 4 `perf/*` commits.

## 2. Sample Repo State (`4diac.forte-esp32-sample` / `dok-net/4diac.forte-zephyr-sample`)
- `src/main.cpp`: Fail-safe `k_sys_fatal_error_handler` calling `forte::io::SafeIOHandle::forceAllSafe()`, `LOG_PANIC()`, and `sys_reboot(SYS_REBOOT_COLD)`; `#if defined(CONFIG_NET_DHCPV4)` guards; `k_work` + `k_thread_join` cleanup; cyclic Wi-Fi auto-reconnect.
- `prj.conf`: `CONFIG_NET_CONNECTION_MANAGER=n` (~5.5 KB static RAM saved) and `CONFIG_REBOOT=y`.
- `boards/*.overlay` & `*.conf`: `sw0`, `qdec0` (`&pcnt` + `CONFIG_SENSOR=y`), and `CONFIG_HEAP_MEM_POOL_SIZE=65536` (`~133 kB` `libc` heap) on ESP32-C3.

## 3. Next Planned Steps
1. Review `zephyr-pr1` vs `zephyr-pr2` file split so `PR1` (`#1274`) is 100% feature-complete for Zephyr (including `core/arch/zephyr/README.md` with `k_sys_fatal_error_handler`).
2. Incorporate new maintainer review comments on `#1274` and `#1275`.
3. Open clean upstream PRs for `perf/monitoring-reserve-watch-response`, `perf/stringid-flat-storage`, and `perf/devmgr-shrink-rqst-buffer` once ready.

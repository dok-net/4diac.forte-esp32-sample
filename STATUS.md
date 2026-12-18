# Session Checkpoint & Hand-Off (`STATUS.md`)

**Last Updated:** 2026-12-18 11:58 CET

## 1. Active Git State (`lib/org.eclipse.4diac.forte`)
- **Checked Out:** `zephyr_port_w_memeff` (stacks `zephyr-pr2` + all three `perf/*` commits)
- **Recent Commits:**
```text
19b241de6 (HEAD -> zephyr_port_w_memeff) core: Store interned StringIds in sorted vector to save heap
a33a764aa core: Pre-reserve watch response buffer to avoid heap fragmentation
ced98e2cd system: Wrap monitor response in place to avoid duplicate heap allocation
b0b12b3ee (dok-net/zephyr-pr2, zephyr-pr2) core & modules/wdt: Generalize SafeIOHandle and multi-channel Watchdog across platforms
3498bf45a (dok-net/zephyr-pr1, zephyr-pr1) core/arch/zephyr & modules/zephyr: Restore Zephyr RTOS port and add devicetree hardware I/O
9f5a9163d (dok-net/develop, dok-net/HEAD) Exclude paused time from EtherCAT loss duration and qualify incomplete-domain log
```
- **Branch Stack:**
  1. `zephyr-pr1` (`3498bf45a`, upstream PR `#1274`): Pushed to `dok-net`. `cpp-linter` passed.
  2. `zephyr-pr2` (`b0b12b3ee`, upstream PR `#1275`): Pushed to `dok-net`. `cpp-linter` passed.
  3. `perf/commandparser-inplace-monitor-response` (upstream PR `#1263`): In-place monitor response wrapping.
  4. `perf/monitoring-reserve-watch-response` (rebased onto `develop`): `CMonitoringHandler::estimateResponseSize()` + `paResponse.reserve()` (`72` B/port). Pushed to `dok-net` (PR not yet opened).
  5. `perf/stringid-flat-storage` (based on `develop`): Replaced `std::unordered_set<std::string_view>` with sorted `std::vector<std::string_view>` in `core/src/stringid.cpp` (~25–30 KB heap saved on 32-bit MCUs). Pushed to `dok-net` (PR not yet opened).
  6. `zephyr_port_w_memeff`: Stacks `zephyr-pr2` + all three `perf/*` commits. Pushed to `dok-net`.

## 2. Verified Hardware Status
- **`esp32c3_devkitm`:** Flashed, booted, watched `WatchdogApp`, disconnected, deployed `BlinkIOApp` with all watches enabled, and redeployed twice in a row with zero OOM crashes (`BOOT` button `GPIO9` verified).
- **`wt32_eth01`:** Clean build with `node.props` QDEC fix.

## 3. Sample Repo Local Changes (`4diac.forte-esp32-sample`)
- `prj.conf`: Disabled unused `CONFIG_NET_CONNECTION_MANAGER=n` (~5.5 KB static RAM saved).
- `src/main.cpp`: `#if defined(CONFIG_NET_DHCPV4)` guards, `k_work` + `k_thread_join` cleanup, cyclic Wi-Fi auto-reconnect.
- `boards/*.overlay` & `*.conf`: `sw0`, `qdec0` (`&pcnt` + `CONFIG_SENSOR=y`), and `CONFIG_HEAP_MEM_POOL_SIZE=65536` (`~133 kB` `libc` heap) on ESP32-C3.

## 4. Next Memory Optimization Targets in FORTE
- Inspect `CDataWatchEntry` (`core/src/monitoring.h`/`.cpp`), `CIEC_STRING` allocations, and `DEV_MGR` / `CIPComLayer` buffers to reclaim further RAM for larger PLC applications.

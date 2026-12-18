#include <zephyr/kernel.h>
#include <zephyr/linker/sections.h>

#include <zephyr/net/net_if.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/net/net_core.h>
#include <zephyr/net/net_context.h>
#include <zephyr/net/net_mgmt.h>
#if defined(CONFIG_WIFI_CREDENTIALS)
#include <zephyr/net/wifi_mgmt.h>
#endif
#include <zephyr/fs/fs.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/reboot.h>

#include <stdlib.h>

#include "forte/forteinstance.h"
#include "forte/arch/forte_architecture.h"
#include "forte/io/mapper/safe_io_handle.h"

LOG_MODULE_REGISTER(forte, LOG_LEVEL_DBG);

#ifndef K_FP_REGS
#define K_FP_REGS 0
#endif // K_FP_REGS

#if defined(CONFIG_NET_DHCPV4)
#define DHCP_OPTION_NTP (42)

static uint8_t ntp_server[4U];
static struct net_mgmt_event_callback mgmt_cb;
static struct net_dhcpv4_option_callback dhcp_cb;

static void start_dhcpv4_client(struct net_if *iface, void *user_data)
{
	ARG_UNUSED(user_data);

	LOG_INF("Start on %s: index=%d", net_if_get_device(iface)->name,
		net_if_get_by_iface(iface));
	net_dhcpv4_start(iface);
}
#endif

static forte::C4diacFORTEInstance g4diacForteInstance;

struct forte_thread_ctx {
	struct k_thread thread;
	struct k_work cleanup_work;
	k_thread_stack_t *stack;
};

static void forte_cleanup_work(struct k_work *work)
{
	auto *ctx = CONTAINER_OF(work, struct forte_thread_ctx, cleanup_work);
	k_thread_join(&ctx->thread, K_FOREVER);
	k_thread_stack_free(ctx->stack);
	k_free(ctx);
}

void forte_fn(void *arg1, void *arg2, void *arg3)
{
	auto *ctx = static_cast<struct forte_thread_ctx *>(arg1);
	ARG_UNUSED(arg2);
	ARG_UNUSED(arg3);

	LOG_INF("Starting Eclipse 4diac FORTE Runtime...");

	char progName[] = "forte";
	char *argv[] = { progName };
	if (auto result = forte::arch::CForteArchitecture::initialize(ARRAY_SIZE(argv), argv); result != 0) {
		LOG_ERR("Failed to initialize FORTE architecture: %d", result);
		return;
	}

	// Start FORTE immediately (loads /lfs1/forte.fboot if present and binds 0.0.0.0:61499)
	if (!g4diacForteInstance.startupNewDevice("0.0.0.0:61499")) {
		LOG_ERR("Failed to start FORTE instance");
		forte::arch::CForteArchitecture::deinitialize();
		return;
	}

	LOG_INF("FORTE is running on port 61499. Ready for 4diac IDE connection.");
	g4diacForteInstance.awaitDeviceShutdown();

	forte::arch::CForteArchitecture::deinitialize();
	if (ctx != nullptr) {
		k_work_submit(&ctx->cleanup_work);
	}
}

static bool start_forte_thread(void)
{
	const size_t stackSize = 4096;
	k_thread_stack_t *stack = k_thread_stack_alloc(stackSize, 0);
	if (stack == nullptr) {
		LOG_ERR("Failed to allocate FORTE thread stack (%zu bytes)", stackSize);
		return false;
	}
	auto *ctx = static_cast<struct forte_thread_ctx *>(k_malloc(sizeof(struct forte_thread_ctx)));
	if (ctx == nullptr) {
		LOG_ERR("Failed to allocate FORTE thread context");
		k_thread_stack_free(stack);
		return false;
	}
	ctx->stack = stack;
	k_work_init(&ctx->cleanup_work, forte_cleanup_work);
	k_thread_create(&ctx->thread, stack, stackSize, forte_fn, ctx, nullptr, nullptr, 10, K_FP_REGS, K_NO_WAIT);
	return true;
}

#if defined(CONFIG_NET_DHCPV4)
static void handler(struct net_mgmt_event_callback *cb,
	uint64_t mgmt_event,
	struct net_if *iface)
{
	ARG_UNUSED(cb);
	int i = 0;

	if (mgmt_event != NET_EVENT_IPV4_ADDR_ADD) {
		return;
	}

	for (i = 0; i < NET_IF_MAX_IPV4_ADDR; i++) {
		char buf[NET_IPV4_ADDR_LEN];

		if (iface->config.ip.ipv4->unicast[i].ipv4.addr_type !=
			NET_ADDR_DHCP) {
			continue;
		}

		LOG_INF("  Address[%d]: %s", net_if_get_by_iface(iface),
			net_addr_ntop(AF_INET,
			&iface->config.ip.ipv4->unicast[i].ipv4.address.in_addr,
			buf, sizeof(buf)));
		LOG_INF("  Subnet[%d]: %s", net_if_get_by_iface(iface),
			net_addr_ntop(AF_INET,
			&iface->config.ip.ipv4->unicast[i].netmask,
			buf, sizeof(buf)));
		LOG_INF("  Router[%d]: %s", net_if_get_by_iface(iface),
			net_addr_ntop(AF_INET,
			&iface->config.ip.ipv4->gw,
			buf, sizeof(buf)));
		LOG_INF("Lease time[%d]: %u seconds", net_if_get_by_iface(iface),
			iface->config.dhcpv4.lease_time);
	}
}

static void option_handler(struct net_dhcpv4_option_callback *cb,
			size_t length,
			enum net_dhcpv4_msg_type msg_type,
			struct net_if *iface)
{
	ARG_UNUSED(length);
	ARG_UNUSED(msg_type);
	ARG_UNUSED(iface);
	char buf[NET_IPV4_ADDR_LEN];

	LOG_INF("DHCP Option %d: %s", cb->option,
		net_addr_ntop(AF_INET, cb->data, buf, sizeof(buf)));
}

#endif

#if defined(CONFIG_WIFI_CREDENTIALS)
static struct k_work_delayable wifi_reconnect_work;
static struct net_mgmt_event_callback wifi_mgmt_cb;
static bool wifi_connected;

static void wifi_reconnect_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	if (wifi_connected) {
		return;
	}
	struct net_if *wifi_iface = net_if_get_first_wifi();
	if (wifi_iface != nullptr) {
		int err = net_mgmt(NET_REQUEST_WIFI_CONNECT_STORED, wifi_iface, nullptr, 0);
		if (err == -ENOENT) {
			return;
		}
		if (err && err != -EALREADY && err != -EINPROGRESS) {
			LOG_WRN("Stored Wi-Fi auto-connect request returned %d", err);
		}
	}
	k_work_reschedule(&wifi_reconnect_work, K_SECONDS(10));
}

static void wifi_event_handler(struct net_mgmt_event_callback *cb,
	uint64_t mgmt_event, struct net_if *iface)
{
	ARG_UNUSED(iface);
	const auto *status = static_cast<const struct wifi_status *>(cb->info);
	if (mgmt_event == NET_EVENT_WIFI_CONNECT_RESULT) {
		if (status != nullptr && status->status == 0) {
			wifi_connected = true;
			k_work_cancel_delayable(&wifi_reconnect_work);
		} else {
			wifi_connected = false;
			k_work_reschedule(&wifi_reconnect_work, K_SECONDS(10));
		}
	} else if (mgmt_event == NET_EVENT_WIFI_DISCONNECT_RESULT) {
		wifi_connected = false;
		k_work_reschedule(&wifi_reconnect_work, K_SECONDS(5));
	}
}
#endif

extern "C" void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	ARG_UNUSED(reason);
	ARG_UNUSED(esf);
	forte::io::SafeIOHandle::forceAllSafe();
	LOG_PANIC();
	sys_reboot(SYS_REBOOT_COLD);
}

extern "C" int main(void)
{
	if (!start_forte_thread()) {
		return -ENOMEM;
	}

#if defined(CONFIG_NET_DHCPV4)

	LOG_INF("Run dhcpv4 client");

	net_mgmt_init_event_callback(&mgmt_cb, handler,
		NET_EVENT_IPV4_ADDR_ADD);
	net_mgmt_add_event_callback(&mgmt_cb);

	net_dhcpv4_init_option_callback(&dhcp_cb, option_handler,
		DHCP_OPTION_NTP, ntp_server,
		sizeof(ntp_server));

	net_dhcpv4_add_option_callback(&dhcp_cb);

	net_if_foreach(start_dhcpv4_client, nullptr);
#endif

#if defined(CONFIG_WIFI_CREDENTIALS)
	k_work_init_delayable(&wifi_reconnect_work, wifi_reconnect_handler);
	net_mgmt_init_event_callback(&wifi_mgmt_cb, wifi_event_handler,
		NET_EVENT_WIFI_CONNECT_RESULT | NET_EVENT_WIFI_DISCONNECT_RESULT);
	net_mgmt_add_event_callback(&wifi_mgmt_cb);
	k_work_schedule(&wifi_reconnect_work, K_NO_WAIT);
#endif

	return 0;
}

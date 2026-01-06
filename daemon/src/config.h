/*
 * config.h - Configuration management for power management daemon
 */

#ifndef _PM_CONFIG_H
#define _PM_CONFIG_H

#include <stdbool.h>

#define DEFAULT_CONFIG_PATH "/etc/power-mgmt/power-mgmt.conf"
#define MAX_POOL_NAME 256
#define MAX_DEVICE_ID 256
#define MAX_POOLS 32
#define MAX_DEVICES 128

/* ZFS configuration */
struct zfs_config {
	bool enabled;
	int inactivity_timeout_sec;
	bool manual_control;
	bool on_battery;
	bool on_sleep;
	int battery_threshold_percent;
	char whitelist[MAX_POOLS][MAX_POOL_NAME];
	int whitelist_count;
	char blacklist[MAX_POOLS][MAX_POOL_NAME];
	int blacklist_count;
};

/* USB configuration */
struct usb_config {
	bool enabled;
	int autosuspend_delay_ms;
	bool different_on_battery;
	int autosuspend_delay_battery_ms;
	char whitelist[MAX_DEVICES][MAX_DEVICE_ID];
	int whitelist_count;
	char blacklist[MAX_DEVICES][MAX_DEVICE_ID];
	int blacklist_count;
};

/* PCI configuration */
struct pci_config {
	bool enabled;
	bool enable_aspm;
	bool network_pm;
	bool audio_pm;
	bool gpu_pm;
	char whitelist[MAX_DEVICES][MAX_DEVICE_ID];
	int whitelist_count;
	char blacklist[MAX_DEVICES][MAX_DEVICE_ID];
	int blacklist_count;
};

/* CPU configuration */
struct cpu_config {
	bool enabled;
	int min_online_cores;
	char governor[32];
	bool disable_turbo;
	bool different_on_battery;
	char governor_battery[32];
	bool disable_turbo_battery;
};

/* Global configuration */
struct pm_config {
	int check_interval_sec;
	int log_level;
	bool dry_run;
	char power_profile[32];

	struct zfs_config zfs;
	struct usb_config usb;
	struct pci_config pci;
	struct cpu_config cpu;
};

/* Function prototypes */
int config_load(const char *path, struct pm_config *config);
void config_free(struct pm_config *config);
void config_set_defaults(struct pm_config *config);

#endif /* _PM_CONFIG_H */

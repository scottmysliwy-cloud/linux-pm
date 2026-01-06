/*
 * power_mgmt.h - Linux Power Management Module
 *
 * Advanced power management for USB, PCI, CPU, and storage devices
 */

#ifndef _POWER_MGMT_H
#define _POWER_MGMT_H

#include <linux/types.h>

#define POWER_MGMT_VERSION "0.1.0"
#define DEVICE_NAME "power_mgmt"

/* Activity tracking structure */
struct device_activity {
	u64 last_active_time;   /* jiffies of last activity */
	u64 activity_count;     /* total activity counter */
	bool monitored;         /* is this device being monitored */
};

/* Module state */
struct power_mgmt_state {
	bool monitoring_enabled;
	u64 check_interval_ms;
	atomic_t active_monitors;
};

/* Function prototypes */
int power_mgmt_sysfs_init(void);
void power_mgmt_sysfs_cleanup(void);

#endif /* _POWER_MGMT_H */

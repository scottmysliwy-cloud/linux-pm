/*
 * zfs_manager.h - ZFS pool power management
 */

#ifndef _ZFS_MANAGER_H
#define _ZFS_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "config.h"

#define MAX_ZFS_POOLS 32

/* ZFS pool state */
enum zfs_pool_state {
	ZFS_POOL_UNKNOWN = 0,
	ZFS_POOL_ONLINE,
	ZFS_POOL_EXPORTED,
	ZFS_POOL_ERROR,
};

/* ZFS pool information */
struct zfs_pool {
	char name[MAX_POOL_NAME];
	enum zfs_pool_state state;
	uint64_t last_read_ops;
	uint64_t last_write_ops;
	time_t last_activity;
	bool eligible_for_export;
	bool is_root_pool;
};

/* ZFS manager context */
struct zfs_manager {
	struct zfs_pool pools[MAX_ZFS_POOLS];
	int pool_count;
	struct zfs_config *config;
	bool on_battery;
	int battery_percent;
};

/* Function prototypes */
int zfs_manager_init(struct zfs_manager *mgr, struct zfs_config *config);
void zfs_manager_cleanup(struct zfs_manager *mgr);
int zfs_manager_scan_pools(struct zfs_manager *mgr);
int zfs_manager_update_activity(struct zfs_manager *mgr);
int zfs_manager_check_timeouts(struct zfs_manager *mgr);
int zfs_manager_export_pool(struct zfs_manager *mgr, const char *pool_name);
int zfs_manager_import_pool(struct zfs_manager *mgr, const char *pool_name);
void zfs_manager_update_battery(struct zfs_manager *mgr, bool on_battery,
				int battery_percent);
const char *zfs_pool_state_str(enum zfs_pool_state state);

#endif /* _ZFS_MANAGER_H */

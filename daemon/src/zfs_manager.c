/*
 * zfs_manager.c - ZFS pool power management implementation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/stat.h>
#include <syslog.h>

#include "zfs_manager.h"

/*
 * Check if ZFS is available on the system
 */
static bool zfs_is_available(void)
{
	struct stat st;

	/* Check if /proc/spl/kstat/zfs exists */
	if (stat("/proc/spl/kstat/zfs", &st) == 0)
		return true;

	/* Check if zpool command exists */
	if (access("/usr/sbin/zpool", X_OK) == 0 || access("/sbin/zpool", X_OK) == 0)
		return true;

	return false;
}

/*
 * Check if a pool is in the whitelist
 */
static bool is_whitelisted(struct zfs_manager *mgr, const char *pool_name)
{
	int i;

	if (mgr->config->whitelist_count == 0)
		return true; /* No whitelist means all pools allowed */

	for (i = 0; i < mgr->config->whitelist_count; i++) {
		if (strcmp(mgr->config->whitelist[i], pool_name) == 0)
			return true;
	}

	return false;
}

/*
 * Check if a pool is in the blacklist
 */
static bool is_blacklisted(struct zfs_manager *mgr, const char *pool_name)
{
	int i;

	for (i = 0; i < mgr->config->blacklist_count; i++) {
		if (strcmp(mgr->config->blacklist[i], pool_name) == 0)
			return true;
	}

	return false;
}

/*
 * Check if a pool is the root pool (contains /)
 */
static bool is_root_pool(const char *pool_name)
{
	FILE *fp;
	char line[1024];
	char mnt_pool[256];
	char mount_point[512];
	bool is_root = false;

	fp = popen("/usr/sbin/zfs list -H -o name,mountpoint 2>/dev/null", "r");
	if (!fp) {
		fp = popen("/sbin/zfs list -H -o name,mountpoint 2>/dev/null", "r");
		if (!fp)
			return false;
	}

	while (fgets(line, sizeof(line), fp)) {
		if (sscanf(line, "%255s %511s", mnt_pool, mount_point) == 2) {
			/* Check if this filesystem belongs to the pool */
			if (strncmp(mnt_pool, pool_name, strlen(pool_name)) == 0 &&
			    (mnt_pool[strlen(pool_name)] == '/' ||
			     mnt_pool[strlen(pool_name)] == '\0')) {
				/* Check if mounted on / */
				if (strcmp(mount_point, "/") == 0) {
					is_root = true;
					break;
				}
			}
		}
	}

	pclose(fp);
	return is_root;
}

/*
 * Read pool I/O stats from /proc/spl/kstat/zfs/<pool>/io
 */
static int read_pool_io_stats(const char *pool_name, uint64_t *reads, uint64_t *writes)
{
	char path[512];
	FILE *fp;
	char line[256];

	snprintf(path, sizeof(path), "/proc/spl/kstat/zfs/%s/io", pool_name);

	fp = fopen(path, "r");
	if (!fp)
		return -1;

	*reads = 0;
	*writes = 0;

	/* Parse the io stats file */
	while (fgets(line, sizeof(line), fp)) {
		if (sscanf(line, "nread %lu", reads) == 1)
			continue;
		if (sscanf(line, "nwritten %lu", writes) == 1)
			continue;
	}

	fclose(fp);
	return 0;
}

/*
 * Initialize ZFS manager
 */
int zfs_manager_init(struct zfs_manager *mgr, struct zfs_config *config)
{
	memset(mgr, 0, sizeof(*mgr));
	mgr->config = config;

	if (!config->enabled) {
		syslog(LOG_INFO, "ZFS management disabled in configuration");
		return 0;
	}

	if (!zfs_is_available()) {
		syslog(LOG_WARNING, "ZFS not available on this system");
		config->enabled = false;
		return 0;
	}

	syslog(LOG_INFO, "ZFS manager initialized");
	return zfs_manager_scan_pools(mgr);
}

/*
 * Cleanup ZFS manager
 */
void zfs_manager_cleanup(struct zfs_manager *mgr)
{
	syslog(LOG_INFO, "ZFS manager cleaned up");
}

/*
 * Scan for available ZFS pools
 */
int zfs_manager_scan_pools(struct zfs_manager *mgr)
{
	FILE *fp;
	char line[256];
	char pool_name[MAX_POOL_NAME];
	char state[32];
	int count = 0;

	if (!mgr->config->enabled)
		return 0;

	/* Run zpool list to get pool names */
	fp = popen("/usr/sbin/zpool list -H -o name,health 2>/dev/null", "r");
	if (!fp) {
		fp = popen("/sbin/zpool list -H -o name,health 2>/dev/null", "r");
		if (!fp) {
			syslog(LOG_ERR, "Failed to run zpool list");
			return -1;
		}
	}

	mgr->pool_count = 0;

	while (fgets(line, sizeof(line), fp) && count < MAX_ZFS_POOLS) {
		if (sscanf(line, "%255s %31s", pool_name, state) == 2) {
			struct zfs_pool *pool = &mgr->pools[count];

			strncpy(pool->name, pool_name, sizeof(pool->name) - 1);
			pool->state = ZFS_POOL_ONLINE;
			pool->last_read_ops = 0;
			pool->last_write_ops = 0;
			pool->last_activity = time(NULL);
			pool->is_root_pool = is_root_pool(pool_name);

			/* Determine if pool is eligible for export */
			pool->eligible_for_export = true;

			if (pool->is_root_pool) {
				pool->eligible_for_export = false;
				syslog(LOG_INFO, "Pool '%s' is root pool, never exporting",
				       pool_name);
			} else if (is_blacklisted(mgr, pool_name)) {
				pool->eligible_for_export = false;
				syslog(LOG_INFO, "Pool '%s' is blacklisted, skipping",
				       pool_name);
			} else if (!is_whitelisted(mgr, pool_name)) {
				pool->eligible_for_export = false;
				syslog(LOG_INFO, "Pool '%s' not in whitelist, skipping",
				       pool_name);
			}

			count++;
		}
	}

	pclose(fp);
	mgr->pool_count = count;

	syslog(LOG_INFO, "Found %d ZFS pool(s)", count);
	return 0;
}

/*
 * Update pool activity from I/O stats
 */
int zfs_manager_update_activity(struct zfs_manager *mgr)
{
	int i;

	if (!mgr->config->enabled)
		return 0;

	for (i = 0; i < mgr->pool_count; i++) {
		struct zfs_pool *pool = &mgr->pools[i];
		uint64_t reads, writes;

		if (pool->state != ZFS_POOL_ONLINE)
			continue;

		if (read_pool_io_stats(pool->name, &reads, &writes) == 0) {
			/* Check if there was activity since last check */
			if (reads != pool->last_read_ops ||
			    writes != pool->last_write_ops) {
				pool->last_activity = time(NULL);
				pool->last_read_ops = reads;
				pool->last_write_ops = writes;
			}
		}
	}

	return 0;
}

/*
 * Check for pools that have exceeded timeout and should be exported
 */
int zfs_manager_check_timeouts(struct zfs_manager *mgr)
{
	int i;
	time_t now = time(NULL);

	if (!mgr->config->enabled)
		return 0;

	for (i = 0; i < mgr->pool_count; i++) {
		struct zfs_pool *pool = &mgr->pools[i];
		time_t idle_time;
		bool should_export = false;

		if (pool->state != ZFS_POOL_ONLINE || !pool->eligible_for_export)
			continue;

		idle_time = now - pool->last_activity;

		/* Check inactivity timeout */
		if (idle_time >= mgr->config->inactivity_timeout_sec)
			should_export = true;

		/* Check battery threshold */
		if (mgr->config->on_battery && mgr->on_battery &&
		    mgr->battery_percent <= mgr->config->battery_threshold_percent)
			should_export = true;

		if (should_export) {
			syslog(LOG_INFO, "Pool '%s' idle for %ld seconds, exporting",
			       pool->name, idle_time);
			zfs_manager_export_pool(mgr, pool->name);
		}
	}

	return 0;
}

/*
 * Export a ZFS pool
 */
int zfs_manager_export_pool(struct zfs_manager *mgr, const char *pool_name)
{
	int i;
	char cmd[512];
	int ret;

	/* Find the pool */
	for (i = 0; i < mgr->pool_count; i++) {
		if (strcmp(mgr->pools[i].name, pool_name) == 0) {
			if (!mgr->pools[i].eligible_for_export) {
				syslog(LOG_WARNING,
				       "Pool '%s' not eligible for export", pool_name);
				return -1;
			}
			break;
		}
	}

	if (i >= mgr->pool_count) {
		syslog(LOG_WARNING, "Pool '%s' not found", pool_name);
		return -1;
	}

	syslog(LOG_INFO, "Exporting ZFS pool '%s'", pool_name);

	/* Execute zpool export */
	snprintf(cmd, sizeof(cmd), "/usr/sbin/zpool export '%s' 2>&1 || /sbin/zpool export '%s' 2>&1",
		 pool_name, pool_name);

	ret = system(cmd);
	if (ret == 0) {
		mgr->pools[i].state = ZFS_POOL_EXPORTED;
		syslog(LOG_INFO, "Successfully exported pool '%s'", pool_name);
		return 0;
	} else {
		syslog(LOG_ERR, "Failed to export pool '%s', status=%d",
		       pool_name, ret);
		mgr->pools[i].state = ZFS_POOL_ERROR;
		return -1;
	}
}

/*
 * Import a ZFS pool
 */
int zfs_manager_import_pool(struct zfs_manager *mgr, const char *pool_name)
{
	int i;
	char cmd[512];
	int ret;

	/* Find the pool */
	for (i = 0; i < mgr->pool_count; i++) {
		if (strcmp(mgr->pools[i].name, pool_name) == 0)
			break;
	}

	if (i >= mgr->pool_count) {
		syslog(LOG_WARNING, "Pool '%s' not found", pool_name);
		return -1;
	}

	syslog(LOG_INFO, "Importing ZFS pool '%s'", pool_name);

	/* Execute zpool import */
	snprintf(cmd, sizeof(cmd), "/usr/sbin/zpool import '%s' 2>&1 || /sbin/zpool import '%s' 2>&1",
		 pool_name, pool_name);

	ret = system(cmd);
	if (ret == 0) {
		mgr->pools[i].state = ZFS_POOL_ONLINE;
		mgr->pools[i].last_activity = time(NULL);
		syslog(LOG_INFO, "Successfully imported pool '%s'", pool_name);
		return 0;
	} else {
		syslog(LOG_ERR, "Failed to import pool '%s', status=%d",
		       pool_name, ret);
		return -1;
	}
}

/*
 * Update battery status
 */
void zfs_manager_update_battery(struct zfs_manager *mgr, bool on_battery,
				int battery_percent)
{
	mgr->on_battery = on_battery;
	mgr->battery_percent = battery_percent;
}

/*
 * Convert pool state to string
 */
const char *zfs_pool_state_str(enum zfs_pool_state state)
{
	switch (state) {
	case ZFS_POOL_ONLINE:   return "ONLINE";
	case ZFS_POOL_EXPORTED: return "EXPORTED";
	case ZFS_POOL_ERROR:    return "ERROR";
	default:                return "UNKNOWN";
	}
}

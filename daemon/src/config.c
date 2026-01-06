/*
 * config.c - Configuration file parsing
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <libconfig.h>

#include "config.h"

/*
 * Set default configuration values
 */
void config_set_defaults(struct pm_config *config)
{
	memset(config, 0, sizeof(*config));

	/* Global defaults */
	config->check_interval_sec = 1;
	config->log_level = 6; /* LOG_INFO */
	config->dry_run = false;
	strncpy(config->power_profile, "balanced", sizeof(config->power_profile) - 1);

	/* ZFS defaults */
	config->zfs.enabled = true;
	config->zfs.inactivity_timeout_sec = 300; /* 5 minutes */
	config->zfs.manual_control = true;
	config->zfs.on_battery = true;
	config->zfs.on_sleep = true;
	config->zfs.battery_threshold_percent = 20;

	/* USB defaults */
	config->usb.enabled = true;
	config->usb.autosuspend_delay_ms = 2000;
	config->usb.different_on_battery = true;
	config->usb.autosuspend_delay_battery_ms = 1000;

	/* PCI defaults */
	config->pci.enabled = true;
	config->pci.enable_aspm = true;
	config->pci.network_pm = true;
	config->pci.audio_pm = true;
	config->pci.gpu_pm = false; /* Conservative default */

	/* CPU defaults */
	config->cpu.enabled = true;
	config->cpu.min_online_cores = 2;
	strncpy(config->cpu.governor, "schedutil", sizeof(config->cpu.governor) - 1);
	config->cpu.disable_turbo = false;
	config->cpu.different_on_battery = true;
	strncpy(config->cpu.governor_battery, "powersave",
		sizeof(config->cpu.governor_battery) - 1);
	config->cpu.disable_turbo_battery = true;
}

/*
 * Helper: read string array from config
 */
static int config_read_string_array(config_setting_t *setting, char arr[][MAX_DEVICE_ID],
				     int *count, int max_count, const char *name)
{
	int i, len;
	const char *str;

	if (!config_setting_is_array(setting)) {
		fprintf(stderr, "%s must be an array\n", name);
		return -1;
	}

	len = config_setting_length(setting);
	if (len > max_count) {
		fprintf(stderr, "%s: too many entries (max %d)\n", name, max_count);
		return -1;
	}

	for (i = 0; i < len; i++) {
		str = config_setting_get_string_elem(setting, i);
		if (!str) {
			fprintf(stderr, "%s: invalid entry at index %d\n", name, i);
			return -1;
		}
		strncpy(arr[i], str, MAX_DEVICE_ID - 1);
		arr[i][MAX_DEVICE_ID - 1] = '\0';
	}

	*count = len;
	return 0;
}

/*
 * Load configuration from file
 */
int config_load(const char *path, struct pm_config *config)
{
	config_t cfg;
	config_setting_t *setting;
	const char *str;
	int ival;

	/* Set defaults first */
	config_set_defaults(config);

	/* Initialize libconfig */
	config_init(&cfg);

	/* Read configuration file */
	if (!config_read_file(&cfg, path)) {
		fprintf(stderr, "Config error: %s:%d - %s\n",
			config_error_file(&cfg),
			config_error_line(&cfg),
			config_error_text(&cfg));
		config_destroy(&cfg);
		return -1;
	}

	/* Global settings */
	if (config_lookup_int(&cfg, "global.check_interval_sec", &ival))
		config->check_interval_sec = ival;
	if (config_lookup_int(&cfg, "global.log_level", &ival))
		config->log_level = ival;
	if (config_lookup_bool(&cfg, "global.dry_run", &ival))
		config->dry_run = ival;
	if (config_lookup_string(&cfg, "global.power_profile", &str))
		strncpy(config->power_profile, str, sizeof(config->power_profile) - 1);

	/* ZFS settings */
	if (config_lookup_bool(&cfg, "zfs.enabled", &ival))
		config->zfs.enabled = ival;
	if (config_lookup_int(&cfg, "zfs.inactivity_timeout_sec", &ival))
		config->zfs.inactivity_timeout_sec = ival;
	if (config_lookup_bool(&cfg, "zfs.manual_control", &ival))
		config->zfs.manual_control = ival;
	if (config_lookup_bool(&cfg, "zfs.on_battery", &ival))
		config->zfs.on_battery = ival;
	if (config_lookup_bool(&cfg, "zfs.on_sleep", &ival))
		config->zfs.on_sleep = ival;
	if (config_lookup_int(&cfg, "zfs.battery_threshold_percent", &ival))
		config->zfs.battery_threshold_percent = ival;

	setting = config_lookup(&cfg, "zfs.whitelist");
	if (setting)
		config_read_string_array(setting, config->zfs.whitelist,
					 &config->zfs.whitelist_count, MAX_POOLS,
					 "zfs.whitelist");

	setting = config_lookup(&cfg, "zfs.blacklist");
	if (setting)
		config_read_string_array(setting, config->zfs.blacklist,
					 &config->zfs.blacklist_count, MAX_POOLS,
					 "zfs.blacklist");

	/* USB settings */
	if (config_lookup_bool(&cfg, "usb.enabled", &ival))
		config->usb.enabled = ival;
	if (config_lookup_int(&cfg, "usb.autosuspend_delay_ms", &ival))
		config->usb.autosuspend_delay_ms = ival;
	if (config_lookup_bool(&cfg, "usb.different_on_battery", &ival))
		config->usb.different_on_battery = ival;
	if (config_lookup_int(&cfg, "usb.autosuspend_delay_battery_ms", &ival))
		config->usb.autosuspend_delay_battery_ms = ival;

	setting = config_lookup(&cfg, "usb.whitelist");
	if (setting)
		config_read_string_array(setting, config->usb.whitelist,
					 &config->usb.whitelist_count, MAX_DEVICES,
					 "usb.whitelist");

	setting = config_lookup(&cfg, "usb.blacklist");
	if (setting)
		config_read_string_array(setting, config->usb.blacklist,
					 &config->usb.blacklist_count, MAX_DEVICES,
					 "usb.blacklist");

	/* PCI settings */
	if (config_lookup_bool(&cfg, "pci.enabled", &ival))
		config->pci.enabled = ival;
	if (config_lookup_bool(&cfg, "pci.enable_aspm", &ival))
		config->pci.enable_aspm = ival;
	if (config_lookup_bool(&cfg, "pci.network_pm", &ival))
		config->pci.network_pm = ival;
	if (config_lookup_bool(&cfg, "pci.audio_pm", &ival))
		config->pci.audio_pm = ival;
	if (config_lookup_bool(&cfg, "pci.gpu_pm", &ival))
		config->pci.gpu_pm = ival;

	setting = config_lookup(&cfg, "pci.whitelist");
	if (setting)
		config_read_string_array(setting, config->pci.whitelist,
					 &config->pci.whitelist_count, MAX_DEVICES,
					 "pci.whitelist");

	setting = config_lookup(&cfg, "pci.blacklist");
	if (setting)
		config_read_string_array(setting, config->pci.blacklist,
					 &config->pci.blacklist_count, MAX_DEVICES,
					 "pci.blacklist");

	/* CPU settings */
	if (config_lookup_bool(&cfg, "cpu.enabled", &ival))
		config->cpu.enabled = ival;
	if (config_lookup_int(&cfg, "cpu.min_online_cores", &ival))
		config->cpu.min_online_cores = ival;
	if (config_lookup_string(&cfg, "cpu.governor", &str))
		strncpy(config->cpu.governor, str, sizeof(config->cpu.governor) - 1);
	if (config_lookup_bool(&cfg, "cpu.disable_turbo", &ival))
		config->cpu.disable_turbo = ival;
	if (config_lookup_bool(&cfg, "cpu.different_on_battery", &ival))
		config->cpu.different_on_battery = ival;
	if (config_lookup_string(&cfg, "cpu.governor_battery", &str))
		strncpy(config->cpu.governor_battery, str,
			sizeof(config->cpu.governor_battery) - 1);
	if (config_lookup_bool(&cfg, "cpu.disable_turbo_battery", &ival))
		config->cpu.disable_turbo_battery = ival;

	config_destroy(&cfg);
	return 0;
}

/*
 * Free configuration resources
 */
void config_free(struct pm_config *config)
{
	/* Nothing to free for now (no dynamic allocations) */
	(void)config;
}

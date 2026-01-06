/*
 * battery.c - Battery status monitoring implementation
 */

#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>

#include "battery.h"

/*
 * Read a value from a power supply sysfs file
 */
static int read_power_supply_value(const char *device, const char *attr,
				    char *buf, size_t buf_size)
{
	char path[512];
	FILE *fp;

	snprintf(path, sizeof(path), "/sys/class/power_supply/%s/%s", device, attr);

	fp = fopen(path, "r");
	if (!fp)
		return -1;

	if (!fgets(buf, buf_size, fp)) {
		fclose(fp);
		return -1;
	}

	fclose(fp);

	/* Remove trailing newline */
	buf[strcspn(buf, "\n")] = '\0';

	return 0;
}

/*
 * Find the first battery device in /sys/class/power_supply/
 */
static int find_battery_device(char *device, size_t device_size)
{
	DIR *dir;
	struct dirent *entry;
	char type[32];
	int found = 0;

	dir = opendir("/sys/class/power_supply");
	if (!dir)
		return -1;

	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.')
			continue;

		if (read_power_supply_value(entry->d_name, "type", type,
					    sizeof(type)) == 0) {
			if (strcmp(type, "Battery") == 0) {
				strncpy(device, entry->d_name, device_size - 1);
				device[device_size - 1] = '\0';
				found = 1;
				break;
			}
		}
	}

	closedir(dir);
	return found ? 0 : -1;
}

/*
 * Find the AC adapter device
 */
static int find_ac_device(char *device, size_t device_size)
{
	DIR *dir;
	struct dirent *entry;
	char type[32];
	int found = 0;

	dir = opendir("/sys/class/power_supply");
	if (!dir)
		return -1;

	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.')
			continue;

		if (read_power_supply_value(entry->d_name, "type", type,
					    sizeof(type)) == 0) {
			if (strcmp(type, "Mains") == 0 || strcmp(type, "USB") == 0) {
				strncpy(device, entry->d_name, device_size - 1);
				device[device_size - 1] = '\0';
				found = 1;
				break;
			}
		}
	}

	closedir(dir);
	return found ? 0 : -1;
}

/*
 * Get current battery status
 */
int battery_get_status(struct battery_status *status)
{
	char battery_dev[64];
	char ac_dev[64];
	char buf[128];
	int capacity;
	char online[8];

	memset(status, 0, sizeof(*status));

	/* Find battery device */
	if (find_battery_device(battery_dev, sizeof(battery_dev)) < 0) {
		status->present = false;
		status->on_ac = true; /* Assume desktop on AC */
		status->percent = 100;
		strncpy(status->status, "No Battery", sizeof(status->status) - 1);
		return 0;
	}

	status->present = true;

	/* Read battery capacity */
	if (read_power_supply_value(battery_dev, "capacity", buf, sizeof(buf)) == 0) {
		if (sscanf(buf, "%d", &capacity) == 1)
			status->percent = capacity;
	}

	/* Read battery status */
	if (read_power_supply_value(battery_dev, "status", buf, sizeof(buf)) == 0) {
		strncpy(status->status, buf, sizeof(status->status) - 1);
	}

	/* Check AC adapter */
	status->on_ac = true; /* Default to AC */
	if (find_ac_device(ac_dev, sizeof(ac_dev)) == 0) {
		if (read_power_supply_value(ac_dev, "online", online, sizeof(online)) == 0) {
			status->on_ac = (strcmp(online, "1") == 0);
		}
	}

	return 0;
}

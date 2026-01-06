/*
 * battery.h - Battery status monitoring
 */

#ifndef _BATTERY_H
#define _BATTERY_H

#include <stdbool.h>

struct battery_status {
	bool present;
	bool on_ac;
	int percent;
	char status[32]; /* Charging, Discharging, Full, etc. */
};

int battery_get_status(struct battery_status *status);

#endif /* _BATTERY_H */

/*
 * power_mgmt_main.c - Linux Power Management Kernel Module
 *
 * This module provides activity monitoring and interfaces for
 * advanced power management of system devices.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/mutex.h>

#include "power_mgmt.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Power Management Team");
MODULE_DESCRIPTION("Advanced Linux Power Management Module");
MODULE_VERSION(POWER_MGMT_VERSION);

/* Global module state */
static struct power_mgmt_state pm_state = {
	.monitoring_enabled = true,
	.check_interval_ms = 1000,
	.active_monitors = ATOMIC_INIT(0),
};

static struct kobject *pm_kobj;
static DEFINE_MUTEX(pm_mutex);

/*
 * Sysfs attribute: enabled
 * Controls whether monitoring is active
 */
static ssize_t enabled_show(struct kobject *kobj, struct kobj_attribute *attr,
			     char *buf)
{
	return sprintf(buf, "%d\n", pm_state.monitoring_enabled);
}

static ssize_t enabled_store(struct kobject *kobj, struct kobj_attribute *attr,
			      const char *buf, size_t count)
{
	int ret;
	bool enabled;

	ret = kstrtobool(buf, &enabled);
	if (ret)
		return ret;

	mutex_lock(&pm_mutex);
	pm_state.monitoring_enabled = enabled;
	mutex_unlock(&pm_mutex);

	pr_info("power_mgmt: monitoring %s\n", enabled ? "enabled" : "disabled");
	return count;
}

static struct kobj_attribute enabled_attr =
	__ATTR(enabled, 0644, enabled_show, enabled_store);

/*
 * Sysfs attribute: version
 * Reports module version
 */
static ssize_t version_show(struct kobject *kobj, struct kobj_attribute *attr,
			     char *buf)
{
	return sprintf(buf, "%s\n", POWER_MGMT_VERSION);
}

static struct kobj_attribute version_attr =
	__ATTR_RO(version);

/*
 * Sysfs attribute: active_monitors
 * Shows number of active monitoring sessions
 */
static ssize_t active_monitors_show(struct kobject *kobj,
				     struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "%d\n", atomic_read(&pm_state.active_monitors));
}

static struct kobj_attribute active_monitors_attr =
	__ATTR_RO(active_monitors);

/*
 * Sysfs attribute: check_interval_ms
 * Configures monitoring check interval
 */
static ssize_t check_interval_ms_show(struct kobject *kobj,
				       struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "%llu\n", pm_state.check_interval_ms);
}

static ssize_t check_interval_ms_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t count)
{
	int ret;
	u64 interval;

	ret = kstrtou64(buf, 10, &interval);
	if (ret)
		return ret;

	if (interval < 100 || interval > 60000) {
		pr_warn("power_mgmt: interval must be between 100-60000 ms\n");
		return -EINVAL;
	}

	mutex_lock(&pm_mutex);
	pm_state.check_interval_ms = interval;
	mutex_unlock(&pm_mutex);

	pr_info("power_mgmt: check interval set to %llu ms\n", interval);
	return count;
}

static struct kobj_attribute check_interval_ms_attr =
	__ATTR(check_interval_ms, 0644, check_interval_ms_show,
	       check_interval_ms_store);

/* Attribute group */
static struct attribute *pm_attrs[] = {
	&enabled_attr.attr,
	&version_attr.attr,
	&active_monitors_attr.attr,
	&check_interval_ms_attr.attr,
	NULL,
};

static struct attribute_group pm_attr_group = {
	.attrs = pm_attrs,
};

/*
 * Initialize sysfs interface
 * Creates /sys/kernel/power_mgmt/ directory with attributes
 */
int power_mgmt_sysfs_init(void)
{
	int ret;

	/* Create /sys/kernel/power_mgmt */
	pm_kobj = kobject_create_and_add("power_mgmt", kernel_kobj);
	if (!pm_kobj) {
		pr_err("power_mgmt: failed to create sysfs entry\n");
		return -ENOMEM;
	}

	/* Create attribute files */
	ret = sysfs_create_group(pm_kobj, &pm_attr_group);
	if (ret) {
		pr_err("power_mgmt: failed to create sysfs attributes\n");
		kobject_put(pm_kobj);
		return ret;
	}

	pr_info("power_mgmt: sysfs interface initialized\n");
	return 0;
}

/*
 * Cleanup sysfs interface
 */
void power_mgmt_sysfs_cleanup(void)
{
	if (pm_kobj) {
		sysfs_remove_group(pm_kobj, &pm_attr_group);
		kobject_put(pm_kobj);
	}
	pr_info("power_mgmt: sysfs interface removed\n");
}

/*
 * Module initialization
 */
static int __init power_mgmt_init(void)
{
	int ret;

	pr_info("power_mgmt: loading version %s\n", POWER_MGMT_VERSION);

	ret = power_mgmt_sysfs_init();
	if (ret)
		return ret;

	pr_info("power_mgmt: module loaded successfully\n");
	return 0;
}

/*
 * Module cleanup
 */
static void __exit power_mgmt_exit(void)
{
	pr_info("power_mgmt: unloading module\n");

	power_mgmt_sysfs_cleanup();

	pr_info("power_mgmt: module unloaded\n");
}

module_init(power_mgmt_init);
module_exit(power_mgmt_exit);

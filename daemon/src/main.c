/*
 * main.c - Power Management Daemon
 *
 * Main daemon for Linux power management
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <syslog.h>
#include <getopt.h>
#include <sys/stat.h>

#include "config.h"
#include "ipc.h"
#include "zfs_manager.h"
#include "battery.h"

#define DAEMON_NAME "power-mgmt"
#define VERSION "0.1.0"

/* Global state */
static volatile sig_atomic_t running = 1;
static volatile sig_atomic_t reload_config = 0;

/* Daemon context */
struct daemon_ctx {
	struct pm_config config;
	struct ipc_server ipc;
	struct zfs_manager zfs;
	struct battery_status battery;
	char config_path[512];
};

/*
 * Signal handler
 */
static void signal_handler(int signo)
{
	switch (signo) {
	case SIGTERM:
	case SIGINT:
		running = 0;
		syslog(LOG_INFO, "Received signal %d, shutting down", signo);
		break;
	case SIGHUP:
		reload_config = 1;
		syslog(LOG_INFO, "Received SIGHUP, will reload configuration");
		break;
	}
}

/*
 * Setup signal handlers
 */
static int setup_signals(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = signal_handler;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;

	if (sigaction(SIGTERM, &sa, NULL) < 0 ||
	    sigaction(SIGINT, &sa, NULL) < 0 ||
	    sigaction(SIGHUP, &sa, NULL) < 0) {
		fprintf(stderr, "Failed to setup signal handlers: %s\n",
			strerror(errno));
		return -1;
	}

	return 0;
}

/*
 * Daemonize the process
 */
static int daemonize(void)
{
	pid_t pid;

	/* Fork off the parent process */
	pid = fork();
	if (pid < 0) {
		fprintf(stderr, "Fork failed: %s\n", strerror(errno));
		return -1;
	}

	/* Exit parent process */
	if (pid > 0)
		exit(EXIT_SUCCESS);

	/* Create new session */
	if (setsid() < 0) {
		fprintf(stderr, "setsid failed: %s\n", strerror(errno));
		return -1;
	}

	/* Fork again to prevent controlling terminal */
	pid = fork();
	if (pid < 0) {
		fprintf(stderr, "Second fork failed: %s\n", strerror(errno));
		return -1;
	}

	if (pid > 0)
		exit(EXIT_SUCCESS);

	/* Change working directory */
	if (chdir("/") < 0) {
		fprintf(stderr, "chdir failed: %s\n", strerror(errno));
		return -1;
	}

	/* Set file mode mask */
	umask(0);

	/* Close standard file descriptors */
	close(STDIN_FILENO);
	close(STDOUT_FILENO);
	close(STDERR_FILENO);

	return 0;
}

/*
 * IPC message handler
 */
static int handle_ipc_message(struct ipc_message *msg, struct ipc_message *resp,
			       void *user_data)
{
	struct daemon_ctx *ctx = (struct daemon_ctx *)user_data;

	resp->type = IPC_RESP_OK;

	switch (msg->type) {
	case IPC_CMD_STATUS:
		resp->type = IPC_RESP_STATUS;
		snprintf(resp->data, sizeof(resp->data),
			 "Daemon running, profile=%s, battery=%d%%, on_ac=%d\n"
			 "ZFS: %d pools\n",
			 ctx->config.power_profile,
			 ctx->battery.percent,
			 ctx->battery.on_ac ? 1 : 0,
			 ctx->zfs.pool_count);
		break;

	case IPC_CMD_ZFS_EXPORT:
		if (zfs_manager_export_pool(&ctx->zfs, msg->component) == 0) {
			snprintf(resp->data, sizeof(resp->data),
				 "Exported pool '%s'", msg->component);
		} else {
			resp->type = IPC_RESP_ERROR;
			snprintf(resp->data, sizeof(resp->data),
				 "Failed to export pool '%s'", msg->component);
		}
		break;

	case IPC_CMD_ZFS_IMPORT:
		if (zfs_manager_import_pool(&ctx->zfs, msg->component) == 0) {
			snprintf(resp->data, sizeof(resp->data),
				 "Imported pool '%s'", msg->component);
		} else {
			resp->type = IPC_RESP_ERROR;
			snprintf(resp->data, sizeof(resp->data),
				 "Failed to import pool '%s'", msg->component);
		}
		break;

	case IPC_CMD_RELOAD_CONFIG:
		reload_config = 1;
		snprintf(resp->data, sizeof(resp->data), "Configuration reload scheduled");
		break;

	case IPC_CMD_SET_PROFILE:
		strncpy(ctx->config.power_profile, msg->component,
			sizeof(ctx->config.power_profile) - 1);
		snprintf(resp->data, sizeof(resp->data),
			 "Power profile set to '%s'", msg->component);
		break;

	default:
		resp->type = IPC_RESP_ERROR;
		snprintf(resp->data, sizeof(resp->data), "Unknown command");
		return -1;
	}

	return 0;
}

/*
 * Initialize daemon
 */
static int daemon_init(struct daemon_ctx *ctx)
{
	/* Load configuration */
	if (config_load(ctx->config_path, &ctx->config) < 0) {
		syslog(LOG_WARNING, "Failed to load config, using defaults");
		config_set_defaults(&ctx->config);
	}

	/* Initialize IPC server */
	if (ipc_server_init(&ctx->ipc, IPC_SOCKET_PATH) < 0) {
		syslog(LOG_ERR, "Failed to initialize IPC server");
		return -1;
	}
	ctx->ipc.message_handler = handle_ipc_message;
	ctx->ipc.user_data = ctx;

	/* Initialize ZFS manager */
	if (zfs_manager_init(&ctx->zfs, &ctx->config.zfs) < 0) {
		syslog(LOG_WARNING, "Failed to initialize ZFS manager");
	}

	/* Get initial battery status */
	battery_get_status(&ctx->battery);

	syslog(LOG_INFO, "Daemon initialized successfully");
	return 0;
}

/*
 * Cleanup daemon
 */
static void daemon_cleanup(struct daemon_ctx *ctx)
{
	zfs_manager_cleanup(&ctx->zfs);
	ipc_server_cleanup(&ctx->ipc);
	config_free(&ctx->config);
	syslog(LOG_INFO, "Daemon cleaned up");
}

/*
 * Main daemon loop
 */
static void daemon_loop(struct daemon_ctx *ctx)
{
	int check_counter = 0;

	syslog(LOG_INFO, "Entering main loop");

	while (running) {
		/* Process IPC requests */
		ipc_server_process(&ctx->ipc);

		/* Sleep for a bit */
		usleep(100000); /* 100ms */

		check_counter++;

		/* Periodic checks every second */
		if (check_counter >= 10) {
			check_counter = 0;

			/* Update battery status */
			battery_get_status(&ctx->battery);
			zfs_manager_update_battery(&ctx->zfs, !ctx->battery.on_ac,
						   ctx->battery.percent);

			/* Update ZFS activity */
			if (ctx->config.zfs.enabled) {
				zfs_manager_update_activity(&ctx->zfs);
				zfs_manager_check_timeouts(&ctx->zfs);
			}
		}

		/* Handle config reload */
		if (reload_config) {
			reload_config = 0;
			syslog(LOG_INFO, "Reloading configuration");

			config_free(&ctx->config);
			if (config_load(ctx->config_path, &ctx->config) < 0) {
				syslog(LOG_ERR, "Failed to reload config");
				config_set_defaults(&ctx->config);
			} else {
				syslog(LOG_INFO, "Configuration reloaded successfully");
			}
		}
	}

	syslog(LOG_INFO, "Exiting main loop");
}

/*
 * Print usage
 */
static void print_usage(const char *prog)
{
	printf("Usage: %s [OPTIONS]\n", prog);
	printf("Linux Power Management Daemon v%s\n\n", VERSION);
	printf("Options:\n");
	printf("  -c, --config PATH   Configuration file path\n");
	printf("  -f, --foreground    Run in foreground (don't daemonize)\n");
	printf("  -h, --help          Show this help message\n");
	printf("  -v, --version       Show version information\n");
}

/*
 * Main entry point
 */
int main(int argc, char **argv)
{
	struct daemon_ctx ctx;
	int foreground = 0;
	int opt;

	static struct option long_options[] = {
		{"config",     required_argument, 0, 'c'},
		{"foreground", no_argument,       0, 'f'},
		{"help",       no_argument,       0, 'h'},
		{"version",    no_argument,       0, 'v'},
		{0, 0, 0, 0}
	};

	/* Initialize context */
	memset(&ctx, 0, sizeof(ctx));
	strncpy(ctx.config_path, DEFAULT_CONFIG_PATH,
		sizeof(ctx.config_path) - 1);

	/* Parse command line options */
	while ((opt = getopt_long(argc, argv, "c:fhv", long_options, NULL)) != -1) {
		switch (opt) {
		case 'c':
			strncpy(ctx.config_path, optarg,
				sizeof(ctx.config_path) - 1);
			break;
		case 'f':
			foreground = 1;
			break;
		case 'h':
			print_usage(argv[0]);
			return EXIT_SUCCESS;
		case 'v':
			printf("%s version %s\n", DAEMON_NAME, VERSION);
			return EXIT_SUCCESS;
		default:
			print_usage(argv[0]);
			return EXIT_FAILURE;
		}
	}

	/* Open syslog */
	openlog(DAEMON_NAME, LOG_PID | (foreground ? LOG_PERROR : 0), LOG_DAEMON);

	syslog(LOG_INFO, "Starting %s v%s", DAEMON_NAME, VERSION);

	/* Daemonize unless foreground mode */
	if (!foreground) {
		if (daemonize() < 0) {
			syslog(LOG_ERR, "Failed to daemonize");
			return EXIT_FAILURE;
		}
	}

	/* Setup signal handlers */
	if (setup_signals() < 0) {
		syslog(LOG_ERR, "Failed to setup signals");
		return EXIT_FAILURE;
	}

	/* Initialize daemon */
	if (daemon_init(&ctx) < 0) {
		syslog(LOG_ERR, "Failed to initialize daemon");
		return EXIT_FAILURE;
	}

	/* Run main loop */
	daemon_loop(&ctx);

	/* Cleanup */
	daemon_cleanup(&ctx);

	syslog(LOG_INFO, "Daemon stopped");
	closelog();

	return EXIT_SUCCESS;
}

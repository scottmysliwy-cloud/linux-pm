/*
 * main.c - Power Management CLI Tool
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>

/* IPC definitions (copied from daemon) */
#define IPC_SOCKET_PATH "/run/power-mgmt.sock"
#define IPC_MAX_MSG_SIZE 4096

enum ipc_msg_type {
	IPC_CMD_STATUS = 1,
	IPC_CMD_ENABLE,
	IPC_CMD_DISABLE,
	IPC_CMD_SET_PROFILE,
	IPC_CMD_ZFS_EXPORT,
	IPC_CMD_ZFS_IMPORT,
	IPC_CMD_RELOAD_CONFIG,
	IPC_RESP_OK,
	IPC_RESP_ERROR,
	IPC_RESP_STATUS,
};

struct ipc_message {
	enum ipc_msg_type type;
	char component[64];
	char data[IPC_MAX_MSG_SIZE - 128];
};

/* IPC client function */
int ipc_client_send(const char *socket_path, struct ipc_message *msg,
		    struct ipc_message *resp);

#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

/*
 * Send message to daemon
 */
int ipc_client_send(const char *socket_path, struct ipc_message *msg,
		    struct ipc_message *resp)
{
	struct sockaddr_un addr;
	int sock_fd;
	ssize_t n;
	int ret;

	sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (sock_fd < 0) {
		fprintf(stderr, "Failed to create socket: %s\n", strerror(errno));
		return -1;
	}

	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

	ret = connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr));
	if (ret < 0) {
		fprintf(stderr, "Failed to connect to daemon: %s\n", strerror(errno));
		fprintf(stderr, "Is the daemon running?\n");
		close(sock_fd);
		return -1;
	}

	n = write(sock_fd, msg, sizeof(*msg));
	if (n != sizeof(*msg)) {
		fprintf(stderr, "Failed to send message\n");
		close(sock_fd);
		return -1;
	}

	n = read(sock_fd, resp, sizeof(*resp));
	if (n != sizeof(*resp)) {
		fprintf(stderr, "Failed to receive response\n");
		close(sock_fd);
		return -1;
	}

	close(sock_fd);
	return 0;
}

/*
 * Print usage
 */
static void print_usage(const char *prog)
{
	printf("Usage: %s COMMAND [OPTIONS]\n\n", prog);
	printf("Linux Power Management Control Tool\n\n");
	printf("Commands:\n");
	printf("  status                  Show power management status\n");
	printf("  profile <name>          Set power profile\n");
	printf("  reload                  Reload configuration\n");
	printf("  zfs export <pool>       Export ZFS pool\n");
	printf("  zfs import <pool>       Import ZFS pool\n");
	printf("\n");
	printf("Options:\n");
	printf("  -h, --help              Show this help message\n");
}

/*
 * Status command
 */
static int cmd_status(void)
{
	struct ipc_message msg, resp;

	memset(&msg, 0, sizeof(msg));
	msg.type = IPC_CMD_STATUS;

	if (ipc_client_send(IPC_SOCKET_PATH, &msg, &resp) < 0)
		return -1;

	if (resp.type == IPC_RESP_STATUS || resp.type == IPC_RESP_OK) {
		printf("%s", resp.data);
		return 0;
	} else {
		fprintf(stderr, "Error: %s\n", resp.data);
		return -1;
	}
}

/*
 * Set profile command
 */
static int cmd_set_profile(const char *profile)
{
	struct ipc_message msg, resp;

	memset(&msg, 0, sizeof(msg));
	msg.type = IPC_CMD_SET_PROFILE;
	strncpy(msg.component, profile, sizeof(msg.component) - 1);

	if (ipc_client_send(IPC_SOCKET_PATH, &msg, &resp) < 0)
		return -1;

	if (resp.type == IPC_RESP_OK) {
		printf("%s\n", resp.data);
		return 0;
	} else {
		fprintf(stderr, "Error: %s\n", resp.data);
		return -1;
	}
}

/*
 * Reload config command
 */
static int cmd_reload(void)
{
	struct ipc_message msg, resp;

	memset(&msg, 0, sizeof(msg));
	msg.type = IPC_CMD_RELOAD_CONFIG;

	if (ipc_client_send(IPC_SOCKET_PATH, &msg, &resp) < 0)
		return -1;

	if (resp.type == IPC_RESP_OK) {
		printf("%s\n", resp.data);
		return 0;
	} else {
		fprintf(stderr, "Error: %s\n", resp.data);
		return -1;
	}
}

/*
 * ZFS export command
 */
static int cmd_zfs_export(const char *pool)
{
	struct ipc_message msg, resp;

	memset(&msg, 0, sizeof(msg));
	msg.type = IPC_CMD_ZFS_EXPORT;
	strncpy(msg.component, pool, sizeof(msg.component) - 1);

	if (ipc_client_send(IPC_SOCKET_PATH, &msg, &resp) < 0)
		return -1;

	if (resp.type == IPC_RESP_OK) {
		printf("%s\n", resp.data);
		return 0;
	} else {
		fprintf(stderr, "Error: %s\n", resp.data);
		return -1;
	}
}

/*
 * ZFS import command
 */
static int cmd_zfs_import(const char *pool)
{
	struct ipc_message msg, resp;

	memset(&msg, 0, sizeof(msg));
	msg.type = IPC_CMD_ZFS_IMPORT;
	strncpy(msg.component, pool, sizeof(msg.component) - 1);

	if (ipc_client_send(IPC_SOCKET_PATH, &msg, &resp) < 0)
		return -1;

	if (resp.type == IPC_RESP_OK) {
		printf("%s\n", resp.data);
		return 0;
	} else {
		fprintf(stderr, "Error: %s\n", resp.data);
		return -1;
	}
}

/*
 * Main entry point
 */
int main(int argc, char **argv)
{
	if (argc < 2) {
		print_usage(argv[0]);
		return EXIT_FAILURE;
	}

	/* Handle --help */
	if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
		print_usage(argv[0]);
		return EXIT_SUCCESS;
	}

	/* Handle commands */
	if (strcmp(argv[1], "status") == 0) {
		return cmd_status() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	if (strcmp(argv[1], "profile") == 0) {
		if (argc < 3) {
			fprintf(stderr, "Error: profile name required\n");
			return EXIT_FAILURE;
		}
		return cmd_set_profile(argv[2]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	if (strcmp(argv[1], "reload") == 0) {
		return cmd_reload() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	if (strcmp(argv[1], "zfs") == 0) {
		if (argc < 4) {
			fprintf(stderr, "Error: zfs export|import <pool> required\n");
			return EXIT_FAILURE;
		}

		if (strcmp(argv[2], "export") == 0) {
			return cmd_zfs_export(argv[3]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
		}

		if (strcmp(argv[2], "import") == 0) {
			return cmd_zfs_import(argv[3]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
		}

		fprintf(stderr, "Error: unknown zfs command '%s'\n", argv[2]);
		return EXIT_FAILURE;
	}

	fprintf(stderr, "Error: unknown command '%s'\n", argv[1]);
	print_usage(argv[0]);
	return EXIT_FAILURE;
}

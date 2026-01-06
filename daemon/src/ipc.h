/*
 * ipc.h - Unix socket IPC for daemon-CLI communication
 */

#ifndef _PM_IPC_H
#define _PM_IPC_H

#include <stdbool.h>

#define IPC_SOCKET_PATH "/run/power-mgmt.sock"
#define IPC_MAX_MSG_SIZE 4096

/* IPC message types */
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

/* IPC message structure */
struct ipc_message {
	enum ipc_msg_type type;
	char component[64];
	char data[IPC_MAX_MSG_SIZE - 128];
};

/* IPC server context */
struct ipc_server {
	int sock_fd;
	bool running;
	void *user_data;
	int (*message_handler)(struct ipc_message *msg, struct ipc_message *resp,
			       void *user_data);
};

/* Function prototypes */
int ipc_server_init(struct ipc_server *server, const char *socket_path);
void ipc_server_cleanup(struct ipc_server *server);
int ipc_server_process(struct ipc_server *server);

int ipc_client_send(const char *socket_path, struct ipc_message *msg,
		    struct ipc_message *resp);

#endif /* _PM_IPC_H */

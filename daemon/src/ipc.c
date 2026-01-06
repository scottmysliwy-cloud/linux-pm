/*
 * ipc.c - Unix socket IPC implementation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <syslog.h>

#include "ipc.h"

/*
 * Initialize IPC server
 */
int ipc_server_init(struct ipc_server *server, const char *socket_path)
{
	struct sockaddr_un addr;
	int ret;

	memset(server, 0, sizeof(*server));

	/* Create Unix socket */
	server->sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (server->sock_fd < 0) {
		syslog(LOG_ERR, "Failed to create socket: %s", strerror(errno));
		return -1;
	}

	/* Remove old socket file if it exists */
	unlink(socket_path);

	/* Bind socket */
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

	ret = bind(server->sock_fd, (struct sockaddr *)&addr, sizeof(addr));
	if (ret < 0) {
		syslog(LOG_ERR, "Failed to bind socket: %s", strerror(errno));
		close(server->sock_fd);
		return -1;
	}

	/* Listen for connections */
	ret = listen(server->sock_fd, 5);
	if (ret < 0) {
		syslog(LOG_ERR, "Failed to listen on socket: %s", strerror(errno));
		close(server->sock_fd);
		unlink(socket_path);
		return -1;
	}

	server->running = true;
	syslog(LOG_INFO, "IPC server initialized on %s", socket_path);
	return 0;
}

/*
 * Cleanup IPC server
 */
void ipc_server_cleanup(struct ipc_server *server)
{
	if (server->sock_fd >= 0) {
		close(server->sock_fd);
		unlink(IPC_SOCKET_PATH);
		server->sock_fd = -1;
	}
	server->running = false;
	syslog(LOG_INFO, "IPC server cleaned up");
}

/*
 * Process one IPC request (non-blocking)
 */
int ipc_server_process(struct ipc_server *server)
{
	struct ipc_message msg, resp;
	int client_fd;
	ssize_t n;
	fd_set readfds;
	struct timeval tv;
	int ret;

	if (!server->running)
		return -1;

	/* Use select with timeout for non-blocking check */
	FD_ZERO(&readfds);
	FD_SET(server->sock_fd, &readfds);
	tv.tv_sec = 0;
	tv.tv_usec = 0;

	ret = select(server->sock_fd + 1, &readfds, NULL, NULL, &tv);
	if (ret <= 0)
		return 0; /* No pending connections */

	/* Accept connection */
	client_fd = accept(server->sock_fd, NULL, NULL);
	if (client_fd < 0) {
		if (errno != EAGAIN && errno != EWOULDBLOCK)
			syslog(LOG_ERR, "Accept failed: %s", strerror(errno));
		return -1;
	}

	/* Read message */
	n = read(client_fd, &msg, sizeof(msg));
	if (n != sizeof(msg)) {
		syslog(LOG_WARNING, "Invalid message size: %zd", n);
		close(client_fd);
		return -1;
	}

	/* Process message */
	memset(&resp, 0, sizeof(resp));
	if (server->message_handler) {
		ret = server->message_handler(&msg, &resp, server->user_data);
		if (ret < 0) {
			resp.type = IPC_RESP_ERROR;
			snprintf(resp.data, sizeof(resp.data),
				 "Command processing failed");
		}
	} else {
		resp.type = IPC_RESP_ERROR;
		snprintf(resp.data, sizeof(resp.data), "No message handler");
	}

	/* Send response */
	n = write(client_fd, &resp, sizeof(resp));
	if (n != sizeof(resp))
		syslog(LOG_WARNING, "Failed to send response");

	close(client_fd);
	return 0;
}

/*
 * Send message to server and receive response (client side)
 */
int ipc_client_send(const char *socket_path, struct ipc_message *msg,
		    struct ipc_message *resp)
{
	struct sockaddr_un addr;
	int sock_fd;
	ssize_t n;
	int ret;

	/* Create socket */
	sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (sock_fd < 0) {
		fprintf(stderr, "Failed to create socket: %s\n", strerror(errno));
		return -1;
	}

	/* Connect to server */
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

	/* Send message */
	n = write(sock_fd, msg, sizeof(*msg));
	if (n != sizeof(*msg)) {
		fprintf(stderr, "Failed to send message\n");
		close(sock_fd);
		return -1;
	}

	/* Receive response */
	n = read(sock_fd, resp, sizeof(*resp));
	if (n != sizeof(*resp)) {
		fprintf(stderr, "Failed to receive response\n");
		close(sock_fd);
		return -1;
	}

	close(sock_fd);
	return 0;
}

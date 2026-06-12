#ifndef IPC_COMMON_H
#define IPC_COMMON_H

#include <stddef.h>

#define GOATTRACKER_IPC_SOCKET_ENV "GOATTRACKER_IPC_SOCKET"

int ipc_get_default_socket_path(char *buffer, size_t buffer_size);

#endif

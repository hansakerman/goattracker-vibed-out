#ifndef IPC_SERVER_H
#define IPC_SERVER_H

#include <stddef.h>

typedef int (*ipc_command_handler_fn)(const char *command,
                                      const char *args,
                                      void *userdata,
                                      char *response,
                                      size_t response_size);

typedef struct
{
  const char *name;
  ipc_command_handler_fn handler;
} IPCCommandHandler;

int ipc_server_init(const char *socket_path);
int ipc_server_poll(const IPCCommandHandler *handlers, size_t handler_count, void *userdata);
void ipc_server_shutdown(void);
const char *ipc_server_socket_path(void);

#endif

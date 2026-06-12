#include "ipc_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(__WIN32__) && !defined(_WIN32)
#include <unistd.h>
#endif

int ipc_get_default_socket_path(char *buffer, size_t buffer_size)
{
  const char *env_path;
  int written;

  if ((!buffer) || (buffer_size == 0)) return 0;

  env_path = getenv(GOATTRACKER_IPC_SOCKET_ENV);
  if ((env_path) && (env_path[0]))
  {
    if (strlen(env_path) >= buffer_size) return 0;
    strcpy(buffer, env_path);
    return 1;
  }

#if !defined(__WIN32__) && !defined(_WIN32)
  written = snprintf(buffer, buffer_size, "/tmp/goattracker-%lu.sock", (unsigned long)getuid());
#else
  written = snprintf(buffer, buffer_size, "goattracker-ipc");
#endif
  if ((written < 0) || ((size_t)written >= buffer_size)) return 0;

  return 1;
}

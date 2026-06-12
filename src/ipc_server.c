#include "ipc_server.h"
#include "ipc_common.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#if !defined(__WIN32__) && !defined(_WIN32)
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#define IPC_MAX_CLIENTS 8
#define IPC_CLIENT_BUFFER_SIZE 256

typedef struct
{
  int fd;
  char buffer[IPC_CLIENT_BUFFER_SIZE];
  size_t used;
} IPCClient;

static int ipc_listener_fd = -1;
static char ipc_socket_path[108];
static IPCClient ipc_clients[IPC_MAX_CLIENTS];

static int ipc_set_nonblocking(int fd)
{
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags < 0) return 0;
  if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return 0;
  return 1;
}

static void ipc_close_client(IPCClient *client)
{
  if (!client) return;
  if (client->fd >= 0) close(client->fd);
  client->fd = -1;
  client->used = 0;
}

static char *ipc_trim(char *text)
{
  char *end;

  if (!text) return text;
  while ((*text == ' ') || (*text == '\t') || (*text == '\r') || (*text == '\n')) text++;
  if (!*text) return text;

  end = text + strlen(text) - 1;
  while ((end > text) && ((*end == ' ') || (*end == '\t') || (*end == '\r') || (*end == '\n')))
  {
    *end = '\0';
    end--;
  }

  return text;
}

static int ipc_write_all(int fd, const char *buffer, size_t length)
{
  while (length > 0)
  {
    ssize_t written = write(fd, buffer, length);
    if (written < 0)
    {
      if (errno == EINTR) continue;
      if ((errno == EAGAIN) || (errno == EWOULDBLOCK)) break;
      return 0;
    }
    buffer += written;
    length -= (size_t)written;
  }
  return 1;
}

static void ipc_send_response(int fd, int ok, const char *message)
{
  char response[320];
  int len;

  if (!message) message = "";
  len = snprintf(response, sizeof(response), "%s %s\n", ok ? "OK" : "ERR", message);
  if (len < 0) return;
  if ((size_t)len >= sizeof(response)) len = (int)sizeof(response) - 1;
  ipc_write_all(fd, response, (size_t)len);
}

static int ipc_dispatch_command(char *line, const IPCCommandHandler *handlers, size_t handler_count, void *userdata, char *response, size_t response_size)
{
  size_t i;
  char *args;
  char *command;

  if ((!line) || (!response) || (response_size == 0))
    return 1;

  command = ipc_trim(line);
  if (!*command)
  {
    snprintf(response, response_size, "empty command");
    return 1;
  }

  args = command;
  while ((*args != '\0') && (*args != ' ') && (*args != '\t')) args++;
  if (*args)
  {
    *args = '\0';
    args++;
    args = ipc_trim(args);
  }

  for (i = 0; i < handler_count; i++)
  {
    if ((!handlers[i].name) || (!handlers[i].handler)) continue;
    if (!strcmp(command, handlers[i].name))
    {
      return handlers[i].handler(command, args, userdata, response, response_size);
    }
  }

  snprintf(response, response_size, "unknown command: %s", command);
  return 1;
}

static void ipc_process_client(IPCClient *client, const IPCCommandHandler *handlers, size_t handler_count, void *userdata)
{
  ssize_t bytes_read;

  if ((!client) || (client->fd < 0)) return;

  for (;;)
  {
    char *line_end;
    char response[256];
    int ok;

    bytes_read = read(client->fd, client->buffer + client->used, sizeof(client->buffer) - 1 - client->used);
    if (bytes_read < 0)
    {
      if ((errno == EAGAIN) || (errno == EWOULDBLOCK) || (errno == EINTR)) return;
      ipc_close_client(client);
      return;
    }
    if (bytes_read == 0)
    {
      ipc_close_client(client);
      return;
    }

    client->used += (size_t)bytes_read;
    client->buffer[client->used] = '\0';

    line_end = strchr(client->buffer, '\n');
    if ((!line_end) && (client->used + 1 < sizeof(client->buffer))) continue;

    if (!line_end) line_end = client->buffer + strlen(client->buffer);
    *line_end = '\0';

    ok = (ipc_dispatch_command(client->buffer, handlers, handler_count, userdata, response, sizeof(response)) == 0);
    ipc_send_response(client->fd, ok, response);
    ipc_close_client(client);
    return;
  }
}
#endif

int ipc_server_init(const char *socket_path)
{
#if !defined(__WIN32__) && !defined(_WIN32)
  struct sockaddr_un addr;
  int c;

  if (ipc_listener_fd >= 0) return 1;

  if (socket_path)
  {
    if (strlen(socket_path) >= sizeof(ipc_socket_path)) return 0;
    strcpy(ipc_socket_path, socket_path);
  }
  else
  {
    if (!ipc_get_default_socket_path(ipc_socket_path, sizeof(ipc_socket_path))) return 0;
  }

  ipc_listener_fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (ipc_listener_fd < 0) return 0;

  if (!ipc_set_nonblocking(ipc_listener_fd))
  {
    close(ipc_listener_fd);
    ipc_listener_fd = -1;
    return 0;
  }

  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strncpy(addr.sun_path, ipc_socket_path, sizeof(addr.sun_path) - 1);
  unlink(ipc_socket_path);

  if (bind(ipc_listener_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
  {
    close(ipc_listener_fd);
    ipc_listener_fd = -1;
    return 0;
  }

  chmod(ipc_socket_path, S_IRUSR | S_IWUSR);

  if (listen(ipc_listener_fd, IPC_MAX_CLIENTS) < 0)
  {
    unlink(ipc_socket_path);
    close(ipc_listener_fd);
    ipc_listener_fd = -1;
    return 0;
  }

  for (c = 0; c < IPC_MAX_CLIENTS; c++)
  {
    ipc_clients[c].fd = -1;
    ipc_clients[c].used = 0;
  }

  return 1;
#else
  (void)socket_path;
  return 0;
#endif
}

int ipc_server_poll(const IPCCommandHandler *handlers, size_t handler_count, void *userdata)
{
#if !defined(__WIN32__) && !defined(_WIN32)
  int accepted_fd;
  int c;

  if (ipc_listener_fd < 0) return 0;

  for (;;)
  {
    accepted_fd = accept(ipc_listener_fd, NULL, NULL);
    if (accepted_fd < 0)
    {
      if ((errno == EAGAIN) || (errno == EWOULDBLOCK) || (errno == EINTR)) break;
      return 0;
    }

    if (!ipc_set_nonblocking(accepted_fd))
    {
      close(accepted_fd);
      continue;
    }

    for (c = 0; c < IPC_MAX_CLIENTS; c++)
    {
      if (ipc_clients[c].fd < 0)
      {
        ipc_clients[c].fd = accepted_fd;
        ipc_clients[c].used = 0;
        break;
      }
    }

    if (c == IPC_MAX_CLIENTS)
    {
      ipc_send_response(accepted_fd, 0, "server busy");
      close(accepted_fd);
    }
  }

  for (c = 0; c < IPC_MAX_CLIENTS; c++)
  {
    if (ipc_clients[c].fd >= 0)
      ipc_process_client(&ipc_clients[c], handlers, handler_count, userdata);
  }

  return 1;
#else
  (void)handlers;
  (void)handler_count;
  (void)userdata;
  return 0;
#endif
}

void ipc_server_shutdown(void)
{
#if !defined(__WIN32__) && !defined(_WIN32)
  int c;

  for (c = 0; c < IPC_MAX_CLIENTS; c++)
    ipc_close_client(&ipc_clients[c]);

  if (ipc_listener_fd >= 0)
  {
    close(ipc_listener_fd);
    ipc_listener_fd = -1;
  }

  if (ipc_socket_path[0])
  {
    unlink(ipc_socket_path);
    ipc_socket_path[0] = '\0';
  }
#endif
}

const char *ipc_server_socket_path(void)
{
#if !defined(__WIN32__) && !defined(_WIN32)
  return ipc_socket_path;
#else
  return NULL;
#endif
}

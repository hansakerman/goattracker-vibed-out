#include "ipc_common.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(__WIN32__) && !defined(_WIN32)
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int write_all(int fd, const char *buffer, size_t length)
{
  while (length > 0)
  {
    ssize_t written = write(fd, buffer, length);
    if (written < 0)
    {
      if (errno == EINTR) continue;
      return 0;
    }
    buffer += written;
    length -= (size_t)written;
  }
  return 1;
}
#endif

static void print_usage(const char *program_name)
{
  fprintf(stderr, "Usage: %s <start|stop>\n", program_name);
}

int main(int argc, char **argv)
{
#if !defined(__WIN32__) && !defined(_WIN32)
  int fd;
  struct sockaddr_un addr;
  char socket_path[108];
  const char *command;
  char payload[32];
  char response[256];
  ssize_t bytes_read;
  size_t used = 0;

  if (argc != 2)
  {
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  if (!strcmp(argv[1], "start"))
    command = "start_song";
  else if (!strcmp(argv[1], "stop"))
    command = "stop_song";
  else
  {
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  if (!ipc_get_default_socket_path(socket_path, sizeof(socket_path)))
  {
    fprintf(stderr, "Could not resolve IPC socket path.\n");
    return EXIT_FAILURE;
  }

  fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0)
  {
    perror("socket");
    return EXIT_FAILURE;
  }

  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

  if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
  {
    fprintf(stderr, "Could not connect to GoatTracker IPC server (%s): %s\n", socket_path, strerror(errno));
    close(fd);
    return EXIT_FAILURE;
  }

  snprintf(payload, sizeof(payload), "%s\n", command);
  if (!write_all(fd, payload, strlen(payload)))
  {
    perror("write");
    close(fd);
    return EXIT_FAILURE;
  }

  while (used + 1 < sizeof(response))
  {
    bytes_read = read(fd, response + used, sizeof(response) - 1 - used);
    if (bytes_read < 0)
    {
      if (errno == EINTR) continue;
      perror("read");
      close(fd);
      return EXIT_FAILURE;
    }
    if (bytes_read == 0) break;
    used += (size_t)bytes_read;
    if (memchr(response, '\n', used)) break;
  }
  response[used] = '\0';
  close(fd);

  if (!used)
  {
    fprintf(stderr, "No response from IPC server.\n");
    return EXIT_FAILURE;
  }

  printf("%s", response);
  return (strncmp(response, "OK ", 3) == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
#else
  (void)argc;
  (void)argv;
  fprintf(stderr, "goattracker-cli IPC client is only available on POSIX platforms.\n");
  return EXIT_FAILURE;
#endif
}

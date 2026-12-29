#include <unistd.h>     // write, close
#include <sys/socket.h> // socket, bind, listen, accept, send, recv
#include <stdio.h>      // sprintf
#include <stdlib.h>     // exit, atoi, malloc, calloc, free
#include <strings.h>    // bzero
#include <netinet/in.h> // sockaddr_in
#include <sys/select.h> // select, fd_set
#include <string.h>     // strlen, strcpy, strcat

static int  g_server_fd;
static fd_set   g_active_set;
static fd_set   g_read_set;
static fd_set   g_write_set;
static int      g_max_fd;
static int      g_next_id;
typedef struct  s_clients
{
    int     id;
    char    *buffer;
}   t_clients;
static t_clients    g_clients[FD_SETSIZE];
static char         g_buffer_send[FD_SETSIZE];
static char         g_buffer_read[FD_SETSIZE];

int extract_message(char **buf, char **msg)
{
  char *newbuf;
  int i;

  *msg = 0;
  if (*buf == 0)
    return (0);
  i = 0;
  while ((*buf)[i])
  {
    if ((*buf)[i] == '\n')
    {
      newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
      if (newbuf == 0)
        return (-1);
      strcpy(newbuf, *buf + i + 1);
      *msg = *buf;
      (*msg)[i + 1] = 0;
      *buf = newbuf;
      return (1);
    }
    i++;
  }
  return (0);
}

char *str_join(char *buf, char *add)
{
  char *newbuf;
  int len;

  if (buf == 0)
    len = 0;
  else
    len = strlen(buf);
  newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));
  if (newbuf == 0)
    return (0);
  newbuf[0] = 0;
  if (buf != 0)
    strcat(newbuf, buf);
  free(buf);
  strcat(newbuf, add);
  return (newbuf);
}

void    fatal_error(void)
{
    write(2, "Fatal error\n", 12);
    exit(1);
}

static int  create_server_socket( int port )
{
    int                 server_fd;
    struct sockaddr_in  address;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0)
        fatal_error();
    bzero(&address, sizeof(address));
    address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(2130706433);
	address.sin_port = htons(port);
    if ((bind(server_fd, (const struct sockaddr *)&address, sizeof(address))) < 0)
        fatal_error();
    if (listen(server_fd, SOMAXCONN) < 0)
        fatal_error();
    return (server_fd);
}

static void broadcast(int sender_fd, char *message)
{
    for(int fd = 0; fd <= g_max_fd; ++fd)
    {
        if (fd != sender_fd && fd != g_server_fd
            && FD_ISSET(fd, &g_active_set)
            && FD_ISSET(fd, &g_write_set))
            send(fd, message, strlen(message), MSG_NOSIGNAL);
    }
}

static void add_client(int server_fd)
{
    int client_fd;

    client_fd = accept(server_fd, 0, 0);
    if (client_fd < 0)
        fatal_error();
    FD_SET(client_fd, &g_active_set);
    g_clients[client_fd].id = g_next_id++;
    g_clients[client_fd].buffer = NULL;
    if (client_fd > g_max_fd)
        g_max_fd = client_fd;
    sprintf(g_buffer_send, "server: client %d just arrived\n", g_clients[client_fd].id);
    broadcast(client_fd, g_buffer_send);
}

static int  receive_client_message(int client_fd)
{
    int bytes_read;

    bytes_read = recv(client_fd, g_buffer_read, sizeof(g_buffer_read) - 1, 0);
    if (bytes_read <= 0)
        return (0);
    g_buffer_read[bytes_read] = '\0';
    g_clients[client_fd].buffer = str_join(g_clients[client_fd].buffer, g_buffer_read);
    if (g_clients[client_fd].buffer == NULL)
        fatal_error();
    return (1);
}

static void send_client_message(int client_fd)
{
    int     ready;
    char    *message;

    while (1)
    {
        ready = extract_message(&g_clients[client_fd].buffer, &message);
        if (ready < 0)
            fatal_error();
        if (ready == 0)
            break ;
        sprintf(g_buffer_send, "client %d: ", g_clients[client_fd].id);
        broadcast(client_fd, g_buffer_send);
        broadcast(client_fd, message);
        free(message);
    }
}

static void remove_client(int client_fd)
{
    free(g_clients[client_fd].buffer);
    g_clients[client_fd].buffer = NULL;
    FD_CLR(client_fd, &g_active_set);
    close(client_fd);
    sprintf(g_buffer_send, "server: client %d just left\n", g_clients[client_fd].id);
    broadcast(client_fd, g_buffer_send);
}

int main( int argc, char **argv )
{
    if (argc != 2)
    {
        write(2, "Wrong number of arguments\n", 26);
        return (1);
    }

    g_server_fd = create_server_socket(atoi(argv[1]));
    g_max_fd = g_server_fd;
    FD_ZERO(&g_active_set);
    FD_SET(g_server_fd, &g_active_set);
    bzero(g_clients, sizeof(g_clients));
    g_next_id = 0;

    while (1)
    {
        g_read_set = g_active_set;
        g_write_set = g_active_set;
        if (select(g_max_fd + 1, &g_read_set, &g_write_set, 0, 0) < 0)
            fatal_error();
        for(int fd = 0; fd <= g_max_fd; ++fd)
        {
            if (FD_ISSET(fd, &g_read_set))
            {
                if (fd == g_server_fd)
                    add_client(g_server_fd);
                else if (receive_client_message(fd))
                    send_client_message(fd);
                else
                    remove_client(fd);
            }
        }
    }
    return (0);
}

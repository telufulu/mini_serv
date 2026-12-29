#include <unistd.h>     // write, close
#include <sys/socket.h> // socket, bind, listen, accept, send, recv
#include <stdio.h>      // sprintf
#include <stdlib.h>     // exit, atoi, malloc, calloc, free
#include <strings.h>    // bzero
#include <netinet/in.h> // sockaddr_in
#include <sys/select.h> // select, fd_set
#include <string.h>     // strlen, strcpy, strcat

//step 2
static int  g_server_fd;
//step 3
static fd_set   g_active_set;
static fd_set   g_read_set;
static fd_set   g_write_set;
// step 3
static int      g_max_fd;
// step 5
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

// 2. Create the server socket. Needs the port given by the user
static int  create_server_socket( int port )
{
    int                 server_fd;
    struct sockaddr_in  address;
    
    // 2.1 socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);    // given in the original
    if (server_fd < 0)
        fatal_error();  // 2.2 create fatal error
    // 2.3 use the original code, doing htons with port. Initialize address first.
    bzero(&address, sizeof(address));
    address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(2130706433); // 127.0.0.1
	address.sin_port = htons(port);
    // 2.4 original bind. servaddr is address. LESS THAN 0 IN EVERY IF
    if ((bind(server_fd, (const struct sockaddr *)&address, sizeof(address))) < 0)
        fatal_error();
    // 2.5 listen with SOMAXCONN, and check < 0
    if (listen(server_fd, SOMAXCONN) < 0)
        fatal_error();
    return (server_fd);
}

static void broadcast(int sender_fd, char *message)
{
    // 5.7 iterate over every fd and send the message as long as it is not the sender
    for(int fd = 0; fd <= g_max_fd; ++fd)
    {
        // do not send to the server, and check that it is in the sets
        if (fd != sender_fd && fd != g_server_fd
            && FD_ISSET(fd, &g_active_set)
            && FD_ISSET(fd, &g_write_set))
            send(fd, message, strlen(message), MSG_NOSIGNAL);
    }
}

static void add_client(int server_fd)
{
    int client_fd;

    // 5.1 accept the client and get its fd
    client_fd = accept(server_fd, 0, 0);
    if (client_fd < 0)
        fatal_error();
    // 5.2 add the client to the set of monitored fds
    FD_SET(client_fd, &g_active_set);
    // 5.3 The client has to be stored with an id, which is not the same as the fd.
    // It also needs a buffer to keep what it sends until a \n arrives.
    // That is why clients are stored in a struct and we keep track
    // of the id the next client will get (g_next_id). Ids are never reused
    g_clients[client_fd].id = g_next_id++;
    g_clients[client_fd].buffer = NULL;
    // 5.4 if the client fd is greater than the max fd, the global has to be increased
    if (client_fd > g_max_fd)
        g_max_fd = client_fd;
    // 5.5 the new client message is built with sprintf.
    // sprintf needs a buffer to write the message into
    sprintf(g_buffer_send, "server: client %d just arrived\n", g_clients[client_fd].id);
    // 5.6 the other users are told that a new client has arrived.
    broadcast(client_fd, g_buffer_send);
}

static int  receive_client_message(int client_fd)
{
    int bytes_read;

    // 6.1 recv reads whatever has arrived (part of a message or several)
    // and stores it in a buffer.
    // The 1024th character is reserved by subtracting 1, to make sure
    // the final null can be added.
    bytes_read = recv(client_fd, g_buffer_read, sizeof(g_buffer_read) - 1, 0);
    // 6.2 0 means the client has disconnected, -1 an error: both are treated
    // as a disconnection. If something was read, we add the final null.
    if (bytes_read <= 0)
        return (0);
    g_buffer_read[bytes_read] = '\0';
    // 6.3 what was received is appended to the client's existing buffer
    // str_join is given in the base main. if join fails, the string is NULL.
    g_clients[client_fd].buffer = str_join(g_clients[client_fd].buffer, g_buffer_read);
    if (g_clients[client_fd].buffer == NULL)
        fatal_error();
    return (1);
}

static void send_client_message(int client_fd)
{
    int     ready;
    char    *message;

    // 6.4 since the buffer may contain newlines or be incomplete
    // we have to use extract_message, which gives us the lines already split
    // like a get_next_line.
    while (1)
    {
        // Ready gives us a number that works as the message status.
        ready = extract_message(&g_clients[client_fd].buffer, &message);
        // If it is negative, memory allocation failed, so we call fatal_error
        if (ready < 0)
            fatal_error();
        // If it is 0, there is no full line left (a piece without \n may remain)
        if (ready == 0)
            break ;
        // 6.5 send the prefix saying which user is sending
        // g_buffer_send is used as a helper to hold the sprintf output
        sprintf(g_buffer_send, "client %d: ", g_clients[client_fd].id);
        broadcast(client_fd, g_buffer_send);
        // 6.6 then the line itself is sent. When done, we free message.
        broadcast(client_fd, message);
        free(message);
    }
}

static void remove_client(int client_fd)
{
    // 7.1 free any pending buffer
    free(g_clients[client_fd].buffer);
    g_clients[client_fd].buffer = NULL;
    // 7.2 remove it from the set to stop monitoring it
    FD_CLR(client_fd, &g_active_set);
    // 7.3 close the socket
    close(client_fd);
    // 7.4 tell the other users that it has left
    sprintf(g_buffer_send, "server: client %d just left\n", g_clients[client_fd].id);
    broadcast(client_fd, g_buffer_send);
}

int main( int argc, char **argv )
{
    // 1. If the number of arguments is wrong, return 1 and write Wrong number of arguments
    if (argc != 2)
    {
        write(2, "Wrong number of arguments\n", 26);
        return (1);
    }

    // 2. Create the server socket
    g_server_fd = create_server_socket(atoi(argv[1]));
    // 3. Prepare the sets and the main loop
    // 3.1 The max fd starts as the server fd
    //      then it is updated with the fds of the clients that join
    g_max_fd = g_server_fd;
    // 3.2 Empty g_active_set with FD_ZERO (the globals are already declared above)
    FD_ZERO(&g_active_set);
    // 3.3 add the server socket to g_active_set, so select tells us when a client connects
    FD_SET(g_server_fd, &g_active_set);
    // (for step 5) Initialize the id the next client will get
    // and the client list
    bzero(g_clients, sizeof(g_clients));
    g_next_id = 0;

    while (1)
    {
        // 3.4 SELECT: g_active_set holds the fds to watch. It is copied whole into
        // read_set and write_set, and select filters each copy: it leaves only
        // the fds ready to read / ready to write in this round
        g_read_set = g_active_set;
        g_write_set = g_active_set;
        if (select(g_max_fd + 1, &g_read_set, &g_write_set, 0, 0) < 0)
            fatal_error();
        // 4. Go through the ready fds
        // 4.1 We iterate until we reach the max fd in this round
        for(int fd = 0; fd <= g_max_fd; ++fd)
        {
            // 4.2 If the fd is in read_set, it is ready to read:
            // accept or recv can be called on it without blocking
            if (FD_ISSET(fd, &g_read_set))
            {
                // 5. if the fd that triggered is the server fd, there is a new client
                if (fd == g_server_fd)
                    add_client(g_server_fd);
                // 6. if the client has sent data, its full lines are sent to the other clients.
                else if (receive_client_message(fd))
                    send_client_message(fd);
                // 7. If recv returned 0 or less, the client has disconnected
                else
                    remove_client(fd);
            }
        }
    }
    return (0);
}
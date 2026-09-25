#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

// clients info struct (idx and buffer)
typedef struct s_client
{
	int idx;
	char *buffer; // recv buffer
} t_client;
// client info array
static t_client g_clients[FD_SETSIZE]; // 1024
// client sets
static fd_set g_active_set;
static fd_set g_read_set;
static fd_set g_write_set;
// state
static int g_max_fd; // max fd among all clients and server socket
static int g_next_idx; // client counter
static int g_server_fd; // server socket file descriptor
// buffers for sending and receiving messages
static char g_buffer_send[1024]; // for sprintf and send
static char g_buffer_recv[1024]; // for recv

static void fatal_error(void)
{
	write(2, "Fatal error\n", 12);
	exit(1);
}

/**
 * Extracts a complete message from the buffer.
 * A message is considered complete if it ends with a newline character.
 * If a complete message is found, it is returned in the 'message' parameter,
 * and the buffer is updated to remove the extracted message.
 * Returns 1 if a message was extracted, 0 if no complete message is available,
 * and -1 on memory allocation failure.
 * 
 * the message param is a pointer that will point to the extracted message if one is found.
 * The caller is responsible for freeing the extracted message.
 * And the buffer is reallocated to remove the extracted message.
 */
static int extract_message(char **buffer, char **message)
{
	char *next_buffer;
	int index;

	*message = NULL;
	if (*buffer == NULL)
		return (0);
	index = 0;
	while ((*buffer)[index])
	{
		if ((*buffer)[index] == '\n')
		{
			next_buffer = calloc(strlen(*buffer + index + 1) + 1, sizeof(char));
			if (next_buffer == NULL)
				return (-1);
			strcpy(next_buffer, *buffer + index + 1);
			*message = *buffer;
			(*message)[index + 1] = '\0';
			*buffer = next_buffer;
			return (1);
		}
		index++;
	}
	return (0);
}

/** 
 * check for NULL after using str_join to ensure memory allocation succeeded 
 * Don't forget to free the string after use.
 * */
static char *str_join(char *buffer, char *addition)
{
	char *new_buffer;
	int length;

	length = 0;
	if (buffer != NULL)
		length = strlen(buffer);
	new_buffer = malloc(length + strlen(addition) + 1);
	if (new_buffer == NULL)
		return (NULL);
	new_buffer[0] = '\0';
	if (buffer != NULL)
		strcat(new_buffer, buffer);
	free(buffer);
	strcat(new_buffer, addition);
	return (new_buffer);
}

static void broadcast(int sender_fd, char *message)
{
	int fd;
	// loop for broadcast
	for (fd = 0; fd <= g_max_fd; fd++)
	{
		if (fd != sender_fd && fd != g_server_fd
			&& FD_ISSET(fd, &g_active_set)
			&& FD_ISSET(fd, &g_write_set))
		{
			// a failed send here is not fatal: the client will show up as
			// disconnected (recv returning 0) on a later loop iteration
			send(fd, message, strlen(message), MSG_NOSIGNAL);
		}
	}
}

static void add_client(int server_fd)
{
	int client_fd;

	// accept. the last two parameters are set to NULL, meaning we don't care about the client's address information
	client_fd = accept(server_fd, NULL, NULL);
	if (client_fd < 0)
		fatal_error();
	// update global state
	FD_SET(client_fd, &g_active_set);
	g_clients[client_fd].idx = g_next_idx;
	g_clients[client_fd].buffer = NULL;
	if (client_fd > g_max_fd)
		g_max_fd = client_fd;
	g_next_idx++;
	// announce new client to all other clients
	sprintf(g_buffer_send, "server: client %d just arrived\n", g_clients[client_fd].idx);
	broadcast(client_fd, g_buffer_send);
}

static void remove_client(int client_fd)
{
	// clean client info
	free(g_clients[client_fd].buffer);
	g_clients[client_fd].buffer = NULL;
	// remove from active set and close socket
	FD_CLR(client_fd, &g_active_set);
	close(client_fd);
	// announce disconnection to all other clients
	sprintf(g_buffer_send, "server: client %d just left\n", g_clients[client_fd].idx);
	broadcast(client_fd, g_buffer_send);
}

static void forward_client_message(int client_fd)
{
	char *message;
	int ready;

	while (1) // run while there are messages to process
	{
		ready = extract_message(&g_clients[client_fd].buffer, &message);
		if (ready < 0)
			fatal_error();
		if (ready == 0) // nothing to broadcast or finished broadcasting
			break ;
		// broadcast prefix
		sprintf(g_buffer_send, "client %d: ", g_clients[client_fd].idx);
		broadcast(client_fd, g_buffer_send);
		// broadcast message
		broadcast(client_fd, message);
		free(message);
	}
}

/**
 * Receives a message from the client and updates the client's buffer.
 * Returns 1 if a message was successfully received and added to the client's buffer.
 * Returns 0 if the client disconnected successfully, so no message received.
 */
static int receive_client_message(int client_fd)
{
	int bytes_read;

	// read into g_buffer_recv
	// dont forget to reserve space for the null terminator
	bytes_read = recv(client_fd, g_buffer_recv, sizeof(g_buffer_recv) - 1, 0);
	// return -1: means error or client disconnected
	// return 0: means client disconnected successfully
	if (bytes_read <= 0)
	{
		remove_client(client_fd);
		return (0);
	}
	g_buffer_recv[bytes_read] = '\0';

	// update client buffer
	g_clients[client_fd].buffer = str_join(g_clients[client_fd].buffer, g_buffer_recv);
	if (g_clients[client_fd].buffer == NULL)
		fatal_error();
	return (1);
}

static int create_server_socket(int port)
{
	int server_fd;
	struct sockaddr_in address;
	// 1 socket
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0)
		fatal_error();
	// 2 bind
	bzero(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(2130706433); // 127.0.0.1
	address.sin_port = htons(port);
	if (bind(server_fd, (const struct sockaddr *)&address, sizeof(address)) < 0)
		fatal_error();
	// 3 listen
	if (listen(server_fd, SOMAXCONN) < 0) // 128
		fatal_error();
	return (server_fd);
}

int main(int argc, char **argv)
{
	// args
	if (argc != 2)
	{
		write(2, "Wrong number of arguments\n", 26);
		return (1);
	}	
	// INIT global state
	bzero(g_clients, sizeof(g_clients));
	FD_ZERO(&g_active_set);
	g_server_fd = create_server_socket(atoi(argv[1]));
	g_max_fd = g_server_fd;
	g_next_idx = 0;
	// add server fd to active set
	FD_SET(g_server_fd, &g_active_set);

	// MAIN LOOP
	int fd;
	while (1)
	{
		// update with active set
		g_read_set = g_active_set;
		g_write_set = g_active_set;
		// update with select
		if (select(g_max_fd + 1, &g_read_set, &g_write_set, NULL, NULL) < 0)
			fatal_error();
		// fd loop (g_max_fd inclusive)
		for (fd = 0; fd <= g_max_fd; fd++)
		{
			// just check for readability
			if (FD_ISSET(fd, &g_read_set))
			{
				if (fd == g_server_fd)
					add_client(g_server_fd);
				else {
					if (receive_client_message(fd))
						forward_client_message(fd);
				}
			}
		}
	}
	return (0);
}
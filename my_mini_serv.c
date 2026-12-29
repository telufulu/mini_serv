#include <unistd.h>     // write, exit
#include <sys/socket.h> //sockaddress_in
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>    // bzero
#include <netinet/in.h> // sockaddr_in
#include <sys/select.h>
#include <string.h>

//step 2
static int  g_server_fd;
//step 3
static fd_set   g_active_set;
static fd_set   g_read_set;
static fd_set   g_write_set;
// step 4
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

size_t  ft_strlen(char *s)
{
    size_t  i = 0;

    while (s && s[i])
        ++i;
    return (i);
}

// 2. Crear el socket del servidor. Necesita el puerto dado por el user
static int  create_server_socket( int port )
{
    int                 server_fd;
    struct sockaddr_in  address;
    
    // 2.1 socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);    // dado en el original
    if (server_fd < 0)
        fatal_error();  // 2.2 crear fatal error
    // 2.3 usar el código original haciendo htons con port. Inicializar address antes.
    bzero(&address, sizeof(address));
    address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(2130706433); // 127.0.0.1
	address.sin_port = htons(port);
    // 2.4 bind original. servaddrs es address. MENOR QUE 0 EN TODOS LOS IF
    if ((bind(server_fd, (const struct sockaddr *)&address, sizeof(address))) < 0)
        fatal_error();
    // 2.5 listen con SOMAXCONN < 0
    if (listen(server_fd, SOMAXCONN) < 0)
        fatal_error();
    return (server_fd);
}

static void broadcast(int sender_fd, char *message)
{
    // 5.7 se iteran todos los fd y se manda el mensaje mientras no sea el sender
    for(int fd = 0; fd <= g_max_fd; ++fd)
    {
        // no se manda al servidor y hay que comprobar que está en los sets
        if (fd != sender_fd && fd != g_server_fd
            && FD_ISSET(fd, &g_active_set)
            && FD_ISSET(fd, &g_write_set))
            send(fd, message, ft_strlen(message), MSG_NOSIGNAL);
    }
}

static void add_client(int server_fd)
{
    int client_fd;

    // 5.1 aceptar el cliente y obtener su fd
    client_fd = accept(server_fd, 0, 0);
    if (client_fd < 0)
        fatal_error();
    // 5.2 añadir el cliente al set de fd monitorizados
    FD_SET(client_fd, &g_active_set);
    // 5.3 Hay que guardar el cliente con un id que no es lo mismo que el fd.
    // También tiene que tener un espacio de buffer para su mensaje.
    // Por esto, hace falta guardar los clientes en una estructura y llevar la cuenta
    // de cual fue el último id asignado (g_next_id)
    g_clients[client_fd].id = g_next_id++;
    g_clients[client_fd].buffer = NULL;
    // 5.4 si el fd del cliente es mayor que el número máximo de fd, hay que aumentar la global
    if (client_fd > g_max_fd)
        g_max_fd = client_fd;
    // 5.5 se crea el mensaje de nuevo cliente con sprintf.
    // sprintf necesita un buffer para escribir el mensaje
    sprintf(g_buffer_send, "server: client %d just arrived\n", g_clients[client_fd].id);
    // 5.6 se avisa al resto de usuarios que ha entrado un cliente nuevo.
    broadcast(client_fd, g_buffer_send);
}

static int  receive_client_message(int client_fd)
{
    int bytes_read;

    // 6.1 recv lee el mensaje enviado y lo guarda en un buffer.
    // Se reserva el caracter 1024 al restar 1 para asegurar que se puede
    // poner el null final.
    bytes_read = recv(client_fd, g_buffer_read, sizeof(g_buffer_read) - 1, 0);
    // 6.2 si no se ha leído nada, es que se ha desconectado. Si hay algo, ponemos
    // el null final.
    if (bytes_read <= 0)
        return (0);
    g_buffer_read[bytes_read] = '\0';
    // 6.3 se añade el mensaje que se quiere enviar en el cliente al buffer existente
    // str_join viene dado en el main base. si join falla, la cadena queda NULL.
    g_clients[client_fd].buffer = str_join(g_clients[client_fd].buffer, g_buffer_read);
    if (g_clients[client_fd].buffer == NULL)
        fatal_error();
    return (1);
}

static void send_client_message(int client_fd)
{
    int     ready;
    char    *message;

    // 6.7 como el buffer puede tener saltos de línea o estar incompleto
    // tenemos que usar el extract_message que nos manda las líneas ya troceadas
    // como un get_next_line.
    while (1)
    {
        // Ready nos da un número a modo de estado del mensaje.
        ready = extract_message(&g_clients[client_fd].buffer, &message);
        // Si es negativo, ha habido un fatal_error
        if (ready < 0)
            fatal_error();
        // Si es 0 es que no queda nada por enviar
        if (ready == 0)
            break ;
        // 6.8 hay que mandar el mensaje prefijo de quien es el usuario que envia
        // Se usa g_buffer_send como auxiliar para guardar el sprintf
        sprintf(g_buffer_send, "client %d: ", g_clients[client_fd].id);
        broadcast(client_fd, g_buffer_send);
        // 6.9 luego, se manda el mensaje como tal. Al acabar, liberamos message.
        broadcast(client_fd, message);
        free(message);
    }
}

static void remove_client(int client_fd)
{
    // 7.1 se libera cualquier buffer pendiente
    free(g_clients[client_fd].buffer);
    g_clients[client_fd].buffer = NULL;
    // 7.2 se elimina del set para dejar de monitorizarlo
    FD_CLR(client_fd, &g_active_set);
    // 7.3 se cierra el socket
    close(client_fd);
    // 7.4 se avisa a todos los usuarios de su salida
    sprintf(g_buffer_send, "server: client %d just left\n", g_clients[client_fd].id);
    broadcast(client_fd, g_buffer_send);
}

int main( int argc, char **argv )
{
    // 1. Si el número de argumentos no es correcto, devuelve 1 y escribe Wrong number of arguments
    if (argc != 2)
    {
        write(2, "Wrong number of arguments\n", 26);
        return (1);
    }

    // 2. Crear el socket del servidor
    g_server_fd = create_server_socket(atoi(argv[1]));
    // 3. Loop principal
    // 3.1 El número máximo de fd empieza con el fd del servidor
    //      luego se actualiza según los fd de los clientes que van entrando
    g_max_fd = g_server_fd;
    // 3.2 Inicializar g_active_set con FD_ZERO y crear las globales de read y write
    FD_ZERO(&g_active_set);
    // 3.3 g_active_set debe añadir el socket del servidor
    FD_SET(g_server_fd, &g_active_set);
    // (para el step 5) Hay que inicializar la global que cuenta el último id de cliente
    // y la lista de clientes
    bzero(g_clients, sizeof(g_clients));
    g_next_id = 0;

    while (1)
    {
        // 3.4 SELECT: g_active_set guarda los fd a vigilar pero select va a definir
        // quienes son los de lectura y escritura
        g_read_set = g_active_set;
        g_write_set = g_active_set;
        if (select(g_max_fd + 1, &g_read_set, &g_write_set, 0, 0) < 0)
            fatal_error();
        // 4. Bucle para ejecutar según el cambio que ha habido
        // 4.1 Iteramos hasta que se llega al máximo de fd en esta vuelta
        for(int fd = 0; fd <= g_max_fd; ++fd)
        {
            // 4.2 Si el fd tiene algún evento nuevo está en read, es decir,
            // hay que leer algo de el
            if (FD_ISSET(fd, &g_read_set))
            {
                // 5. si el fd que hacer trigger es el fd del servidor, hay un cliente nuevo
                if (fd == g_server_fd)
                    add_client(g_server_fd);
                // 6. si el cliente ha mandado un mensaje y se manda al resto de clientes.
                else if (receive_client_message(fd))
                    send_client_message(fd);
                // 7. Si no se ha recivido mensaje del cliente es que se ha desconectado
                else
                    remove_client(fd);
            }
        }
    }
    return (0);
}
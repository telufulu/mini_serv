[🇬🇧 English](step-by-step.en.md) · [🇪🇸 Español](step-by-step.es.md)

# mini_serv paso a paso

Esta guía explica [mini_serv_commented.c](../mini_serv_commented.c) siguiendo la numeración de sus comentarios. Es el mismo código que [mini_serv.c](../mini_serv.c), con comentarios. Usa `main()` como receta principal: cada vez que `main` llama a una función, la guía entra en ella y luego vuelve.

Además de explicar qué hace cada paso, recoge las dudas y los errores que aparecieron mientras aprendía la solución. Están marcados como **Duda** y **Error típico**.

## Índice

- [La idea general](#la-idea-general)
- [Includes y variables globales](#includes-y-variables-globales)
- [Funciones dadas: extract_message y str_join](#funciones-dadas-extract_message-y-str_join)
- [1. Comprobar los argumentos](#1-comprobar-los-argumentos)
- [2. Crear el socket del servidor](#2-crear-el-socket-del-servidor)
- [3. Preparar los sets y el bucle principal](#3-preparar-los-sets-y-el-bucle-principal)
- [4. Recorrer los fd listos](#4-recorrer-los-fd-listos)
- [5. Un cliente nuevo: add_client y broadcast](#5-un-cliente-nuevo-add_client-y-broadcast)
- [6. Un cliente manda datos: receive y send](#6-un-cliente-manda-datos-receive-y-send)
- [7. Un cliente se va: remove_client](#7-un-cliente-se-va-remove_client)
- [Resumen de una vuelta del bucle](#resumen-de-una-vuelta-del-bucle)
- [Antes de entregar](#antes-de-entregar)

## La idea general

`mini_serv` es un chat. Los clientes no hablan entre ellos directamente: cada uno abre **una sola conexión, con el servidor**.

```
cliente 0 ──┐
cliente 1 ──┼── servidor
cliente 2 ──┘
```

Cuando el cliente 1 escribe algo, el mensaje llega solo al servidor. El servidor le pone `client 1: ` delante de cada línea y lo reenvía por la conexión de cada uno de los demás clientes. El servidor también genera sus propios avisos, que no escribe ningún cliente:

- `server: client %d just arrived\n` cuando alguien entra
- `server: client %d just left\n` cuando alguien se va

Quien envía un mensaje, o quien entra o sale, no recibe su propio aviso. Todo lo demás les llega a todos los demás clientes.

**El reto técnico** es atender a muchos clientes desde un solo proceso, sin hilos y sin bloquearse nunca. Para eso está `select`: le preguntas qué conexiones están listas y solo trabajas con esas.

## Includes y variables globales

**Includes.** `struct sockaddr_in`, `htons` y `htonl` están en `<netinet/in.h>`. `socket`, `bind`, `listen`, `accept`, `send` y `recv` están en `<sys/socket.h>`. El `main.c` que entregan con el subject ya incluye los dos. Además hacen falta:

- `<stdlib.h>` para `exit`, `atoi`, `malloc`, `calloc` y `free`
- `<string.h>` para `strlen`, `strcpy` y `strcat`
- `<stdio.h>` para `sprintf`
- `<unistd.h>` para `write` y `close`

**Error típico.** Olvidar `<string.h>`. En macOS puede compilar igualmente, pero en el Linux del examen `-Werror` lo convierte en un error.

**Variables globales.** Todo el programa comparte el mismo estado, así que se guarda en globales:

```c
static int      g_server_fd;     // fd del socket del servidor
static fd_set   g_active_set;    // todos los fd que vigilo
static fd_set   g_read_set;      // copia para select: listos para leer
static fd_set   g_write_set;     // copia para select: listos para escribir
static int      g_max_fd;        // el fd más alto abierto
static int      g_next_id;       // id que recibirá el próximo cliente
static t_clients g_clients[FD_SETSIZE];
static char     g_buffer_send[FD_SETSIZE];  // para sprintf antes de enviar
static char     g_buffer_read[FD_SETSIZE];  // para recv
```

Cada una se explica en el paso donde se usa por primera vez.

## Funciones dadas: extract_message y str_join

Las dos vienen en el `main.c` del subject y se copian tal cual:

- **`str_join(buf, add)`** crea un string nuevo con `buf` seguido de `add`, libera el `buf` antiguo y devuelve el nuevo. Si falla la reserva de memoria, devuelve `NULL`.
- **`extract_message(&buf, &msg)`** busca el primer `\n` en `buf`. Si lo encuentra, deja en `msg` la primera línea (con su `\n`), deja en `buf` el resto y devuelve 1. Si no hay ningún `\n`, devuelve 0. Si falla la reserva de memoria, devuelve -1. Funciona como un `get_next_line` sobre un buffer.

`msg` apunta a memoria reservada, así que quien la usa tiene que hacer `free(msg)` después.

## 1. Comprobar los argumentos

Lo primero de `main` es comprobar los argumentos. Sin `argv[1]` no hay puerto al que hacer `bind`, así que esto va antes de crear el socket.

```c
if (argc != 2)
{
    write(2, "Wrong number of arguments\n", 26);
    return (1);
}
```

`argc != 2` cubre los dos casos: que no haya argumento y que haya demasiados.

## 2. Crear el socket del servidor

`create_server_socket(atoi(argv[1]))` crea el socket del servidor y lo deja escuchando. Devuelve su fd, que se guarda en `g_server_fd`.

- **2.1 `socket`.** `socket(AF_INET, SOCK_STREAM, 0)` crea un socket TCP sobre IPv4 y devuelve su fd.
- **2.2 `fatal_error`.** Si cualquier llamada al sistema falla antes de empezar a aceptar conexiones, el subject pide `"Fatal error\n"` en stderr y salir con 1. Todas estas funciones devuelven un valor **menor que 0** cuando fallan.
- **2.3 La dirección.** Se pone a cero la estructura con `bzero` y se rellena: familia `AF_INET`, IP `127.0.0.1` (`2130706433` en número) y el puerto. `htonl` y `htons` convierten los números al orden de bytes que usa la red.
- **2.4 `bind`.** Asocia el socket a esa IP y ese puerto.
- **2.5 `listen`.** Lo pone a escuchar. `SOMAXCONN` es el tamaño máximo de la cola de conexiones pendientes.

**Error típico.** `bzero(&address, sizeof(&address))`. `&address` es un puntero y su `sizeof` mide 8 bytes, pero la estructura mide 16. Así solo se pone a cero la mitad. Tiene que ser `sizeof(address)`.

**Error típico.** `write(2, "Fatal error\n", 13)`. `"Fatal error\n"` tiene 12 caracteres. Con 13 también se escribe el `\0` final, y el tester compara la salida exacta.

## 3. Preparar los sets y el bucle principal

### Qué es un `fd_set`

**Duda: ¿`fd_set` es la variable que guarda los fd a vigilar?** No exactamente. `fd_set` es el **tipo**. Las variables son `g_active_set`, `g_read_set` y `g_write_set`.

Un `fd_set` es como una fila de 1024 casillas (`FD_SETSIZE`), una por cada número de fd, que pueden estar marcadas o no:

```
fd:      0  1  2  3  4  5  6 ...
marca:   0  0  0  1  1  0  1 ...   → los fd 3, 4 y 6 están en el set
```

Se maneja con cuatro macros:

- `FD_ZERO(&set)` desmarca todas las casillas
- `FD_SET(fd, &set)` marca la casilla de `fd`
- `FD_CLR(fd, &set)` la desmarca
- `FD_ISSET(fd, &set)` pregunta si está marcada

### 3.1 `g_max_fd`

`g_max_fd` guarda el número de fd más alto que está abierto. Empieza con el fd del servidor y se actualiza cuando entra un cliente (paso 5.4). Sirve para dos cosas:

- `select(g_max_fd + 1, ...)`: el primer argumento de `select` le dice hasta qué fd mirar
- `for (fd = 0; fd <= g_max_fd; ++fd)`: hasta dónde recorrer los fd

### 3.2 y 3.3 Vaciar el set y añadir el servidor

```c
FD_ZERO(&g_active_set);
FD_SET(g_server_fd, &g_active_set);
```

`FD_ZERO` vacía `g_active_set`. No crea las variables: esas ya están declaradas arriba como globales.

Después hay que añadir el socket del servidor a `g_active_set`. **El servidor sirve para detectar clientes nuevos**: cuando alguien se conecta, `select` marca el fd del servidor como listo para leer.

**Error típico.** No añadir el servidor. `select` no vigila nada y el programa se queda esperando para siempre, sin aceptar a nadie.

**Error típico.** Hacer el `FD_SET` del servidor antes del `FD_ZERO`, por ejemplo dentro de `create_server_socket`. El `FD_ZERO` posterior lo borra. El orden correcto es `FD_ZERO` y después `FD_SET`.

También se inicializa el estado de los clientes: `bzero(g_clients, sizeof(g_clients))` y `g_next_id = 0`.

### 3.4 `select`

Cada vuelta del bucle empieza así:

```c
g_read_set = g_active_set;
g_write_set = g_active_set;
if (select(g_max_fd + 1, &g_read_set, &g_write_set, 0, 0) < 0)
    fatal_error();
```

El programa se queda parado en `select` hasta que pase algo. Al volver, en `g_read_set` solo quedan los fd que tienen algo para leer, y en `g_write_set` solo los que se pueden escribir sin bloquear.

**Duda: ¿por qué se copia `g_active_set` en cada vuelta?** Porque `select` **modifica los sets que recibe**. Los usa a la vez como entrada y como salida:

- **Entrada:** lo que está marcado al llamar significa «pregúntame por estos fd»
- **Salida:** lo que queda marcado al volver significa «de esos, estos están listos»

`select` solo puede desmarcar, nunca marca un fd nuevo. Si le pasaras `g_active_set` directamente, después de una vuelta solo quedarían los fd que estaban listos, y perderías al servidor y a los demás clientes para la siguiente.

```
g_active_set:   3 4 5              (la lista maestra, select nunca la toca)
   │ copia
   ▼
g_read_set:     3 4 5   → select → 4      «el 4 tiene datos»
g_write_set:    3 4 5   → select → 4 5    «al 4 y al 5 se les puede escribir»
```

**Duda: ¿por qué hacen falta dos copias, una de lectura y otra de escritura?** Porque a `select` se le hacen dos preguntas distintas, y cada set guarda una respuesta:

| Set | Pregunta | Para qué se usa |
|---|---|---|
| `g_read_set` | ¿Quién tiene algo para leer? | Saber a quién hacer `accept` o `recv` sin bloquear |
| `g_write_set` | ¿A quién puedo escribir sin bloquear? | Saber a quién hacer `send` en `broadcast` |

Con una sola copia, las dos respuestas se escribirían encima del mismo set y no se podrían distinguir.

**Duda: ¿`select` divide los fd entre los de lectura y los de escritura?** No. No existen fd «de lectura» y fd «de escritura» como tipos fijos. Las dos copias empiezan con todos los fd, y `select` **filtra** cada una por separado. Un mismo fd puede quedar en los dos sets, en uno o en ninguno, y eso cambia de una vuelta a otra.

## 4. Recorrer los fd listos

```c
for (int fd = 0; fd <= g_max_fd; ++fd)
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
```

- **4.1** El `for` recorre todos los fd hasta `g_max_fd`. Da igual escribir `++fd` o `fd++`: la tercera parte del `for` se ejecuta al final de cada vuelta y su valor se descarta.
- **4.2** `FD_ISSET(fd, &g_read_set)` pregunta si `select` marcó ese fd como **listo para leer**, es decir, si se puede hacer `accept` o `recv` con él sin bloquearse.

«Listo para leer» significa algo distinto según de qué fd se trate:

| fd | Qué significa que esté listo | Qué se hace |
|---|---|---|
| El del servidor | Hay un cliente nuevo esperando | `add_client`, paso 5 |
| El de un cliente | Ha mandado datos **o** se ha desconectado | `receive_client_message`, paso 6, que averigua cuál de las dos |

**Error típico.** Preguntar a `g_active_set` en vez de a `g_read_set`, u olvidar la llamada a `select`. En los dos casos todos los fd parecen listos en cada vuelta, `accept` o `recv` se bloquean y el servidor se queda colgado.

**Error típico.** `FD_ISSET(fd, g_read_set)` sin `&`. Las macros reciben un puntero al set.

**Decisión: `remove_client` va en `main`.** En la solución original, `receive_client_message` llama a `remove_client` por dentro. Aquí lo devuelve con un 0 y es `main` quien decide, para que los tres casos se vean juntos en la receta: cliente nuevo, cliente que manda datos y cliente que se va. Hay que elegir una de las dos formas, nunca las dos a la vez, o se haría `close` y `free` dos veces del mismo cliente.

## 5. Un cliente nuevo: add_client y broadcast

### Por qué los clientes van en una estructura

**Duda: ¿no basta con saber qué fd están en `g_active_set`?** Para saber quién está conectado, sí. Pero un `fd_set` solo guarda sí o no por cada fd, y de cada cliente hacen falta otros dos datos:

- **Su id.** El id no es el fd. Los id empiezan en 0, y los fd de los clientes en 4 o 5 (el 0, el 1 y el 2 son la entrada y salidas estándar, y el 3 suele ser el servidor). Además, `accept` reutiliza los fd libres, mientras que los id nunca se repiten.
- **Su buffer.** Los mensajes pueden llegar a trozos, y cada cliente necesita su propio sitio donde guardar lo recibido hasta que llegue el `\n`.

```
entra un cliente → fd 4, id 0
entra un cliente → fd 5, id 1
se va el id 0    → el fd 4 queda libre
entra un cliente → fd 4 otra vez, pero id 2
```

Por eso hay un array indexado por fd:

```c
typedef struct s_clients
{
    int     id;      // id del cliente
    char    *buffer; // lo recibido que aún no forma una línea completa
}   t_clients;

static t_clients g_clients[FD_SETSIZE];
```

Es como una agenda de 1024 páginas, una por número de fd. `g_active_set` dice qué páginas están ocupadas, y `g_clients[fd]` es lo que está escrito en cada una.

### Los pasos de `add_client`

- **5.1** `accept(server_fd, 0, 0)` acepta la conexión y devuelve el fd del cliente nuevo. Los dos `0` indican que no interesa la dirección del cliente.
- **5.2** `FD_SET(client_fd, &g_active_set)` lo añade a la lista de fd vigilados.
- **5.3** Se le asigna el id y un buffer vacío:
  ```c
  g_clients[client_fd].id = g_next_id++;
  g_clients[client_fd].buffer = NULL;
  ```
- **5.4** Si su fd es mayor que `g_max_fd`, pasa a ser el nuevo máximo.
- **5.5** `sprintf` escribe el aviso en `g_buffer_send`.
- **5.6** `broadcast` lo envía a todos los demás.

**Error típico.** Asignar «el primer id disponible». El subject dice que cada cliente recibe «el id del último cliente + 1». `g_next_id` es un contador que **solo sube**. Lo que se reutiliza es el fd, no el id.

**Error típico.** Olvidar el paso 5.4. Los clientes nuevos tendrán fd mayores que el máximo, el `for` nunca llegará a ellos y nunca se leerá lo que manden.

**Error típico.** Olvidar el `\n` de `"server: client %d just arrived\n"`. El tester compara el texto exacto.

**Duda: ¿cómo se actualiza `g_max_fd` cuando un cliente se va?** No se actualiza, y no hace falta. `accept` siempre da el fd libre más bajo, así que reutiliza los huecos. Y los bucles hasta `g_max_fd` comprueban `FD_ISSET`, así que los fd cerrados se saltan.

```
servidor            → fd 3   g_max_fd = 3
entra un cliente    → fd 4   g_max_fd = 4
entra un cliente    → fd 5   g_max_fd = 5
se va el del fd 4   →        g_max_fd sigue en 5
entra un cliente    → fd 4   (4 > 5, no)  g_max_fd sigue en 5
```

### 5.7 `broadcast`

`broadcast(sender_fd, message)` envía `message` a todos los clientes menos a `sender_fd`. Recorre todos los fd y solo envía si se cumplen cuatro condiciones:

```c
if (fd != sender_fd && fd != g_server_fd
    && FD_ISSET(fd, &g_active_set)
    && FD_ISSET(fd, &g_write_set))
    send(fd, message, strlen(message), MSG_NOSIGNAL);
```

- No es quien envía
- No es el servidor, que no es un cliente
- Está en `g_active_set`, es decir, sigue conectado
- Está en `g_write_set`, es decir, se le puede escribir sin bloquear

**Duda: ¿no sobra comprobar `g_active_set`, si `g_write_set` es una copia suya?** No sobra. `g_write_set` es una **foto del momento en que volvió `select`**, y `g_active_set` es **el estado actual**. Dentro de la misma vuelta del `for` puede irse un cliente:

1. `select` marca 4, 5 y 6 en `g_write_set`
2. El fd 4 se ha ido: `remove_client(4)` hace `FD_CLR` y `close`
3. El fd 5 también se ha ido: `remove_client(5)` hace `broadcast`. El 4 **sigue marcado en `g_write_set`**, pero ya no está en `g_active_set`

Sin esa comprobación se haría `send` a un fd ya cerrado.

**Por qué `g_write_set` importa.** El subject dice que el programa no puede bloquearse y que, si un cliente no lee, no se le puede desconectar. Si un cliente no lee, su buffer se llena y un `send` hacia él se quedaría bloqueado, congelando todo el servidor. Con `g_write_set`, a ese cliente simplemente no se le envía en esa vuelta. La contrapartida es que esos mensajes se pierden para él, pero el subject solo pide no desconectarlo.

**`MSG_NOSIGNAL`** evita que el programa muera por la señal `SIGPIPE` si se escribe a un cliente que acaba de cerrar la conexión.

**Orden en el archivo.** `broadcast` se usa en `add_client`, así que tiene que estar escrita **encima** de ella. Si no, el compilador no la conoce.

## 6. Un cliente manda datos: receive y send

### 6.1 a 6.3 `receive_client_message`

```c
bytes_read = recv(client_fd, g_buffer_read, sizeof(g_buffer_read) - 1, 0);
if (bytes_read <= 0)
    return (0);
g_buffer_read[bytes_read] = '\0';
g_clients[client_fd].buffer = str_join(g_clients[client_fd].buffer, g_buffer_read);
if (g_clients[client_fd].buffer == NULL)
    fatal_error();
return (1);
```

- **6.1** `recv` lee lo que ha llegado y lo guarda en `g_buffer_read`.
- **6.2** Si devuelve 0 o menos, el cliente se ha desconectado y la función devuelve 0. Si no, se pone el `\0` final.
- **6.3** `str_join` añade lo recibido al final del buffer del cliente. Si falla, no hay memoria y se sale con `fatal_error`.

**Duda: ¿por qué `sizeof(g_buffer_read) - 1`?** Para dejar sitio al `\0`. `recv` copia bytes tal cual y no añade el `\0` final. Después se usan funciones de strings (`strlen` y `strcat` dentro de `str_join`), que leen hasta encontrar un `\0`. Si llegaran 1024 bytes y no se hubiera restado 1, `g_buffer_read[1024] = '\0'` escribiría fuera del array, cuyas posiciones válidas van de 0 a 1023.

Es como una caja de 1024 huecos: se le pide a `recv` que llene como mucho 1023, y el último se guarda para el tapón `\0`.

**Error típico.** El `- 1` va en el buffer de **recepción**, no en el de envío. Y conviene no usar `g_buffer_send` para el `recv`: funciona, pero mezcla los dos usos y deja `g_buffer_read` sin usar, algo que `-Werror` convierte en un error.

### 6.4 a 6.6 `send_client_message`

**Duda: si el mensaje ya está en el buffer, ¿por qué no se envía directamente?** Porque el subject pide `"client %d: "` delante de **cada línea**, y en el buffer puede haber varias líneas juntas y, además, un trozo sin terminar.

Con el buffer `"hola\nque tal\nparcial"`, enviarlo tal cual daría:

```
client 1: hola
que tal
parcial          ← sin prefijo en la segunda línea, y «parcial» aún no ha terminado
```

Lo correcto es:

```
client 1: hola
client 1: que tal
```

y que `"parcial"` se quede guardado hasta que llegue su `\n`.

Por eso hay un bucle que va sacando líneas completas con `extract_message`:

| Vuelta | `extract_message` saca | Se envía | Queda en el buffer |
|---|---|---|---|
| 1 | `"hola\n"` | `client 1: ` + `hola\n` | `"que tal\nparcial"` |
| 2 | `"que tal\n"` | `client 1: ` + `que tal\n` | `"parcial"` |
| 3 | nada, devuelve 0 | — | `"parcial"`, y `break` |

Hace falta un bucle porque no se sabe de antemano cuántas líneas completas hay: puede haber 0, 1 o 50.

- **6.4** `extract_message` devuelve -1 si falla la memoria (`fatal_error`), 0 si no queda ninguna línea completa (`break`) y 1 si ha sacado una.
- **6.5** `sprintf` escribe el prefijo `client %d: ` en `g_buffer_send`, y `broadcast` lo envía.
- **6.6** `broadcast` envía la línea, y después se hace `free(message)`.

**Duda: ¿por qué dos `broadcast` y no uno?** Uno envía el prefijo y el otro la línea. Juntarlos obligaría a copiar los dos en un mismo buffer, y la línea puede medir cualquier cosa: un cliente puede mandar 5000 caracteres antes del `\n`. `sprintf(g_buffer_send, "client %d: %s", id, message)` en un buffer de 1024 se saldría del array.

El cliente no nota que van en dos envíos. TCP es un flujo de bytes, no de paquetes separados: en la pantalla de `nc` se ve `client 1: hola` igual. Es como mandar una carta en dos sobres seguidos por un tubo: quien la recibe solo ve el texto que va saliendo.

## 7. Un cliente se va: remove_client

- **7.1** `free` del buffer del cliente, por si quedaba un trozo sin `\n`, y se pone a `NULL`.
- **7.2** `FD_CLR(client_fd, &g_active_set)` lo quita de la lista de fd vigilados.
- **7.3** `close(client_fd)` cierra el socket. Sin esto habría una fuga de fd, que el subject prohíbe.
- **7.4** Se avisa a los demás con `"server: client %d just left\n"`.

El id se lee de `g_clients[client_fd].id` después del `close`, y eso funciona porque `close` cierra el fd pero no toca el array.

Si quedaba un trozo sin `\n` en el buffer, se descarta sin enviarlo. El `main.c` del subject hace lo mismo.

## Resumen de una vuelta del bucle

1. Copiar `g_active_set` en `g_read_set` y `g_write_set`
2. `select` espera y deja en cada copia solo los fd listos
3. Para cada fd listo para leer:
   - si es el servidor, hay un cliente nuevo: `add_client`
   - si es un cliente y `recv` devuelve 0, se ha ido: `remove_client`
   - si es un cliente y han llegado datos: `send_client_message` reenvía las líneas completas
4. Volver a empezar

## Antes de entregar

- **El nombre del archivo.** El subject espera `mini_serv.c`. En este repositorio esa es la versión limpia, y `mini_serv_commented.c` es la versión comentada para estudiar.
- **Sin `#define`.** El subject lo prohíbe.
- **Solo funciones permitidas.** `strlen` está permitida, así que no hace falta una función propia como `ft_strlen`.
- **Las pruebas.** `python3 test/test_mini_serv.py` compila la solución con `-Wall -Wextra -Werror` y comprueba el comportamiento con clientes reales. Las fugas se comprueban aparte, con `valgrind` en Linux.
- **Un detalle de rendimiento.** Como todos los clientes están en `g_write_set`, casi siempre hay alguno listo para escribir, y `select` vuelve al momento. El bucle gira sin parar y usa mucha CPU. Funciona y el tester lo acepta, pero conviene saberlo.

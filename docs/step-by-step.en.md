[🇬🇧 English](step-by-step.en.md) · [🇪🇸 Español](step-by-step.es.md)

# mini_serv step by step

This guide explains [mini_serv_commented.c](../mini_serv_commented.c) following the numbering of its comments. It is the same code as [mini_serv.c](../mini_serv.c), with comments. It uses `main()` as the main recipe: whenever `main` calls a function, the guide steps into it and then comes back.

Besides explaining what each step does, it collects the questions and mistakes that came up while I was learning the solution. They are marked as **Question** and **Common mistake**.

## Table of Contents

- [The big picture](#the-big-picture)
- [Includes and global variables](#includes-and-global-variables)
- [Given functions: extract_message and str_join](#given-functions-extract_message-and-str_join)
- [1. Check the arguments](#1-check-the-arguments)
- [2. Create the server socket](#2-create-the-server-socket)
- [3. Prepare the sets and the main loop](#3-prepare-the-sets-and-the-main-loop)
- [4. Go through the ready fds](#4-go-through-the-ready-fds)
- [5. A new client: add_client and broadcast](#5-a-new-client-add_client-and-broadcast)
- [6. A client sends data: receive and send](#6-a-client-sends-data-receive-and-send)
- [7. A client leaves: remove_client](#7-a-client-leaves-remove_client)
- [One loop iteration in short](#one-loop-iteration-in-short)
- [Before handing it in](#before-handing-it-in)

## The big picture

`mini_serv` is a chat. Clients do not talk to each other directly: each one opens **a single connection, to the server**.

```
client 0 ──┐
client 1 ──┼── server
client 2 ──┘
```

When client 1 writes something, the message only reaches the server. The server puts `client 1: ` before each line and relays it through the connection of every other client. The server also generates its own notices, which no client writes:

- `server: client %d just arrived\n` when someone joins
- `server: client %d just left\n` when someone leaves

Whoever sends a message, joins or leaves does not get their own notice. Everything else reaches every other client.

**The technical challenge** is to serve many clients from a single process, without threads and without ever blocking. That is what `select` is for: you ask it which connections are ready and only work with those.

## Includes and global variables

**Includes.** `struct sockaddr_in`, `htons` and `htonl` live in `<netinet/in.h>`. `socket`, `bind`, `listen`, `accept`, `send` and `recv` live in `<sys/socket.h>`. The `main.c` given with the subject already includes both. You also need:

- `<stdlib.h>` for `exit`, `atoi`, `malloc`, `calloc` and `free`
- `<string.h>` for `strlen`, `strcpy` and `strcat`
- `<stdio.h>` for `sprintf`
- `<unistd.h>` for `write` and `close`

**Common mistake.** Forgetting `<string.h>`. On macOS it may still compile, but on the exam's Linux `-Werror` turns it into an error.

**Global variables.** The whole program shares the same state, so it is kept in globals:

```c
static int      g_server_fd;     // server socket fd
static fd_set   g_active_set;    // every fd I watch
static fd_set   g_read_set;      // copy for select: ready to read
static fd_set   g_write_set;     // copy for select: ready to write
static int      g_max_fd;        // highest open fd
static int      g_next_id;       // id the next client will get
static t_clients g_clients[FD_SETSIZE];
static char     g_buffer_send[FD_SETSIZE];  // for sprintf before sending
static char     g_buffer_read[FD_SETSIZE];  // for recv
```

Each one is explained in the step where it is first used.

## Given functions: extract_message and str_join

Both come in the subject's `main.c` and are copied as they are:

- **`str_join(buf, add)`** builds a new string with `buf` followed by `add`, frees the old `buf` and returns the new one. If allocation fails, it returns `NULL`.
- **`extract_message(&buf, &msg)`** looks for the first `\n` in `buf`. If it finds one, it puts the first line (with its `\n`) in `msg`, leaves the rest in `buf` and returns 1. If there is no `\n`, it returns 0. If allocation fails, it returns -1. It works like a `get_next_line` over a buffer.

`msg` points to allocated memory, so whoever uses it has to `free(msg)` afterwards.

## 1. Check the arguments

The first thing in `main` is checking the arguments. Without `argv[1]` there is no port to `bind` to, so this goes before creating the socket.

```c
if (argc != 2)
{
    write(2, "Wrong number of arguments\n", 26);
    return (1);
}
```

`argc != 2` covers both cases: no argument and too many.

## 2. Create the server socket

`create_server_socket(atoi(argv[1]))` creates the server socket and leaves it listening. It returns its fd, which is stored in `g_server_fd`.

- **2.1 `socket`.** `socket(AF_INET, SOCK_STREAM, 0)` creates a TCP socket over IPv4 and returns its fd.
- **2.2 `fatal_error`.** If any system call fails before the program starts accepting connections, the subject asks for `"Fatal error\n"` on stderr and exit status 1. All these functions return a value **lower than 0** when they fail.
- **2.3 The address.** The struct is zeroed with `bzero` and filled in: family `AF_INET`, IP `127.0.0.1` (`2130706433` as a number) and the port. `htonl` and `htons` convert the numbers to the byte order the network uses.
- **2.4 `bind`.** Ties the socket to that IP and port.
- **2.5 `listen`.** Starts listening. `SOMAXCONN` is the maximum size of the pending connection queue.

**Common mistake.** `bzero(&address, sizeof(&address))`. `&address` is a pointer and its `sizeof` is 8 bytes, but the struct is 16. Only half of it gets zeroed. It must be `sizeof(address)`.

**Common mistake.** `write(2, "Fatal error\n", 13)`. `"Fatal error\n"` has 12 characters. With 13 the final `\0` is written too, and the tester compares the exact output.

## 3. Prepare the sets and the main loop

### What an `fd_set` is

**Question: is `fd_set` the variable that holds the fds to watch?** Not exactly. `fd_set` is the **type**. The variables are `g_active_set`, `g_read_set` and `g_write_set`.

An `fd_set` is like a row of 1024 boxes (`FD_SETSIZE`), one per fd number, each one either ticked or not:

```
fd:      0  1  2  3  4  5  6 ...
tick:    0  0  0  1  1  0  1 ...   → fds 3, 4 and 6 are in the set
```

It is handled with four macros:

- `FD_ZERO(&set)` unticks every box
- `FD_SET(fd, &set)` ticks the box for `fd`
- `FD_CLR(fd, &set)` unticks it
- `FD_ISSET(fd, &set)` asks whether it is ticked

### 3.1 `g_max_fd`

`g_max_fd` holds the highest fd number that is open. It starts as the server fd and is updated when a client joins (step 5.4). It is used for two things:

- `select(g_max_fd + 1, ...)`: the first argument of `select` tells it how far to look
- `for (fd = 0; fd <= g_max_fd; ++fd)`: how far to loop over the fds

### 3.2 and 3.3 Empty the set and add the server

```c
FD_ZERO(&g_active_set);
FD_SET(g_server_fd, &g_active_set);
```

`FD_ZERO` empties `g_active_set`. It does not create the variables: those are already declared above as globals.

Then the server socket has to be added to `g_active_set`. **The server is how new clients are detected**: when someone connects, `select` marks the server fd as ready to read.

**Common mistake.** Not adding the server. `select` watches nothing and the program waits forever without accepting anyone.

**Common mistake.** Doing the server's `FD_SET` before `FD_ZERO`, for example inside `create_server_socket`. The later `FD_ZERO` wipes it. The right order is `FD_ZERO` and then `FD_SET`.

The client state is initialized here too: `bzero(g_clients, sizeof(g_clients))` and `g_next_id = 0`.

### 3.4 `select`

Every loop iteration starts like this:

```c
g_read_set = g_active_set;
g_write_set = g_active_set;
if (select(g_max_fd + 1, &g_read_set, &g_write_set, 0, 0) < 0)
    fatal_error();
```

The program waits in `select` until something happens. When it returns, `g_read_set` only keeps the fds that have something to read, and `g_write_set` only the ones that can be written to without blocking.

**Question: why is `g_active_set` copied on every iteration?** Because `select` **modifies the sets it receives**. It uses them as input and output at the same time:

- **Input:** what is ticked when you call it means "ask me about these fds"
- **Output:** what is still ticked when it returns means "of those, these are ready"

`select` can only untick, never tick a new fd. If you passed `g_active_set` directly, after one iteration only the ready fds would remain, and you would lose the server and the other clients for the next one.

```
g_active_set:   3 4 5              (the master list, select never touches it)
   │ copy
   ▼
g_read_set:     3 4 5   → select → 4      "fd 4 has data"
g_write_set:    3 4 5   → select → 4 5    "fds 4 and 5 can be written to"
```

**Question: why two copies, one for reading and one for writing?** Because you ask `select` two different questions, and each set holds one answer:

| Set | Question | Used for |
|---|---|---|
| `g_read_set` | Who has something to read? | Knowing who to `accept` or `recv` from without blocking |
| `g_write_set` | Who can I write to without blocking? | Knowing who to `send` to in `broadcast` |

With a single copy, both answers would be written over the same set and could not be told apart.

**Question: does `select` split the fds into reading ones and writing ones?** No. There are no "reading" or "writing" fds as fixed kinds. Both copies start with every fd, and `select` **filters** each one separately. The same fd can end up in both sets, in one or in neither, and that changes from one iteration to the next.

## 4. Go through the ready fds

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

- **4.1** The `for` goes through every fd up to `g_max_fd`. Writing `++fd` or `fd++` makes no difference: the third part of a `for` runs at the end of each iteration and its value is discarded.
- **4.2** `FD_ISSET(fd, &g_read_set)` asks whether `select` marked that fd as **ready to read**, that is, whether `accept` or `recv` can be called on it without blocking.

"Ready to read" means something different depending on the fd:

| fd | What being ready means | What is done |
|---|---|---|
| The server's | A new client is waiting | `add_client`, step 5 |
| A client's | It sent data **or** it disconnected | `receive_client_message`, step 6, which finds out which one |

**Common mistake.** Asking `g_active_set` instead of `g_read_set`, or forgetting the `select` call. In both cases every fd looks ready on every iteration, `accept` or `recv` block and the server hangs.

**Common mistake.** `FD_ISSET(fd, g_read_set)` without `&`. The macros take a pointer to the set.

**Decision: `remove_client` lives in `main`.** In the original solution, `receive_client_message` calls `remove_client` itself. Here it returns 0 and `main` decides, so the three cases sit together in the recipe: a new client, a client sending data and a client leaving. Pick one of the two ways, never both, or the same client would be `close`d and `free`d twice.

## 5. A new client: add_client and broadcast

### Why clients go in a struct

**Question: isn't knowing which fds are in `g_active_set` enough?** To know who is connected, yes. But an `fd_set` only stores yes or no per fd, and each client needs two more pieces of data:

- **Its id.** The id is not the fd. Ids start at 0, and client fds start at 4 or 5 (0, 1 and 2 are standard input and outputs, and 3 is usually the server). Also, `accept` reuses free fds, while ids are never repeated.
- **Its buffer.** Messages can arrive in pieces, and each client needs its own place to keep what was received until the `\n` arrives.

```
a client joins  → fd 4, id 0
a client joins  → fd 5, id 1
id 0 leaves     → fd 4 is free
a client joins  → fd 4 again, but id 2
```

That is why there is an array indexed by fd:

```c
typedef struct s_clients
{
    int     id;      // client id
    char    *buffer; // received text that is not a full line yet
}   t_clients;

static t_clients g_clients[FD_SETSIZE];
```

It is like a 1024-page notebook, one page per fd number. `g_active_set` says which pages are in use, and `g_clients[fd]` is what is written on each one.

### The steps of `add_client`

- **5.1** `accept(server_fd, 0, 0)` accepts the connection and returns the new client's fd. The two `0`s mean the client's address is not needed.
- **5.2** `FD_SET(client_fd, &g_active_set)` adds it to the watched fds.
- **5.3** It gets its id and an empty buffer:
  ```c
  g_clients[client_fd].id = g_next_id++;
  g_clients[client_fd].buffer = NULL;
  ```
- **5.4** If its fd is greater than `g_max_fd`, it becomes the new maximum.
- **5.5** `sprintf` writes the notice into `g_buffer_send`.
- **5.6** `broadcast` sends it to everyone else.

**Common mistake.** Assigning "the first available id". The subject says each client gets "the last client id + 1". `g_next_id` is a counter that **only goes up**. What gets reused is the fd, not the id.

**Common mistake.** Forgetting step 5.4. New clients will have fds above the maximum, the `for` will never reach them and nothing they send will be read.

**Common mistake.** Forgetting the `\n` in `"server: client %d just arrived\n"`. The tester compares the exact text.

**Question: how is `g_max_fd` updated when a client leaves?** It is not, and it does not need to be. `accept` always hands out the lowest free fd, so the gaps get reused. And the loops up to `g_max_fd` check `FD_ISSET`, so closed fds are skipped.

```
server              → fd 3   g_max_fd = 3
a client joins      → fd 4   g_max_fd = 4
a client joins      → fd 5   g_max_fd = 5
the fd 4 one leaves →        g_max_fd stays 5
a client joins      → fd 4   (4 > 5, no)  g_max_fd stays 5
```

### 5.7 `broadcast`

`broadcast(sender_fd, message)` sends `message` to every client except `sender_fd`. It goes through every fd and only sends when four conditions hold:

```c
if (fd != sender_fd && fd != g_server_fd
    && FD_ISSET(fd, &g_active_set)
    && FD_ISSET(fd, &g_write_set))
    send(fd, message, strlen(message), MSG_NOSIGNAL);
```

- It is not the sender
- It is not the server, which is not a client
- It is in `g_active_set`, so it is still connected
- It is in `g_write_set`, so it can be written to without blocking

**Question: isn't checking `g_active_set` redundant, since `g_write_set` is a copy of it?** It is not. `g_write_set` is a **snapshot of the moment `select` returned**, and `g_active_set` is **the current state**. A client can leave within the same `for` iteration:

1. `select` marks 4, 5 and 6 in `g_write_set`
2. fd 4 has left: `remove_client(4)` does `FD_CLR` and `close`
3. fd 5 has left too: `remove_client(5)` calls `broadcast`. fd 4 **is still marked in `g_write_set`**, but it is no longer in `g_active_set`

Without that check, `send` would be called on a closed fd.

**Why `g_write_set` matters.** The subject says the program must not block and that a client who does not read must not be disconnected. If a client does not read, its buffer fills up and a `send` to it would block, freezing the whole server. With `g_write_set`, that client is simply skipped on that iteration. The trade-off is that those messages are lost for it, but the subject only asks not to disconnect it.

**`MSG_NOSIGNAL`** stops the program from dying with a `SIGPIPE` signal when writing to a client that has just closed its connection.

**Order in the file.** `broadcast` is used in `add_client`, so it has to be written **above** it. Otherwise the compiler does not know it.

## 6. A client sends data: receive and send

### 6.1 to 6.3 `receive_client_message`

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

- **6.1** `recv` reads what has arrived and stores it in `g_buffer_read`.
- **6.2** If it returns 0 or less, the client has disconnected and the function returns 0. Otherwise the final `\0` is added.
- **6.3** `str_join` appends what was received to the client's buffer. If it fails, there is no memory and the program exits with `fatal_error`.

**Question: why `sizeof(g_buffer_read) - 1`?** To leave room for the `\0`. `recv` copies raw bytes and does not add a final `\0`. Afterwards string functions are used (`strlen` and `strcat` inside `str_join`), which read until they find a `\0`. If 1024 bytes arrived and 1 had not been subtracted, `g_buffer_read[1024] = '\0'` would write outside the array, whose valid positions go from 0 to 1023.

Think of a box with 1024 slots: you ask `recv` to fill at most 1023 and keep the last one for the `\0` cap.

**Common mistake.** The `- 1` goes on the **receive** buffer, not the send buffer. And it is better not to use `g_buffer_send` for `recv`: it works, but it mixes the two uses and leaves `g_buffer_read` unused, which `-Werror` turns into an error.

### 6.4 to 6.6 `send_client_message`

**Question: if the message is already in the buffer, why not send it directly?** Because the subject asks for `"client %d: "` before **every line**, and the buffer can hold several lines and, on top of that, an unfinished piece.

With the buffer `"hello\nhow are you\npartial"`, sending it as it is would give:

```
client 1: hello
how are you
partial          ← no prefix on the second line, and "partial" is not finished yet
```

The right output is:

```
client 1: hello
client 1: how are you
```

with `"partial"` kept until its `\n` arrives.

That is why there is a loop that takes out full lines with `extract_message`:

| Iteration | `extract_message` takes out | Sent | Left in the buffer |
|---|---|---|---|
| 1 | `"hello\n"` | `client 1: ` + `hello\n` | `"how are you\npartial"` |
| 2 | `"how are you\n"` | `client 1: ` + `how are you\n` | `"partial"` |
| 3 | nothing, returns 0 | — | `"partial"`, and `break` |

A loop is needed because you do not know in advance how many full lines there are: there could be 0, 1 or 50.

- **6.4** `extract_message` returns -1 if allocation fails (`fatal_error`), 0 if no full line is left (`break`) and 1 if it took one out.
- **6.5** `sprintf` writes the `client %d: ` prefix into `g_buffer_send`, and `broadcast` sends it.
- **6.6** `broadcast` sends the line, then `free(message)`.

**Question: why two `broadcast` calls instead of one?** One sends the prefix and the other the line. Joining them would mean copying both into one buffer, and the line can be any length: a client can send 5000 characters before the `\n`. `sprintf(g_buffer_send, "client %d: %s", id, message)` into a 1024 buffer would overflow the array.

The client does not notice the two sends. TCP is a byte stream, not separate packets: `nc` shows `client 1: hello` all the same. It is like posting a letter in two envelopes one after the other down a tube: whoever receives it only sees the text coming out.

## 7. A client leaves: remove_client

- **7.1** `free` the client's buffer, in case a piece without `\n` was left, and set it to `NULL`.
- **7.2** `FD_CLR(client_fd, &g_active_set)` removes it from the watched fds.
- **7.3** `close(client_fd)` closes the socket. Without it there would be an fd leak, which the subject forbids.
- **7.4** The others are told with `"server: client %d just left\n"`.

The id is read from `g_clients[client_fd].id` after the `close`, and that works because `close` closes the fd but does not touch the array.

If a piece without `\n` was left in the buffer, it is dropped without being sent. The subject's `main.c` does the same.

## One loop iteration in short

1. Copy `g_active_set` into `g_read_set` and `g_write_set`
2. `select` waits and leaves only the ready fds in each copy
3. For each fd ready to read:
   - if it is the server, a new client is waiting: `add_client`
   - if it is a client and `recv` returns 0, it left: `remove_client`
   - if it is a client and data arrived: `send_client_message` relays the full lines
4. Start again

## Before handing it in

- **The file name.** The subject expects `mini_serv.c`. In this repository that is the clean version, and `mini_serv_commented.c` is the commented one used to study.
- **No `#define`.** The subject forbids it.
- **Allowed functions only.** `strlen` is allowed, so there is no need for a custom `ft_strlen`.
- **The tests.** `python3 test/test_mini_serv.py` compiles the solution with `-Wall -Wextra -Werror` and checks its behavior with real clients. Leaks are checked separately, with `valgrind` on Linux.
- **A performance detail.** Since every client is in `g_write_set`, there is almost always one ready to write to, and `select` returns at once. The loop spins without pause and uses a lot of CPU. It works and the tester accepts it, but it is worth knowing.

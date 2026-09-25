Assignment name  : mini_serv
Expected files   : mini_serv.c
Allowed functions: 
- write, close,
- socket, bind, listen, accept,
- select, send, recv,
- malloc, realloc, calloc, free,
- bzero, memset,
- strstr, strlen, strcpy, strcat,
- atoi,
- sprintf,
- exit

-------------------

> to create a socket. the order of the calls go: 
> 1. socket()
> 2. bind()
> 3. listen() -> [1-3] For server setup. Result: server listening for incoming connections
> 4. accept() -> [4] For accepting incoming client connections

> sprintf is used to format and store a series of characters and values in a buffer. It works similarly to printf, but instead of printing to the standard output, it writes the formatted string into the specified buffer.

Write a program that 
- will listen for client to connect on a certain port on 127.0.0.1 
and 
- will let clients to speak with each other

`ARGS`: 
- This program will take as first argument the port to bind to.
- If no argument is given, it should write in stderr "Wrong number of arguments" followed by a \n and exit with status 1

`ERRORS`:
- system calls: If a System Calls returns an error before the program start accepting connection, it should write in stderr "Fatal error" followed by a \n and exit with status 1
- memory:
If you cant allocate memory it should write in stderr "Fatal error" followed by a \n and exit with status 1

Your program must be non-blocking but client can be lazy and if they don't read your message you must NOT disconnect them...
> non-blocking means: socket operations never block the program's execution. we achieve this by calling "select" to check readiness before every read or write.

Your program must not contains #define preproc

Your program must only listen to 127.0.0.1
> this is localhost, meaning the server will only accept connections from the same machine. we achieve this by 'binding' the server socket to the IP address 127.0.0.1.

The fd that you will receive will already be set to make 'recv' or 'send' to block if select hasn't be called before calling them, but will not block otherwise.
> this means: recv/send are safe (won't block) only right after "select" reports that fd as ready; call them without a prior select and they can block.


`CLIENT CONNECTS`.
When a client connect to the server:
- the client will be given an id. the first client will receive the id 0 and each new client will received the last client id + 1
- %d will be replace by this number
- a message is sent to all the clients that were connected to the server: "server: client %d just arrived\n"
> to connect a client run: `nc 127.0.0.1 <port>`

`CLIENT SENDS BROADCAST`.
clients must be able to send messages to your program.
- message will only be printable characters, no need to check
- a single message can contains multiple \n
- when the server receive a message, it must resend it to all the other client with "client %d: " before every line!
> to send a message "hello", run: `nc 127.0.0.1 <port>` and type "hello" followed by Enter

`CLIENT DISCONNECTS`.
When a client disconnect from the server:
- a message is sent to all the client that was connected to the server: "server: client %d just left\n"
> to disconnect a client run: `nc 127.0.0.1 <port>` and then close the connection (Ctrl+D)
> the client fd still shows up as ready for reading in "select"; the disconnect is only detected once you call "recv" on it and get 0 back (EOF).

Memory or fd leaks are forbidden

To help you, you will find the file main.c with the beginning of a server and maybe some useful functions.
(Beware this file use forbidden functions or write things that must not be there in your final program)

Warning our tester is expecting that you send the messages as fast as you can. Don't do un-necessary buffer.

Evaluation can be a bit longer than usual...

Hint: you can use nc to test your program

Hint: you should use nc to test your program
> nc is just a plain TCP client: it connects to your server and lets you send/receive messages interactively.
>
> `nc 127.0.0.1 <port>`

Hint: To test you can use fcntl(fd, F_SETFL, O_NONBLOCK) but use select and NEVER check EAGAIN (man 2 send)
> this means: you should rely on "select" to determine when a socket is ready for reading or writing, and not handle the EAGAIN error yourself.
>
> When using fcntl for testing/debugging: flags aren't inherited by accept()'d sockets, so you'd need to call it on the listening socket AND again on each new client fd.
> The point isn't to change correct behavior, a select-correct program never blocks anyway. it's to turn a select-usage bug (calling recv/send on an fd that wasn't actually ready) from a silent hang into an immediate EAGAIN, so you notice the bug instead of your server just freezing.
>
> Hopefully you won't need this.
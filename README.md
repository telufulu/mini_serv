<div align="center">

[🇬🇧 English](README.md) · [🇪🇸 Español](README.es.md)

</div>

_This project has been created as part of the 42 curriculum by [telufulu](https://profile.intra.42.fr/users/telufulu)_

# mini_serv (42 Project)

## Table of Contents

- [Description](#description)
- [Installation](#installation)
  - [Requirements](#requirements)
  - [Compilation](#compilation)
- [Usage](#usage)
- [Testing](#testing)
- [Project Structure](#project-structure)
- [Resources](#resources)
- [AI Usage Disclosure](#ai-usage-disclosure)
- [Credits](#credits)
- [Academic Integrity Notice](#academic-integrity-notice)

## Description

`mini_serv` is one of the last exams to pass 42's Common Core. The task is to write, in a single C file, a small chat server that listens on 127.0.0.1. Clients connect to it and every message one client sends is relayed to all the others. The server also announces when a client arrives or leaves.

The technical goal is to handle many clients at once from a single process, without threads and without ever blocking, by using `select`.

This repository collects my notes on a possible solution. The solution is in [mini_serv.c](mini_serv.c). [mini_serv_commented.c](mini_serv_commented.c) is the same code with a numbered comment on each step, and [docs/step-by-step.en.md](docs/step-by-step.en.md) explains those steps. The full subject is in [docs/subject.en.txt](docs/subject.en.txt), with a Spanish translation in [docs/subject.es.txt](docs/subject.es.txt).

## Installation

### Requirements

- Unix-based operating system (Linux or macOS)
- A C compiler (`cc`, `gcc` or `clang`)
- `nc` (netcat) to test the server
- `python3` to run the tests

### Compilation

The subject expects a single file named `mini_serv.c`, with no Makefile:

    cc -Wall -Wextra -Werror mini_serv.c -o mini_serv

## Usage

Start the server on a port:

    ./mini_serv 8081

Arguments:

- `port` — the port to listen on, at 127.0.0.1

In other terminals, connect as many clients as you like and type messages:

    nc 127.0.0.1 8081

## Testing

[test/test_mini_serv.py](test/test_mini_serv.py) runs integration tests: it compiles the solution with `-Wall -Wextra -Werror`, starts the server on a free port for each test and connects real TCP clients to it. It only uses the Python standard library.

From the root directory:

    python3 test/test_mini_serv.py                 # tests mini_serv.c
    python3 test/test_mini_serv.py path/to/file.c  # tests another solution

If the file does not compile, the script shows the compiler error and stops.

What it checks:

- `Wrong number of arguments` and exit status 1 with no arguments or too many
- `Fatal error` and exit status 1 when `bind` fails (port already in use)
- `server: client %d just arrived` reaches the other clients, not the one that arrives
- A message reaches every other client with `client %d: ` before each line, never the sender
- An incomplete line is held until its `\n` arrives
- Lines longer than the `recv` buffer are relayed whole
- `server: client %d just left` when a client disconnects
- Client ids are never reused
- A client that does not read neither blocks the server nor gets disconnected

What it does not check:

- Memory and fd leaks (use `valgrind` on Linux)
- The ban on `#define` and the list of allowed functions

## Project Structure

    mini_serv/
    ├── docs/
    │   ├── main.c               # starter file given with the subject
    │   ├── step-by-step.en.md   # explanation of each step of the solution
    │   ├── step-by-step.es.md   # Spanish version
    │   ├── subject.en.txt       # original subject
    │   └── subject.es.txt       # Spanish translation
    ├── test/
    │   └── test_mini_serv.py    # integration tests (python3 test/test_mini_serv.py)
    ├── mini_serv.c              # solution
    ├── mini_serv_commented.c    # same solution, commented step by step
    ├── README.md
    └── README.es.md

## Resources

### Official Documentation

- select(2) — https://man7.org/linux/man-pages/man2/select.2.html
- socket(2) — https://man7.org/linux/man-pages/man2/socket.2.html
- accept(2) — https://man7.org/linux/man-pages/man2/accept.2.html
- recv(2) — https://man7.org/linux/man-pages/man2/recv.2.html
- send(2) — https://man7.org/linux/man-pages/man2/send.2.html

### README Guidelines

- How to Write a Good README – freeCodeCamp — https://www.freecodecamp.org/news/how-to-write-a-good-readme-file/
- Make a README — https://www.makeareadme.com/

## AI Usage Disclosure

AI tools were used for:

- Translating the subject into Spanish
- Structuring these READMEs
- Clarifying concepts (`select`, `fd_set`, sockets) and reviewing code while studying

The notes and the solution code are written and reviewed manually.

## Credits

The original solution is by [Aryalexa](https://github.com/Aryalexa), owner of the original repository. Her code is kept in the [`original_code`](https://github.com/telufulu/mini_serv/tree/original_code) branch of this repository, and `mini_serv.c` is my study of it.

- telufulu's socials
  - [42 profile](https://profile.intra.42.fr/users/telufulu)
  - [GitHub](https://github.com/telufulu)
  - [LinkedIn](https://www.linkedin.com/in/teresa-b-lufuluabo-pastor-659702204/)

## Academic Integrity Notice

> This repository is published for educational purposes only.
> Submitting this work as your own in academic evaluations constitutes academic misconduct.

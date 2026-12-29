<div align="center">

[🇬🇧 English](README.md) · [🇪🇸 Español](README.es.md)

</div>

_Este proyecto se ha creado como parte del currículo de 42 por [telufulu](https://profile.intra.42.fr/users/telufulu)_

# mini_serv (Proyecto de 42)

## Índice

- [Descripción](#descripción)
- [Instalación](#instalación)
  - [Requisitos](#requisitos)
  - [Compilación](#compilación)
- [Uso](#uso)
- [Estructura del proyecto](#estructura-del-proyecto)
- [Recursos](#recursos)
- [Uso de la IA](#uso-de-la-ia)
- [Créditos](#créditos)
- [Aviso de integridad académica](#aviso-de-integridad-académica)

## Descripción

`mini_serv` es una de las últimas pruebas para superar el Common Core de 42. Consiste en escribir, en un único archivo en C, un pequeño servidor de chat que escucha en 127.0.0.1. Los clientes se conectan a él y cada mensaje que envía un cliente se reenvía a todos los demás. El servidor también avisa cuando un cliente llega o se va.

El objetivo técnico es atender a muchos clientes a la vez desde un solo proceso, sin hilos y sin bloquearse nunca, usando `select`.

Este repositorio recoge mis apuntes sobre una posible solución. La solución está en [my_mini_serv.c](my_mini_serv.c), y cada paso comentado en ella se explica en [docs/step-by-step.es.md](docs/step-by-step.es.md). El subject completo está en [docs/subject.en.txt](docs/subject.en.txt), con una traducción al español en [docs/subject.es.txt](docs/subject.es.txt).

## Instalación

### Requisitos

- Sistema operativo tipo Unix (Linux o macOS)
- Un compilador de C (`cc`, `gcc` o `clang`)
- `nc` (netcat) para probar el servidor

### Compilación

El subject pide un único archivo, sin Makefile. La solución es `my_mini_serv.c`, en la raíz:

    cc -Wall -Wextra -Werror my_mini_serv.c -o mini_serv

## Uso

Arranca el servidor en un puerto:

    ./mini_serv 8081

Argumentos:

- `port` — el puerto en el que escucha, en 127.0.0.1

En otras terminales, conecta tantos clientes como quieras y escribe mensajes:

    nc 127.0.0.1 8081

## Estructura del proyecto

    mini_serv/
    ├── docs/
    │   ├── main.c               # archivo inicial que se entrega con el subject
    │   ├── step-by-step.en.md   # versión en inglés
    │   ├── step-by-step.es.md   # explicación de cada paso de la solución
    │   ├── subject.en.txt       # subject original
    │   └── subject.es.txt       # traducción al español
    ├── my_mini_serv.c           # solución
    ├── README.md
    └── README.es.md

## Recursos

### Documentación oficial

- select(2) — https://man7.org/linux/man-pages/man2/select.2.html
- socket(2) — https://man7.org/linux/man-pages/man2/socket.2.html
- accept(2) — https://man7.org/linux/man-pages/man2/accept.2.html
- recv(2) — https://man7.org/linux/man-pages/man2/recv.2.html
- send(2) — https://man7.org/linux/man-pages/man2/send.2.html

### Guías para READMEs

- How to Write a Good README – freeCodeCamp — https://www.freecodecamp.org/news/how-to-write-a-good-readme-file/
- Make a README — https://www.makeareadme.com/

## Uso de la IA

Se han usado herramientas de IA para:

- Traducir el subject al español
- Estructurar estos READMEs
- Aclarar conceptos (`select`, `fd_set`, sockets) y revisar el código durante el estudio

Los apuntes y el código de la solución están escritos y revisados manualmente.

## Créditos

La solución original es de [Aryalexa](https://github.com/Aryalexa), propietaria del repositorio original. Su código se conserva en la rama [`original_code`](https://github.com/telufulu/mini_serv/tree/original_code) de este repositorio, y `my_mini_serv.c` es mi estudio de esa solución.

- Redes de telufulu
  - [Perfil de 42](https://profile.intra.42.fr/users/telufulu)
  - [GitHub](https://github.com/telufulu)
  - [LinkedIn](https://www.linkedin.com/in/teresa-b-lufuluabo-pastor-659702204/)

## Aviso de integridad académica

> Este repositorio se publica únicamente con fines educativos.
> Presentar este trabajo como propio en evaluaciones académicas constituye una falta de integridad académica.

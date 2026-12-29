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
- [Pruebas](#pruebas)
- [Estructura del proyecto](#estructura-del-proyecto)
- [Recursos](#recursos)
- [Uso de la IA](#uso-de-la-ia)
- [Créditos](#créditos)
- [Aviso de integridad académica](#aviso-de-integridad-académica)

## Descripción

`mini_serv` es una de las últimas pruebas para superar el Common Core de 42. Consiste en escribir, en un único archivo en C, un pequeño servidor de chat que escucha en 127.0.0.1. Los clientes se conectan a él y cada mensaje que envía un cliente se reenvía a todos los demás. El servidor también avisa cuando un cliente llega o se va.

El objetivo técnico es atender a muchos clientes a la vez desde un solo proceso, sin hilos y sin bloquearse nunca, usando `select`.

Este repositorio recoge mis apuntes sobre una posible solución. La solución está en [mini_serv.c](mini_serv.c). [mini_serv_commented.c](mini_serv_commented.c) es el mismo código con un comentario numerado en cada paso, y [docs/step-by-step.es.md](docs/step-by-step.es.md) explica esos pasos. El subject completo está en [docs/subject.en.txt](docs/subject.en.txt), con una traducción al español en [docs/subject.es.txt](docs/subject.es.txt).

## Instalación

### Requisitos

- Sistema operativo tipo Unix (Linux o macOS)
- Un compilador de C (`cc`, `gcc` o `clang`)
- `nc` (netcat) para probar el servidor
- `python3` para ejecutar los tests

### Compilación

El subject pide un único archivo llamado `mini_serv.c`, sin Makefile:

    cc -Wall -Wextra -Werror mini_serv.c -o mini_serv

## Uso

Arranca el servidor en un puerto:

    ./mini_serv 8081

Argumentos:

- `port` — el puerto en el que escucha, en 127.0.0.1

En otras terminales, conecta tantos clientes como quieras y escribe mensajes:

    nc 127.0.0.1 8081

## Pruebas

[test/test_mini_serv.py](test/test_mini_serv.py) ejecuta tests de integración: compila la solución con `-Wall -Wextra -Werror`, arranca el servidor en un puerto libre para cada test y le conecta clientes TCP reales. Solo usa la biblioteca estándar de Python.

Desde la raíz del repositorio:

    python3 test/test_mini_serv.py                 # prueba mini_serv.c
    python3 test/test_mini_serv.py ruta/archivo.c  # prueba otra solución

Si el archivo no compila, el script muestra el error del compilador y se detiene.

Qué comprueba:

- `Wrong number of arguments` y estado de salida 1 sin argumentos o con demasiados
- `Fatal error` y estado de salida 1 cuando falla `bind` (puerto ocupado)
- `server: client %d just arrived` llega a los demás clientes, no al que entra
- Un mensaje llega a todos los demás clientes con `client %d: ` delante de cada línea, nunca a quien lo envía
- Una línea incompleta se guarda hasta que llega su `\n`
- Las líneas más largas que el buffer de `recv` se reenvían enteras
- `server: client %d just left` cuando un cliente se desconecta
- Los ids de los clientes nunca se reutilizan
- Un cliente que no lee no bloquea el servidor ni se desconecta

Qué no comprueba:

- Fugas de memoria y de fd (usa `valgrind` en Linux)
- La prohibición de `#define` y la lista de funciones permitidas

## Estructura del proyecto

    mini_serv/
    ├── docs/
    │   ├── main.c               # archivo inicial que se entrega con el subject
    │   ├── step-by-step.en.md   # versión en inglés
    │   ├── step-by-step.es.md   # explicación de cada paso de la solución
    │   ├── subject.en.txt       # subject original
    │   └── subject.es.txt       # traducción al español
    ├── test/
    │   └── test_mini_serv.py    # tests de integración (python3 test/test_mini_serv.py)
    ├── mini_serv.c              # solución
    ├── mini_serv_commented.c    # la misma solución, comentada paso a paso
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

La solución original es de [Aryalexa](https://github.com/Aryalexa), propietaria del repositorio original. Su código se conserva en la rama [`original_code`](https://github.com/telufulu/mini_serv/tree/original_code) de este repositorio, y `mini_serv.c` es mi estudio de esa solución.

- Redes de telufulu
  - [Perfil de 42](https://profile.intra.42.fr/users/telufulu)
  - [GitHub](https://github.com/telufulu)
  - [LinkedIn](https://www.linkedin.com/in/teresa-b-lufuluabo-pastor-659702204/)

## Aviso de integridad académica

> Este repositorio se publica únicamente con fines educativos.
> Presentar este trabajo como propio en evaluaciones académicas constituye una falta de integridad académica.

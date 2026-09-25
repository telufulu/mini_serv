# 🐳 Using Docker for Development

If you don't have Ubuntu installed, you can use Docker to run the project in an environment **identical to production (Ubuntu)**.

---

## 0. Files needed

Make sure you have the following files in the project folder:

* `Dockerfile`
* `Makefile`
* `run.sh` (optional)

Image name: `my_img`
Port: `8081`
Executable: `mini_serv` (built with `make`)

## 1. Build the image

From the folder containing the `Dockerfile`:

```bash
docker build --platform linux/amd64 -t my_img .
```

This creates an image:
* 📦 `my_img`
* 🐧 Based on Ubuntu (defined in the Dockerfile)

## 2. Create and start the container

```bash
docker run -dit \
  --platform linux/amd64 \
  --name my_img \
  -v $(pwd):/app \
  -w /app \
  -p 8081:8081 \
  my_img bash
```

👉 This:
* mounts your code at `/app`
* exposes container port **8081** to the host
* allows accessing the server from the browser


## 3. Access the container

```bash
docker exec -it my_img bash
```

👉 You can open multiple terminals.
Open one for the server and a new one for each client you want to connect.

---

## 4. Build and run the project

Inside the container, to start the server and run the project:

```bash
make
./mini_serv 8081
# ./run.sh
```

Inside the container, to connect a client to the server, open a new terminal and run:

```bash
nc 127.0.0.1 8081
```

> Notes
> * ✔️ Everything runs inside the container
> * ✔️ You edit code on your machine → it's automatically reflected

---

## 🧹 Useful commands

### View container

```bash
docker ps
```

### Stop

```bash
docker stop my_img
```

### Remove

```bash
docker rm my_img
```

### Re-enter

```bash
docker exec -it my_img bash
```
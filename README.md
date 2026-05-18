# httpserver

A minimal HTTP/1.1 static file server written from scratch in C. No frameworks, no dependencies — just raw POSIX sockets and standard C library calls.

---

## Table of Contents

- [Overview](#overview)
- [Architecture](#architecture)
- [File Structure](#file-structure)
- [Source Modules](#source-modules)
  - [main.c](#mainc)
  - [server.c](#serverc)
  - [handler.c](#handlerc)
  - [mime.c](#mimec)
  - [server.h](#serverh)
- [Request Lifecycle](#request-lifecycle)
- [MIME Type Resolution](#mime-type-resolution)
- [Error Handling](#error-handling)
- [Build System](#build-system)
- [Running the Server](#running-the-server)
- [Configuration Constants](#configuration-constants)
- [Known Limitations](#known-limitations)

---

## Overview

`httpserver` accepts TCP connections on port `8080`, reads an HTTP/1.1 GET request, maps the URL path to a file under the `www/` directory, and streams the file back with the appropriate `Content-Type` header. Every connection is closed after the response is sent (no keep-alive).

---

## Architecture

```mermaid
graph TD
    A[main.c<br/>entry point] -->|calls server_init| B[server.c<br/>server_init]
    B -->|socket / bind / listen| C[Listening Socket<br/>:8080]
    A -->|calls server_run| D[server.c<br/>server_run<br/>accept loop]
    C --> D
    D -->|accept → client_fd| E[handler.c<br/>handle_client]
    E -->|recv HTTP request| F{Parse<br/>method + path}
    F -->|not GET or malformed| G[send_400<br/>Bad Request]
    F -->|GET /| H[rewrite path<br/>to /index.html]
    F -->|GET /path| I[open www/path]
    H --> I
    I -->|file not found| J[send_404<br/>Not Found]
    I -->|file opened| K[mime.c<br/>get_mime_type]
    K -->|Content-Type string| L[build HTTP header]
    L -->|send header + body| M[Client receives response]
    D -->|close client_fd| N[next accept]
```

---

## File Structure

```
httpserver/
├── main.c        # Entry point — wires server_init + server_run
├── server.c      # TCP socket setup and the accept loop
├── server.h      # Shared header: includes, constants, function prototypes
├── handler.c     # HTTP request parsing and response dispatch
├── mime.c        # Extension-to-MIME-type lookup
├── Makefile      # Build rules (clang, ASan enabled)
└── www/
    └── index.html  # Default page served at /
```

---

## Source Modules

### main.c

The program entry point. Its entire job is to call two functions and return.

```c
int main(void) {
  int sockfd = server_init(PORT);
  server_run(sockfd);
  return 0;
}
```

`main` owns no state — it just threads the listening socket descriptor from `server_init` into `server_run`.

---

### server.c

Implements two functions: `server_init` and `server_run`.

#### `server_init(int port) → int sockfd`

```mermaid
flowchart LR
    A[socket AF_INET SOCK_STREAM] --> B[setsockopt SO_REUSEADDR]
    B --> C[bind 0.0.0.0:PORT]
    C --> D[listen backlog=10]
    D --> E[return sockfd]
```

| Step | Call | Purpose |
|------|------|---------|
| 1 | `socket(AF_INET, SOCK_STREAM, 0)` | Create a TCP socket |
| 2 | `setsockopt(SO_REUSEADDR)` | Allow immediate restart without waiting for TIME_WAIT |
| 3 | `bind(INADDR_ANY, port)` | Bind to all interfaces on the given port |
| 4 | `listen(backlog=10)` | Mark socket as passive, queue up to 10 pending connections |

Any failure in steps 1–4 calls `perror` and `exit(1)`.

#### `server_run(int sockfd)`

An infinite loop that blocks on `accept`, dispatches each accepted connection to `handle_client`, then closes the file descriptor.

```c
while (1) {
    int clientfd = accept(sockfd, NULL, NULL);
    if (clientfd < 0) { perror("accept"); continue; }
    handle_client(clientfd);
    close(clientfd);
}
```

This is a **single-threaded, sequential** model: only one client is served at a time. A failed `accept` logs the error and loops (the server keeps running).

---

### handler.c

Contains the HTTP logic. Three functions: `send_400`, `send_404`, and `handle_client`.

#### `handle_client(int clientfd)`

```mermaid
flowchart TD
    A[recv into 4096-byte buffer<br/>stop at CRLFCRLF or EOF] --> B{sscanf parses<br/>method + path?}
    B -- no --> C[send_400]
    B -- yes --> D{method == GET?}
    D -- no --> C
    D -- yes --> E{path == /  ?}
    E -- yes --> F[path = /index.html]
    E -- no --> G[use path as-is]
    F --> H[prepend www to path]
    G --> H
    H --> I{fopen filepath rb}
    I -- NULL --> J[send_404]
    I -- success --> K[fseek to end → ftell → rewind]
    K --> L[malloc size bytes]
    L --> M[fread entire file]
    M --> N[get_mime_type filepath]
    N --> O[snprintf HTTP 200 header]
    O --> P[send header]
    P --> Q[send body]
    Q --> R[free content]
```

**Key implementation details:**

- **Incremental recv loop** — reads in a loop accumulating bytes until `\r\n\r\n` (end of HTTP headers) appears in the buffer or the buffer is full. This handles the case where headers arrive in multiple TCP segments.
- **Path parsing** — `sscanf(buf, "%15s %255s", method, path)` extracts the method and path from the request line. Field widths match the `method[16]` and `path[MAX_PATH]` array sizes, preventing overflow.
- **Root rewrite** — a bare `/` is silently rewritten to `/index.html`.
- **File serving** — `fopen` in binary mode (`"rb"`), `fseek`/`ftell` to get size, `malloc` the whole file into memory, then two `send` calls: header first, then body.
- **`Connection: close`** — every response includes this header; the calling `server_run` closes the socket immediately after `handle_client` returns.

---

### mime.c

A simple extension-to-MIME-type lookup using `strstr`.

```mermaid
graph LR
    A[filepath string] --> B{contains .html?}
    B -- yes --> C[text/html]
    B -- no --> D{contains .css?}
    D -- yes --> E[text/css]
    D -- no --> F{contains .js?}
    F -- yes --> G[application/javascript]
    F -- no --> H{contains .png?}
    H -- yes --> I[image/png]
    H -- no --> J{contains .jpg?}
    J -- yes --> K[image/jpeg]
    J -- no --> L{contains .ico?}
    L -- yes --> M[image/x-icon]
    L -- no --> N{contains .txt?}
    N -- yes --> O[text/plain]
    N -- no --> P[application/octet-stream]
```

| Extension | MIME Type |
|-----------|-----------|
| `.html` | `text/html` |
| `.css` | `text/css` |
| `.js` | `application/javascript` |
| `.png` | `image/png` |
| `.jpg` | `image/jpeg` |
| `.ico` | `image/x-icon` |
| `.txt` | `text/plain` |
| *(anything else)* | `application/octet-stream` |

Detection uses `strstr` on the full path string, so it matches the extension anywhere in the path (e.g., `www/style.css` matches `.css`).

---

### server.h

The single shared header included by every `.c` file. It provides:

```c
#define PORT     8080   // TCP port the server listens on
#define BUF_SIZE 4096   // Request read buffer size in bytes
#define MAX_PATH 256    // Maximum URL path length
```

And forward-declares all cross-file functions:

```c
int         server_init(int port);       // server.c
void        server_run(int sockfd);      // server.c
void        handle_client(int client_fd); // handler.c
const char *get_mime_type(const char *path); // mime.c
```

Every system header needed by any module is included here, so individual `.c` files only need `#include "server.h"`.

---

## Request Lifecycle

End-to-end sequence for a successful `GET /index.html` request:

```mermaid
sequenceDiagram
    participant Client
    participant server_run
    participant handle_client
    participant Filesystem
    participant get_mime_type

    Client->>server_run: TCP connect to :8080
    server_run->>handle_client: accept() → client_fd

    Client->>handle_client: GET /index.html HTTP/1.1\r\nHost: ...\r\n\r\n
    handle_client->>handle_client: recv loop until \\r\\n\\r\\n
    handle_client->>handle_client: sscanf → method="GET" path="/index.html"
    handle_client->>Filesystem: fopen("www/index.html", "rb")
    Filesystem-->>handle_client: FILE* fp
    handle_client->>Filesystem: fseek/ftell → size
    handle_client->>Filesystem: fread → content buffer
    handle_client->>get_mime_type: get_mime_type("www/index.html")
    get_mime_type-->>handle_client: "text/html"
    handle_client->>Client: HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n...
    handle_client->>Client: <html>...</html> (body bytes)
    handle_client->>handle_client: free(content)
    server_run->>Client: close(client_fd)
```

---

## Error Handling

| Condition | Response | Detail |
|-----------|----------|--------|
| Malformed request line | `400 Bad Request` | `sscanf` returns != 2 |
| Method is not `GET` | `400 Bad Request` | Only GET is supported |
| File not found | `404 Not Found` | `fopen` returns NULL |
| `malloc` failure | `404 Not Found` | Falls back to 404 (no 500 defined) |
| `accept` failure | logs + continues | Loop keeps running |
| `socket`/`bind`/`listen` failure | `exit(1)` | Fatal — server cannot start |

Error response bodies are hardcoded inline strings. `Content-Length` values in those strings are manually counted and must match the body byte length.

---

## Build System

The `Makefile` uses **clang** with these flags:

| Flag | Purpose |
|------|---------|
| `-Wall -Wextra -pedantic` | Enable broad and strict warnings |
| `-g` | Include debug symbols |
| `-fsanitize=address` | Enable AddressSanitizer (catches buffer overflows, use-after-free, leaks at runtime) |

```mermaid
flowchart LR
    A[main.c] -->|clang -c| E[main.o]
    B[server.c] -->|clang -c| F[server.o]
    C[handler.c] -->|clang -c| G[handler.o]
    D[mime.c] -->|clang -c| H[mime.o]
    E & F & G & H -->|clang link| I[httpserver]
    J[server.h] -.->|header dep| A & B & C & D
```

Every `.o` depends on its `.c` file **and** `server.h`, so editing the header triggers a full recompile.

**Targets:**

```
make          # build ./httpserver
make clean    # remove all .o files and the binary
```

---

## Running the Server

```bash
make
./httpserver
# server listening in port 8080
```

Then open `http://localhost:8080/` in a browser — it serves `www/index.html`. Any file placed under `www/` is accessible at the corresponding URL path.

```bash
# Example requests
curl http://localhost:8080/            # → www/index.html
curl http://localhost:8080/index.html  # → www/index.html
curl http://localhost:8080/style.css   # → www/style.css (if it exists)
```

---

## Configuration Constants

All tuneable values are in `server.h`:

| Constant | Value | Effect |
|----------|-------|--------|
| `PORT` | `8080` | TCP port the server binds to |
| `BUF_SIZE` | `4096` | Max bytes read per request (request headers must fit) |
| `MAX_PATH` | `256` | Max URL path length (longer paths are silently truncated by `sscanf`) |

---

## Known Limitations

- **Single-threaded** — one request is served at a time; concurrent clients queue up at the OS level (backlog = 10) or stall.
- **GET only** — all other HTTP methods return 400.
- **No keep-alive** — every response sets `Connection: close`; the connection is torn down after each response.
- **Entire file in memory** — the file is `malloc`'d in full before sending; large files will consume significant heap.
- **No path sanitization** — `../` sequences in URLs are not stripped; a request for `/../../../etc/passwd` resolves to `www/../../../etc/passwd`. In practice the leading `www` prefix and the working-directory anchor limit exposure, but this is not hardened.
- **Static MIME detection** — `strstr` matches the extension anywhere in the path string, not just at the end. A file named `notes.html.bak` would be detected as `text/html`.
- **Manual `Content-Length` in error responses** — the byte counts in `send_400` and `send_404` are hardcoded and must be kept in sync with the body strings by hand.

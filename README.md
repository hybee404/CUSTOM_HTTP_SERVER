# Async Boost.Asio HTTP Server

A minimal, single-threaded, **asynchronous** HTTP/1.1 server written in C++ using [Boost.Asio](https://www.boost.org/doc/libs/release/libs/asio/). It accepts multiple client connections concurrently via an async accept loop, parses raw HTTP requests (request line, headers, body), and returns a basic response depending on the request method.

>  **Status:** Work in progress / educational example. Several pieces (see [Known Issues](#known-issues) below) are scaffolded but not fully wired up yet.

---

## Features

- Async TCP accept loop — handles multiple clients without blocking the event loop
- Manual HTTP/1.1 request parsing:
  - Request line (`method`, `path`, `version`)
  - Headers (into a `std::map<std::string, std::string>`)
  - Body, read using `Content-Length`
- Basic method routing:
  - `GET` → canned text response
  - `POST` → parses `application/x-www-form-urlencoded` body into key/value pairs and logs them to stdout
  - Any other method → `405 Method Not Allowed`
- MIME type detection by file extension (`.html`, `.css`, `.js`, `.png`, `.jpg`/`.jpeg`)
- Simple in-memory file cache scaffold (`FileCache`)
- Listens on port **25000**

---

## Requirements

- C++14 or later
- [Boost](https://www.boost.org/) (Asio component — header-only, but you need Boost installed)
- A POSIX or Windows environment supported by Boost.Asio

---

## Build

### Linux / macOS (g++ or clang++)

```bash
g++ -std=c++17 -O2 server.cpp -o server -lboost_system -lpthread
```

> If you're using a version of Boost where Asio is header-only (most modern versions), you may not need `-lboost_system`. Add it back if you get linker errors.

### CMake (example)

```cmake
cmake_minimum_required(VERSION 3.10)
project(async_http_server)

find_package(Boost REQUIRED COMPONENTS system)
add_executable(server server.cpp)
target_link_libraries(server PRIVATE Boost::system pthread)
target_compile_features(server PRIVATE cxx_std_17)
```

---

## Run

```bash
./server
```

Expected output:

```
listening on port 25000
```

The server will then print connection and request info as clients connect:

```
New client: 127.0.0.1:54213
Request: GET / HTTP/1.1
```

---

## Usage

Once running, send it requests with `curl`, a browser, or any HTTP client.

### GET request

```bash
curl http://localhost:25000/
```

Returns a canned `200 OK` response.

### POST request (form data)

```bash
curl -X POST -d "name=John&age=30" http://localhost:25000/submit
```

The server logs the parsed form fields to stdout:

```
--- Form Data Received ---
name: John
age: 30
```

and responds with a canned `200 OK` HTML snippet.

### Unsupported method

```bash
curl -X DELETE http://localhost:25000/
```

Returns `405 Method Not Allowed`.

---

## Project Structure

```
.
├── server.cpp     # single-file implementation (session, server, FileCache, main)
└── www/           # (expected) static files directory — see Known Issues
```

The code expects a `./www` directory relative to the working directory for serving static files (e.g. `./www/index.html`), though this behavior is currently incomplete (see below).

---

## Code Overview

| Component | Responsibility |
|---|---|
| `HttpRequest` | Plain struct holding parsed method, path, version, headers, and body |
| `FileCache` | In-memory cache mapping file paths to their content, content-type, and last-modified time |
| `session` | Represents a single client connection; owns the socket, reads/parses the request, and sends a response |
| `server` | Owns the `tcp::acceptor` and spawns a new `session` for each incoming connection |
| `main()` | Boots the `io_context`, starts the server on port 25000, and runs the event loop |

### Request lifecycle

1. `server::accept_connection()` asynchronously accepts a new socket and hands it to a new `session`.
2. `session::run()` → `session::read_request()`:
   - Reads until `\r\n\r\n` (end of headers) via `async_read_until`.
   - Parses the request line and headers.
   - If `Content-Length` is present, reads the remaining body bytes.
   - Branches on method (`GET` / `POST` / other) and calls `send_response()`.
3. `session::send_response()` builds and writes an HTTP response via `async_write`, then closes the socket (`Connection: close` — one request per connection, no keep-alive).

---

## Known Issues

This is a working draft, and a few parts don't yet behave as their code layout suggests:

- **`FileCache` is unused.** It's defined and instantiated (`g_file_cache`), but `send_response()` never calls `store()` / `get()` / `contains()` on it — no caching actually happens.
- **Static file serving is dead code.** `send_response()` opens and reads a file from `./www` based on the request path and detects its MIME type, but the result (`file_body`, `content_type`) is discarded — the response actually sent is built from the canned string set earlier in `read_request()` (e.g. `"This is a get request"`), always with `Content-Type: text/html`.
- **No URL-decoding.** POST form parsing replaces `+` with spaces but does not decode `%XX` percent-escapes, so encoded characters will come through raw.
- **Blocking calls inside async handlers.** `boost::asio::read()` (synchronous) is called from within the `async_read_until` completion handler when reading the body — this blocks the event-loop thread while waiting for body bytes, defeating part of the purpose of using async I/O.
- **No input validation on `Content-Length`.** A malformed or malicious value could throw (`std::stoul`) or request an unreasonable amount of data.
- **No keep-alive / persistent connections.** Every response closes the socket, even if the client requested `Connection: keep-alive`.
- **Single-threaded `io_context`.** `io.run()` is called once on the main thread; the server won't use multiple cores unless you run `io.run()` from multiple threads.
- **No timeouts.** A slow or malicious client that never sends `\r\n\r\n` will hold a session open indefinitely.

---

## Suggested Next Steps

- Wire `send_response()` to actually serve files from `./www` and use `FileCache` to avoid re-reading unchanged files from disk.
- Replace the blocking body read with `async_read` to keep the whole request lifecycle non-blocking.
- Add proper URL-decoding for form data.
- Add keep-alive support and per-request timeouts.
- Consider running `io.run()` on a thread pool for multi-core scalability.

---

## License

Add your license of choice here (MIT, Apache-2.0, etc.).
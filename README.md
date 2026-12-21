# Mesh Cache

Mesh Cache is a C++17 content-addressed cache with a TCP-based peer-to-peer transfer mechanism. Files are identified by their SHA-256 hash, stored by hash, and transferred between cache peers with integrity verification.

The project currently supports local content storage, deduplication, a multithreaded TCP server, single-peer downloads, and sequential lookup across multiple configured peers.

## Features

- **SHA-256 content addressing:** each object is identified by the SHA-256 hash of its contents.
- **Content deduplication:** identical file contents map to the same stored object.
- **Object integrity checks:** stored and downloaded content is checked against its expected SHA-256 hash.
- **TCP transfer:** peers request objects using a simple `GET <hash>` protocol.
- **Streaming downloads:** file data is transferred in chunks rather than being loaded entirely into memory.
- **Multithreaded server:** the server handles connected clients in separate worker threads.
- **Concurrent local writes:** `ContentStore` uses per-hash mutexes to coordinate writes to the same object within one store instance.
- **Multi-peer lookup:** the client can try a list of peers in order and stop after one successfully supplies the object.

## Requirements

The current implementation targets Linux (including Ubuntu on WSL) and requires:

- A C++17-compatible compiler, such as GCC
- CMake 3.16 or newer
- OpenSSL development libraries
- POSIX sockets and pthread support

On Ubuntu or WSL, install the build dependencies with:

```bash
sudo apt update
sudo apt install build-essential cmake libssl-dev
```

## Build

Clone the repository and enter the project directory:

```bash
git clone https://github.com/ch474ff/mesh-cache.git
cd mesh-cache
```

Configure and build:

```bash
cmake -S . -B build
cmake --build build
```

The executable is created at:

```text
build/mesh-cache
```

## Run tests

Build the project first, then run the registered tests with CTest:

```bash
cmake --build build
ctest --test-dir build --output-on-failure
```

The current test target exercises concurrent writes to the content store.

## Command-line usage

Run the executable without arguments to display the available commands:

```bash
./build/mesh-cache
```

### Calculate a file's hash

```bash
./build/mesh-cache hash <file>
```

Example:

```bash
./build/mesh-cache hash sample.txt
```

### Store a file in a local cache

```bash
./build/mesh-cache put <cache-dir> <file>
```

Example:

```bash
./build/mesh-cache put cache-a sample.txt
```

The command prints the SHA-256 hash of the stored object. Objects are stored under the cache directory's `objects/` subdirectory, using the normalized hash as the filename.

### Check whether an object exists

```bash
./build/mesh-cache exists <cache-dir> <hash>
```

### Get an object's local storage path

```bash
./build/mesh-cache get <cache-dir> <hash>
```

### Start a peer server

```bash
./build/mesh-cache server <cache-dir> <port>
```

Example:

```bash
./build/mesh-cache server cache-a 5001
```

The server listens for TCP clients and serves objects found in the specified cache.

### Fetch an object from one peer

```bash
./build/mesh-cache fetch <cache-dir> <host> <port> <hash>
```

Example:

```bash
./build/mesh-cache fetch local-cache 127.0.0.1 5001 <hash>
```

### Fetch an object from multiple peers

```bash
./build/mesh-cache fetch-many <cache-dir> <hash> <host1> <port1> [<host2> <port2> ...]
```

Peers are tried in the order supplied. If a peer cannot be reached or reports that the object is missing, the client moves to the next peer. After a successful transfer, the downloaded file is hash-verified and stored in the local cache.

## Multi-peer demo (three local peers)

This demo runs three independent cache servers on one Linux/WSL machine. It stores the test object only in Peer B so that the client first misses on Peer A and then finds the object on Peer B.

### 1. Create the caches and sample file

```bash
mkdir -p cache1 cache2 cache3 local-cache
echo "Hello from Peer B - Multi Peer Test" > peer-test.txt
```

### 2. Store the object only in Peer B

```bash
./build/mesh-cache put cache2 peer-test.txt
```

Copy the hash printed by the command. Use that value in place of `<hash>` below.

### 3. Start the three servers

Open three terminal windows in the project directory.

Terminal 1:

```bash
./build/mesh-cache server cache1 5001
```

Terminal 2:

```bash
./build/mesh-cache server cache2 5002
```

Terminal 3:

```bash
./build/mesh-cache server cache3 5003
```

### 4. Request the object from all three peers

In a fourth terminal, run:

```bash
./build/mesh-cache fetch-many local-cache <hash> 127.0.0.1 5001 127.0.0.1 5002 127.0.0.1 5003
```

Expected behavior:

1. Peer A (`5001`) responds that the object was not found.
2. Peer B (`5002`) has the object and sends it to the client.
3. The client verifies the downloaded SHA-256 hash and stores the object in `local-cache`.
4. Peer C (`5003`) is not contacted because the lookup has already succeeded.

Verify the local copy:

```bash
./build/mesh-cache exists local-cache <hash>
```

Stop each server with `Ctrl+C` when finished.

## TCP protocol overview

The client sends a newline-terminated request:

```text
GET <64-character-SHA-256-hash>
```

The server responds with one of these headers:

```text
OK <file-size-in-bytes>
ERR NOT_FOUND
ERR BAD_REQUEST
ERR INTERNAL
```

For an `OK` response, the server streams exactly the advertised number of file bytes. The client writes the data to a temporary file, verifies its SHA-256 hash, and then stores the verified object in its local content store.

## Project layout

```text
mesh-cache/
├── CMakeLists.txt
├── include/
│   ├── content_store.hpp
│   ├── hash.hpp
│   ├── protocol.hpp
│   ├── tcp_client.hpp
│   ├── tcp_server.hpp
│   └── tcp_utils.hpp
├── src/
│   ├── content_store.cpp
│   ├── hash.cpp
│   ├── main.cpp
│   ├── protocol.cpp
│   ├── tcp_client.cpp
│   ├── tcp_server.cpp
│   └── tcp_utils.cpp
└── tests/
    └── test_race.cpp
```

## Current limitations

- Peer addresses and ports are supplied manually; automatic peer discovery is not implemented.
- Multi-peer lookup is sequential, not parallel.
- The server currently binds to `127.0.0.1`, so the current setup is intended for local-machine/WSL testing rather than LAN-wide peer connections.
- Per-hash mutexes coordinate writes made through the same `ContentStore` instance. They do not provide cross-process locking for multiple independent processes sharing one cache directory.
- Storage eviction, cache quotas, replication policies, and chunk-level deduplication are not currently implemented.

## Possible future extensions

- Automatic peer discovery
- Parallel peer lookup and download-source selection
- Transfer throughput and latency measurements
- LRU-based cache eviction or garbage collection
- Chunk-level deduplication
- Container-based multi-peer testing

## License

No license has been specified for this repository yet.

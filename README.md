# Mini C2 Lab — Go Server + C Agent

A minimal Command & Control (C2) framework built for educational purposes, to understand the architecture behind post-exploitation tooling: a server that tracks connected agents and sends them commands, and a lightweight agent that executes them and reports back.

> **Disclaimer / Ethical use**
> This project is a learning exercise in network programming, concurrency and protocol design. It is intended to run **only against machines you own or have explicit authorization to test** (e.g. your own lab VMs). It is not a tool for unauthorized access to systems you do not control, and the author does not condone such use.

## Overview

The system has two components:

- **Server (Go)** — accepts TCP connections from agents, keeps track of which ones are connected, and lets an operator send them shell commands and read back the results.
- **Agent (C)** — connects to the server, sends periodic keep-alive messages so the server knows it's still online, and executes any command it receives via `popen`, returning the output.

Communication uses a small custom binary protocol over raw TCP sockets (no HTTP, no TLS yet — see **Limitations** below).

## Architecture

```
 +------------------+         TCP socket          +------------------+
 |   Go Server      | <-------------------------> |    C Agent       |
 |  (operator side) |      length-prefixed        | (target machine) |
 +------------------+      framed messages        +------------------+
```

- Each new agent connection is logged to `agents.json` (one JSON object per line) with its ID, address and connection status.
- A dedicated goroutine/thread pair handles reading and writing for each connection concurrently, synchronized via channels (Go side) and a mutex (C side) to avoid interleaved writes on the socket.

## Wire protocol

Every message is **length-prefixed**: a 4-byte big-endian unsigned integer giving the length of what follows, then the payload itself.

```
[ 4 bytes: length (uint32, big-endian) ][ 1 byte: message type ][ N bytes: content ]
```

Message types currently in use:

| Byte | Meaning            | Sent by |
|------|--------------------|---------|
| `K`    | Keep-alive         | Agent   |
| `R`    | Command response   | Agent   |
| `E`    | Error              | Agent   |
| `C`    | Normal command     | Server  |

The agent sends a keep-alive (`K`) every 10 seconds on a separate thread; the server resets its read deadline (20s) each time it receives any message, so a silent agent is detected and can be marked offline.

## Building and running

**Server:**
```bash
cd server
go run main.go
# Listens on :2121 by default
```

![Small example](docs/small_example.png)

**Agent:**
```bash
cd agent
gcc main.c -o agent -lpthread
./agent
# Connects to 127.0.0.1:2121 by default — edit the `ip` constant to point elsewhere
```

Once an agent connects, the server's operator console lets you type a command, which is sent to the (single, currently hardcoded) connected agent; the output is printed back.

## Known limitations / possible extensions

- **Local network only (by design, for now).** The agent currently targets a hardcoded IP. Running it across machines on the same LAN only requires changing that IP to the server's local address and making sure the firewall allows the port. Reaching it from *outside* the local network would additionally require either port forwarding on the router (plus likely a dynamic DNS service, since most home IPs aren't static) or, more realistically for a lab setup, deploying the server on a small cloud VM with a public IP. This wasn't implemented, as it's not needed to demonstrate the core networking/concurrency concepts.
- **Single agent targeting.** The operator console currently sends commands to whichever agent connection is reading from stdin — there's no agent selection yet. A real multi-agent dashboard would need each agent's commands routed through its own channel rather than shared stdin.
- **No encryption yet.** Traffic is sent in plaintext. The natural next step would be wrapping the socket in TLS (Go's `crypto/tls` + OpenSSL on the C side) or, as a faster interim step, a shared-key symmetric cipher (AES) at the application layer.
- **Graceful disconnect (`D` / stop message) not yet implemented** — connections currently end when a read/write fails (socket closed, timeout), not via an explicit "stop" handshake.
- **No graphical interface.** All interaction happens over the terminal. A web dashboard (agent list, per-agent console) is a planned future iteration.

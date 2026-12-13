# C++ gRPC Trading System

A beginner-friendly C++ trading demo that demonstrates four types of gRPC communication using Protocol Buffers:

1. Unary RPC
2. Server streaming RPC
3. Client streaming RPC
4. Bidirectional streaming RPC

The server exposes a local trading service on port `50051`, and the client connects through an insecure HTTP/2 gRPC channel.

## Features

- Unary stock-price lookup with API-key metadata authentication
- Live stock-price updates streamed from the server
- Multiple trade orders streamed from the client
- A simultaneous, bidirectional trading-chat stream
- CMake-generated gRPC and Protobuf C++ bindings

## Architecture

```text
src/client.cpp
      |
      | gRPC over HTTP/2
      v
src/server.cpp
      |
      | Implements TradingEngine
      v
proto/trading.proto
```

`proto/trading.proto` is the source-of-truth interface. CMake runs `protoc` and `grpc_cpp_plugin` to generate the C++ message and service classes used by the server and client.

## RPC Types

| RPC | Request | Response | Purpose |
|---|---|---|---|
| `GetStockPrice` | `StockRequest` | `StockQuote` | Returns one stock quote and validates the API key |
| `WatchStock` | `StockRequest` | Stream of `StockQuote` | Sends five live price updates |
| `ExecuteBatchOrders` | Stream of `TradeOrder` | `BatchSummary` | Receives an order batch and returns totals |
| `LiveTradeChat` | Stream of `ChatMessage` | Stream of `ChatMessage` | Exchanges messages in both directions |

## Prerequisites

The project requires:

- C++17-compatible compiler
- CMake 3.15 or newer
- gRPC C++ libraries and headers
- Protocol Buffers
- `protoc`
- `grpc_cpp_plugin`
- `pkg-config`
- POSIX threads

### Ubuntu/Debian packages

```bash
sudo apt update
sudo apt install -y build-essential cmake pkg-config \
  libprotobuf-dev protobuf-compiler \
  libgrpc++-dev protobuf-compiler-grpc
```

Verify the required executables:

```bash
which cmake g++ protoc grpc_cpp_plugin pkg-config
```

## Project Structure

```text
.
├── CMakeLists.txt          # Build configuration and gRPC code generation
├── README.md
├── proto/
│   ├── trading.proto       # Protobuf service and message definitions
│   ├── trading.pb.*        # Generated message bindings
│   └── trading.grpc.pb.*   # Generated gRPC bindings
└── src/
    ├── server.cpp          # TradingEngine server implementation
    └── client.cpp          # Client for all four RPC patterns
```

The `build/` directory is generated locally and should not be committed.

## Build the Project

From the project root:

```bash
mkdir -p build
cd build
cmake ..
cmake --build .
```

For a clean rebuild:

```bash
cd build
make clean
cmake ..
cmake --build .
```

The build creates two executables:

```text
build/server
build/client
```

## Run the Demo

Open two terminals.

### Terminal 1: Start the server

```bash
cd <project-directory>/build
./server
```

Expected output:

```text
=== C++ gRPC Server listening on 0.0.0.0:50051 ===
```

Keep this terminal running.

### Terminal 2: Run the client

```bash
cd <project-directory>/build
./client
```

The client runs all demonstrations sequentially:

1. Requests the NVDA stock price
2. Streams five AAPL price ticks
3. Sends three trade orders
4. Exchanges chat messages with the trading bot

## Authentication

The unary `GetStockPrice` RPC requires this metadata header:

```text
x-api-key: secret-token-123
```

The client attaches the header in `ClientContext::AddMetadata()`. The server checks it in `TradingEngineImpl::GetStockPrice()` and rejects missing or incorrect values with `UNAUTHENTICATED`.

> This is demonstration authentication only. Do not use the hard-coded API key or insecure credentials in production.

## RPC Examples

### Unary RPC

The client creates a `StockRequest`, sends it, and receives one `StockQuote`.

```cpp
Status status = stub_->GetStockPrice(&context, request, &response);
```

The call has a two-second deadline configured through `ClientContext::set_deadline()`.

### Server Streaming RPC

The server sends five updates through `ServerWriter<StockQuote>`:

```cpp
writer->Write(quote);
```

The client uses `ClientReader<StockQuote>::Read()` until the server closes the stream.

### Client Streaming RPC

The client writes multiple `TradeOrder` messages:

```cpp
writer->Write(order);
writer->WritesDone();
```

The server reads until the stream ends, then returns one `BatchSummary`.

### Bidirectional Streaming RPC

The client sends messages on a background thread while the main thread reads server replies. The server reads each `ChatMessage` and immediately returns an acknowledgment.

## Build and Generated Code Details

CMake watches `proto/trading.proto`. When it changes, CMake invokes:

```bash
protoc \
  --grpc_out=<build-directory> \
  --cpp_out=<build-directory> \
  --plugin=protoc-gen-grpc=grpc_cpp_plugin \
  proto/trading.proto
```

This generates:

- `trading.pb.h`
- `trading.pb.cc`
- `trading.grpc.pb.h`
- `trading.grpc.pb.cc`

Both executables link the `trading_proto` library and the gRPC, Protobuf, and POSIX thread libraries.

## Troubleshooting

### `port is already in use`

Another process may already be listening on port `50051`:

```bash
sudo lsof -i :50051
```

Stop the existing process or change `server_address` in `src/server.cpp` and `localhost:50051` in `src/client.cpp` consistently.

### `Connection refused`

Make sure the server is running before starting the client:

```bash
./server
```

Then run `./client` in another terminal.

### CMake cannot find gRPC or Protobuf

Confirm that required packages are installed and that `pkg-config` can locate them:

```bash
pkg-config --modversion protobuf
pkg-config --modversion grpc++
```

If dependencies are in custom locations, add their paths to `CMAKE_PREFIX_PATH` or configure environment variables used by `pkg-config`.

### `protoc` or `grpc_cpp_plugin` is missing

Verify their locations:

```bash
which protoc
which grpc_cpp_plugin
```

You may need to install `protobuf-compiler-grpc` or build gRPC from source for your system.

### The server does not receive authentication

Confirm that the client uses exactly:

```text
x-api-key: secret-token-123
```

The server compares metadata names and values without accepting alternate API keys.

## Production Considerations

This repository is an educational demo. For a production system, consider:

- TLS and mutually authenticated channels
- A real authentication and authorization system
- Durable order storage and idempotency
- Cancellation and deadline propagation throughout the call chain
- Structured logging and metrics
- Graceful server shutdown
- Backpressure and bounded stream processing
- Health checks and load balancing
- Concurrency and thread-safety testing
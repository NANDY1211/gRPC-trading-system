#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <chrono>

#include <grpcpp/grpcpp.h>
#include "../proto/trading.grpc.pb.h"

// gRPC core namespaces
using grpc::Server;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::ServerReader;
using grpc::ServerWriter;
using grpc::ServerReaderWriter;
using grpc::Status;
using grpc::StatusCode;


// Our generated Protobuf namespaces
using trading::TradingEngine;
using trading::StockRequest;
using trading::StockQuote;
using trading::TradeOrder;
using trading::BatchSummary;
using trading::ChatMessage;

// Implement the generated Service interface
class TradingEngineImpl final : public TradingEngine::Service {
public:

    // =========================================================================
    // 1. UNARY RPC: Get single stock price + Read Client Metadata
    // =========================================================================
    Status GetStockPrice(ServerContext* context, 
                         const StockRequest* request, 
                         StockQuote* response) override {
        
        // PRACTICAL SKILL: Reading Metadata (e.g., Auth token) sent by Client
        const auto& client_metadata = context->client_metadata();
        auto auth_iter = client_metadata.find("x-api-key");
        if (auth_iter == client_metadata.end() || auth_iter->second != "secret-token-123") {
            std::cout << "[Server] Unauthorized Unary Call Rejected!\n";
            return Status(StatusCode::UNAUTHENTICATED, "Invalid or missing x-api-key");
        }

        std::string ticker = request->ticker_symbol();
        std::cout << "[Server] Unary Request for ticker: " << ticker << "\n";

        // Populate response using generated setters
        response->set_ticker_symbol(ticker);
        response->set_price(185.42);
        response->set_timestamp(std::time(nullptr));

        return Status::OK;
    }

    // =========================================================================
    // 2. SERVER STREAMING RPC: Push 5 live price updates to the client
    // =========================================================================
    Status WatchStock(ServerContext* context, 
                      const StockRequest* request, 
                      ServerWriter<StockQuote>* writer) override {
        
        std::string ticker = request->ticker_symbol();
        std::cout << "[Server] Starting price stream for: " << ticker << "\n";

        double base_price = 100.0;
        for (int i = 1; i <= 5; ++i) {
            // Check if client cancelled the request or deadline expired!
            if (context->IsCancelled()) {
                std::cout << "[Server] Client cancelled the stream.\n";
                return Status::CANCELLED;
            }

            StockQuote quote;
            quote.set_ticker_symbol(ticker);
            quote.set_price(base_price + (i * 1.5));
            quote.set_timestamp(std::time(nullptr));

            // Push frame over HTTP/2 stream
            writer->Write(quote);
            std::cout << "[Server] Sent price tick #" << i << "\n";

            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }

        return Status::OK;
    }

    // =========================================================================
    // 3. CLIENT STREAMING RPC: Read a stream of orders, return 1 summary
    // =========================================================================
    Status ExecuteBatchOrders(ServerContext* context, 
                              ServerReader<TradeOrder>* reader, 
                              BatchSummary* response) override {
        
        TradeOrder order;
        int order_count = 0;
        int total_shares = 0;

        // reader->Read(&order) blocks until a message arrives, returns false when stream ends
        while (reader->Read(&order)) {
            std::cout << "[Server] Received Order: " << order.quantity() 
                      << " shares of " << order.ticker_symbol() << "\n";
            order_count++;
            total_shares += order.quantity();
        }

        response->set_total_orders_processed(order_count);
        response->set_total_shares_traded(total_shares);

        return Status::OK;
    }

    // =========================================================================
    // 4. BIDIRECTIONAL STREAMING RPC: Read and Write simultaneously
    // =========================================================================
    Status LiveTradeChat(ServerContext* context, 
                         ServerReaderWriter<ChatMessage, ChatMessage>* stream) override {
        
        ChatMessage client_msg;
        while (stream->Read(&client_msg)) {
            std::cout << "[Server Chat] " << client_msg.sender() 
                      << " says: " << client_msg.message() << "\n";

            // Echo a response back down the stream immediately
            ChatMessage reply;
            reply.set_sender("TradingBot");
            reply.set_message("ACK: Processed message '" + client_msg.message() + "'");
            stream->Write(reply);
        }

        return Status::OK;
    }
};

void RunServer() {
    std::string server_address("0.0.0.0:50051");
    TradingEngineImpl service;

    ServerBuilder builder;
    // Listen on port 50051 without TLS (for local learning)
    builder.AddListeningPort(server_address, grpc::InsecureServerCredentials());
    // Register our service implementation
    builder.RegisterService(&service);

    // Assemble and start the server
    std::unique_ptr<Server> server(builder.BuildAndStart());
    std::cout << "=== C++ gRPC Server listening on " << server_address << " ===\n";

    // Block until the server is killed
    server->Wait();
}

int main() {
    RunServer();
    return 0;
}
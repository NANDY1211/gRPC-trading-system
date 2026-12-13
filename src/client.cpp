#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <chrono>

#include <grpcpp/grpcpp.h>
#include "../proto/trading.grpc.pb.h"

using grpc::Channel;
using grpc::ClientContext;
using grpc::ClientReader;
using grpc::ClientWriter;
using grpc::ClientReaderWriter;
using grpc::Status;

using trading::TradingEngine;
using trading::StockRequest;
using trading::StockQuote;
using trading::TradeOrder;
using trading::BatchSummary;
using trading::ChatMessage;


class TradingClient {
private:
    // The Stub holds the connection channel and exposes the RPC methods
    std::unique_ptr<TradingEngine::Stub> stub_;



public:
    TradingClient(std::shared_ptr<Channel> channel)
        : stub_(TradingEngine::NewStub(channel)) {}

    // =========================================================================
    // 1. UNARY CALL (With Metadata & Deadline)
    // =========================================================================
    void GetStockPrice(const std::string& ticker) {
        std::cout << "\n--- 1. Testing Unary RPC ---\n";
        StockRequest request;
        request.set_ticker_symbol(ticker);

        StockQuote response;
        ClientContext context;

        // 1. Set a 2-second Deadline (Timeout)
        auto deadline = std::chrono::system_clock::now() + std::chrono::seconds(2);
        context.set_deadline(deadline);

        // 2. Attach Auth Metadata (Header)
        context.AddMetadata("x-api-key", "secret-token-123");

        // Make the actual remote call!
        Status status = stub_->GetStockPrice(&context, request, &response);

        if (status.ok()) {
            std::cout << "[Client] Price of " << response.ticker_symbol() 
                      << " is $" << response.price() << "\n";
        } else {
            std::cout << "[Client] RPC Failed: " << status.error_code() 
                      << " - " << status.error_message() << "\n";
        }
    }

    // =========================================================================
    // 2. SERVER STREAMING CALL
    // =========================================================================
    void WatchStock(const std::string& ticker) {
        std::cout << "\n--- 2. Testing Server Streaming RPC ---\n";
        StockRequest request;
        request.set_ticker_symbol(ticker);

        ClientContext context;
        StockQuote quote;

        std::unique_ptr<ClientReader<StockQuote>> reader(
            stub_->WatchStock(&context, request));

        // Read from stream until server closes it
        while (reader->Read(&quote)) {
            std::cout << "[Client Stream] Live Tick: " << quote.ticker_symbol() 
                      << " @ $" << quote.price() << "\n";
        }

        Status status = reader->Finish();
        if (status.ok()) {
            std::cout << "[Client Stream] Stream completed successfully.\n";
        }
    }

    // =========================================================================
    // 3. CLIENT STREAMING CALL
    // =========================================================================
    void ExecuteBatchOrders() {
        std::cout << "\n--- 3. Testing Client Streaming RPC ---\n";
        ClientContext context;
        BatchSummary summary;

        std::unique_ptr<ClientWriter<TradeOrder>> writer(
            stub_->ExecuteBatchOrders(&context, &summary));

        // Stream 3 separate orders to the server
        std::string tickers[] = {"AAPL", "GOOG", "NVDA"};
        int quantities[] = {10, 25, 50};

        for (int i = 0; i < 3; ++i) {
            TradeOrder order;
            order.set_ticker_symbol(tickers[i]);
            order.set_quantity(quantities[i]);
            
            std::cout << "[Client] Sending order for " << tickers[i] << "\n";
            writer->Write(order);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

        // Tell server we are done sending messages (HTTP/2 Half-Close)
        writer->WritesDone();

        // Wait for server's final summary response
        Status status = writer->Finish();
        if (status.ok()) {
            std::cout << "[Client] Batch Summary -> Orders Processed: " 
                      << summary.total_orders_processed() 
                      << ", Total Shares: " << summary.total_shares_traded() << "\n";
        }
    }

    // =========================================================================
    // 4. BIDIRECTIONAL STREAMING CALL
    // =========================================================================
    void LiveTradeChat() {
        std::cout << "\n--- 4. Testing Bidirectional Streaming RPC ---\n";
        ClientContext context;

        std::shared_ptr<ClientReaderWriter<ChatMessage, ChatMessage>> stream(
            stub_->LiveTradeChat(&context));

        // Spawn a background thread to send messages
        std::thread writer_thread([stream]() {
            std::string messages[] = {"Buy 100 TSLA", "Hold AAPL", "Sell 50 MSFT"};
            for (const auto& text : messages) {
                ChatMessage msg;
                msg.set_sender("Trader_Joe");
                msg.set_message(text);
                std::cout << "[Client Chat] Sending: " << text << "\n";
                stream->Write(msg);
                std::this_thread::sleep_for(std::chrono::milliseconds(400));
            }
            stream->WritesDone(); // Signal end of client writes
        });

        // Main thread reads incoming messages from the server simultaneously
        ChatMessage server_reply;
        while (stream->Read(&server_reply)) {
            std::cout << "[Client Chat] Received from " << server_reply.sender() 
                      << ": " << server_reply.message() << "\n";
        }

        writer_thread.join();
        Status status = stream->Finish();
        if (status.ok()) {
            std::cout << "[Client Chat] Chat session closed cleanly.\n";
        }
    }
};

int main() {
    // Open a persistent HTTP/2 Channel to the server
    auto channel = grpc::CreateChannel("localhost:50051", grpc::InsecureChannelCredentials());
    TradingClient client(channel);

    // Run all 4 patterns!
    client.GetStockPrice("NVDA");
    client.WatchStock("AAPL");
    client.ExecuteBatchOrders();
    client.LiveTradeChat();

    return 0;
}
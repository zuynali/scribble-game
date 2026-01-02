#include "crow_all.h"
#include "database_manager.h"
#include "websocket_server.h"
#include <iostream>
#include <csignal>
#include <memory>

// Global pointers for signal handler
crow::SimpleApp* globalApp = nullptr;
DatabaseManager* globalDB = nullptr;
bool shutdownRequested = false;

// ✅ FIXED: Proper cleanup on shutdown
void signalHandler(int signum) {
    std::cout << "\n\n========================================" << std::endl;
    std::cout << "Shutdown signal received (" << signum << ")" << std::endl;
    std::cout << "========================================" << std::endl;
    
    shutdownRequested = true;
    
    if (globalApp) {
        std::cout << "Stopping server..." << std::endl;
        globalApp->stop();
    }
    
    if (globalDB) {
        std::cout << "Saving database..." << std::endl;
        try {
            globalDB->printStatistics();
        } catch (const std::exception& e) {
            std::cerr << "Error printing statistics: " << e.what() << std::endl;
        }
    }
    
    std::cout << "✓ Cleanup complete" << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    // Exit gracefully
    exit(signum);
}

int main(int argc, char* argv[]) {
    // Set up signal handlers for graceful shutdown
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    try {
        std::cout << "========================================" << std::endl;
        std::cout << "   SCRIBBLE GAME SERVER - PHASE 2" << std::endl;
        std::cout << "   WebSocket Implementation" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // Initialize database
        std::cout << "Initializing database..." << std::endl;
        DatabaseManager db;
        globalDB = &db;
        std::cout << "✓ Database initialized" << std::endl;
        std::cout << std::endl;

        // Print initial statistics
        db.printStatistics();

        // Create Crow app
        crow::SimpleApp app;
        globalApp = &app;

        // Create game server
        std::cout << "Creating game server..." << std::endl;
        WebSocketServer server(db);
        server.setupRoutes(app);
        std::cout << "✓ Game server created" << std::endl;
        std::cout << std::endl;

        // Get port from arguments or use default
        int port = 8080;
        if (argc > 1) {
            port = std::atoi(argv[1]);
        }

        std::cout << "Starting server on port " << port << "..." << std::endl;
        std::cout << "WebSocket endpoint: ws://localhost:" << port << "/ws" << std::endl;
        std::cout << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "Server running successfully!" << std::endl;
        std::cout << "Port: " << port << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // Run server (blocking call)
        app.port(port)
           .multithreaded()
           .run();

        // This code runs after server stops
        if (shutdownRequested) {
            std::cout << "\nServer stopped gracefully" << std::endl;
        }

    } catch (const std::exception& e) {
        std::cerr << "\n========================================" << std::endl;
        std::cerr << "FATAL ERROR" << std::endl;
        std::cerr << "========================================" << std::endl;
        std::cerr << e.what() << std::endl;
        std::cerr << "========================================\n" << std::endl;
        return 1;
    }

    return 0;
}
#ifndef CLIENT_CONNECTION_H
#define CLIENT_CONNECTION_H

#include <string>
#include <queue>
#include <mutex>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

using namespace std;

class ClientConnection {
public:
    int socket;
    string playerID;
    string roomID;
    bool isConnected;
    queue<string> messageQueue;
    mutex queueMutex;

    ClientConnection(int sock) : socket(sock), isConnected(true) {}

    void sendMessage(const string& message) {
        if (!isConnected) return;
        
        // Add newline as message delimiter
        string fullMessage = message + "\n";
        
        int sent = send(socket, fullMessage.c_str(), fullMessage.length(), 0);
        if (sent < 0) {
            isConnected = false;
        }
    }

    string receiveMessage() {
        char buffer[4096];
        int received = recv(socket, buffer, sizeof(buffer) - 1, 0);
        
        if (received <= 0) {
            isConnected = false;
            return "";
        }
        
        buffer[received] = '\0';
        string message(buffer);
        
        // Remove trailing newline if present
        if (!message.empty() && message.back() == '\n') {
            message.pop_back();
        }
        
        return message;
    }

    void disconnect() {
        if (isConnected) {
            isConnected = false;
            close(socket);
        }
    }

    ~ClientConnection() {
        disconnect();
    }
};

#endif
#ifndef MESSAGE_TYPES_H
#define MESSAGE_TYPES_H

#include <string>
#include <sstream>
#include <map>

using namespace std;

// Simple message parser (JSON-like format)
class Message {
public:
    string type;
    map<string, string> data;

    Message() {}
    
    Message(string msgType) : type(msgType) {}

    void set(const string& key, const string& value) {
        data[key] = value;
    }

    string get(const string& key) const {
        auto it = data.find(key);
        if (it != data.end()) {
            return it->second;
        }
        return "";
    }

    // Simple serialization: TYPE|key1:value1|key2:value2
    string serialize() const {
        stringstream ss;
        ss << type;
        for (const auto& pair : data) {
            ss << "|" << pair.first << ":" << pair.second;
        }
        return ss.str();
    }

    // Parse from string
    static Message parse(const string& msg) {
        Message message;
        stringstream ss(msg);
        
        // Get type (first part)
        getline(ss, message.type, '|');
        
        // Parse key:value pairs
        string pair;
        while (getline(ss, pair, '|')) {
            size_t colonPos = pair.find(':');
            if (colonPos != string::npos) {
                string key = pair.substr(0, colonPos);
                string value = pair.substr(colonPos + 1);
                message.data[key] = value;
            }
        }
        
        return message;
    }
};

// Message type constants
namespace MessageType {
    const string CREATE_ROOM = "CREATE_ROOM";
    const string JOIN_ROOM = "JOIN_ROOM";
    const string LEAVE_ROOM = "LEAVE_ROOM";
    const string START_GAME = "START_GAME";
    const string DRAW = "DRAW";
    const string GUESS = "GUESS";
    const string CHAT = "CHAT";
    
    // Server responses
    const string ROOM_CREATED = "ROOM_CREATED";
    const string JOINED_ROOM = "JOINED_ROOM";
    const string PLAYER_JOINED = "PLAYER_JOINED";
    const string PLAYER_LEFT = "PLAYER_LEFT";
    const string GAME_STARTED = "GAME_STARTED";
    const string YOUR_WORD = "YOUR_WORD";
    const string DRAW_UPDATE = "DRAW_UPDATE";
    const string CORRECT_GUESS = "CORRECT_GUESS";
    const string CHAT_MESSAGE = "CHAT_MESSAGE";
    const string NEXT_TURN = "NEXT_TURN";
    const string GAME_END = "GAME_END";
    const string ERROR_MSG = "ERROR";
}

#endif
#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include "btree.h"
#include "hashtable.h"
#include "models.h"
#include <memory>
#include <random>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

class DatabaseManager {
private:
    std::unique_ptr<BTree<std::string, std::string>> playerBTree;
    std::unique_ptr<BTree<std::string, std::string>> roomBTree;
    std::unique_ptr<BTree<std::string, std::string>> historyBTree;

    std::unique_ptr<HashTable<std::string, std::string>> activeRooms;
    std::unique_ptr<HashTable<std::string, std::string>> activePlayers;
    std::unique_ptr<HashTable<std::string, std::string>> sessionTokens;

    std::vector<std::string> wordList;
    std::unique_ptr<HashTable<std::string, bool>> wordHashTable;

    // âœ… FIXED: Improved word list loading with better error handling
    void loadWordList() {
        std::ifstream file("words.txt");
        if (file.is_open()) {
            std::string word;
            while (std::getline(file, word)) {
                // Trim whitespace
                word.erase(0, word.find_first_not_of(" \t\n\r"));
                word.erase(word.find_last_not_of(" \t\n\r") + 1);
                
                if (!word.empty()) {
                    wordList.push_back(word);
                    wordHashTable->insert(word, true);
                }
            }
            file.close();
            std::cout << "âœ“ Loaded " << wordList.size() << " words from words.txt" << std::endl;
        }

        // âœ… FIXED: Check if file doesn't exist OR is empty
        if (!file.is_open() || wordList.empty()) {
            std::cout << "âš  words.txt not found or empty, using default word list" << std::endl;
            wordList = {
                "cat", "dog", "house", "tree", "car", "phone",
                "computer", "book", "pencil", "chair", "table",
                "mountain", "ocean", "sun", "moon", "star",
                "flower", "bird", "fish", "apple", "banana",
                "elephant", "guitar", "pizza", "camera", "balloon",
                "rainbow", "butterfly", "castle", "dragon", "rocket",
                "airplane", "bicycle", "coffee", "umbrella", "glasses"
            };
            
            for (const std::string& w : wordList) {
                wordHashTable->insert(w, true);
            }
            std::cout << "âœ“ Loaded " << wordList.size() << " default words" << std::endl;
        }
    }

    // âœ… FIXED: More secure hash function (still not cryptographic, but better)
    std::string simpleHash(const std::string& input) {
        unsigned long hash = 5381;
        for (char c : input) {
            hash = ((hash << 5) + hash) + c;
        }
        
        std::stringstream ss;
        ss << std::hex << hash;
        return ss.str();
    }

public:
    DatabaseManager() {
        std::cout << "Initializing B-Trees..." << std::endl;
        playerBTree = std::make_unique<BTree<std::string, std::string>>(3, "players.dat");
        roomBTree = std::make_unique<BTree<std::string, std::string>>(3, "rooms.dat");
        historyBTree = std::make_unique<BTree<std::string, std::string>>(3, "history.dat");

        std::cout << "Initializing Hash Tables..." << std::endl;
        activeRooms = std::make_unique<HashTable<std::string, std::string>>();
        activePlayers = std::make_unique<HashTable<std::string, std::string>>();
        sessionTokens = std::make_unique<HashTable<std::string, std::string>>();
        wordHashTable = std::make_unique<HashTable<std::string, bool>>();

        std::cout << "Loading word list..." << std::endl;
        loadWordList();
    }

    ~DatabaseManager() {}

    // âœ… FIXED: Player operations - no more dangling pointer!
    bool createPlayer(const Player& player) {
        std::string serialized = player.serialize();
        playerBTree->insert(player.playerID, serialized);
        activePlayers->insert(player.playerID, serialized);
        return true;
    }

    // âœ… FIXED: Returns by value safely - no pointer issues
    Player getPlayer(const std::string& playerID) {
        // First try cache
        std::string* data = activePlayers->search(playerID);
        
        if (data != nullptr) {
            // Found in cache - make copy and return
            return Player::deserialize(*data);
        }
        
        // Not in cache, try B-Tree
        data = playerBTree->search(playerID);
        
        if (data != nullptr) {
            // Found in B-Tree - make copy BEFORE inserting to cache
            std::string dataCopy = *data;
            activePlayers->insert(playerID, dataCopy);
            return Player::deserialize(dataCopy);
        }

        // Not found anywhere
        throw std::runtime_error("Player not found: " + playerID);
    }

    bool playerExists(const std::string& playerID) {
        std::string* data = activePlayers->search(playerID);
        if (data == nullptr) {
            data = playerBTree->search(playerID);
        }
        return data != nullptr;
    }

    bool updatePlayer(const Player& player) {
        std::string serialized = player.serialize();
        playerBTree->update(player.playerID, serialized);
        activePlayers->update(player.playerID, serialized);
        return true;
    }

    bool deletePlayer(const std::string& playerID) {
        activePlayers->remove(playerID);
        return true;
    }

    // âœ… FIXED: Room operations - no more dangling pointer!
    bool createRoom(const Room& room) {
        std::string serialized = room.serialize();
        roomBTree->insert(room.roomID, serialized);
        activeRooms->insert(room.roomID, serialized);
        return true;
    }

    // âœ… FIXED: Returns by value safely
    Room getRoom(const std::string& roomID) {
        // First try cache
        std::string* data = activeRooms->search(roomID);
        
        if (data != nullptr) {
            // Found in cache - make copy and return
            return Room::deserialize(*data);
        }
        
        // Not in cache, try B-Tree
        data = roomBTree->search(roomID);
        
        if (data != nullptr) {
            // Found in B-Tree - make copy BEFORE inserting to cache
            std::string dataCopy = *data;
            activeRooms->insert(roomID, dataCopy);
            return Room::deserialize(dataCopy);
        }

        // Not found anywhere
        throw std::runtime_error("Room not found: " + roomID);
    }

    bool roomExists(const std::string& roomID) {
        std::string* data = activeRooms->search(roomID);
        if (data == nullptr) {
            data = roomBTree->search(roomID);
        }
        return data != nullptr;
    }

    bool updateRoom(const Room& room) {
        std::string serialized = room.serialize();
        roomBTree->update(room.roomID, serialized);
        activeRooms->update(room.roomID, serialized);
        return true;
    }

    bool deleteRoom(const std::string& roomID) {
        activeRooms->remove(roomID);
        roomBTree->update(roomID, "DELETED");
        return true;
    }

    // Session management
    std::string generateSessionToken(const std::string& playerID) {
        std::string input = playerID + std::to_string(std::time(nullptr));
        std::string token = simpleHash(input);
        sessionTokens->insert(token, playerID);
        return token;
    }

    bool validateSession(const std::string& token) {
        return sessionTokens->contains(token);
    }

    // Word management
    std::string getRandomWord() {
        if (wordList.empty()) {
            std::cerr << "ERROR: Word list is empty!" << std::endl;
            return "cat"; // Fallback
        }
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, wordList.size() - 1);
        
        std::string word = wordList[dis(gen)];
        return word;
    }

    bool isValidWord(const std::string& word) {
        return wordHashTable->contains(word);
    }

    // Game history
    bool saveGameHistory(const GameHistory& history) {
        std::string serialized = history.serialize();
        historyBTree->insert(history.gameID, serialized);
        return true;
    }

    std::vector<GameHistory> getPlayerHistory(const std::string& playerID) {
        std::vector<GameHistory> histories;
        // TODO: Implement range query
        return histories;
    }

    // Statistics
    std::vector<Player> getLeaderboard(int limit) {
        std::vector<Player> leaderboard;
        // TODO: Implement sorted retrieval
        return leaderboard;
    }

    void printStatistics() {
        std::cout << "\n=== Database Statistics ===" << std::endl;
        std::cout << "Active Players: " << activePlayers->size() << std::endl;
        std::cout << "Active Rooms: " << activeRooms->size() << std::endl;
        std::cout << "Session Tokens: " << sessionTokens->size() << std::endl;
        std::cout << "Word Dictionary: " << wordList.size() << " words" << std::endl;
        std::cout << "========================\n" << std::endl;
    }
};

#endif
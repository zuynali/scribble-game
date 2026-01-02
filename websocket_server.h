#ifndef WEBSOCKET_SERVER_H
#define WEBSOCKET_SERVER_H

#include "crow_all.h"
#include "json.hpp"
#include "database_manager.h"
#include "game_logic.h"
#include "webrtc_signaling.h"
#include <set>
#include <map>
#include <mutex>
#include <random>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <thread>
#include <chrono>
#include <future>
#include <atomic>

using json = nlohmann::json;

class WebSocketServer
{
private:
    DatabaseManager &db;

    // Connection tracking
    std::map<crow::websocket::connection *, std::string> connToPlayer;
    std::map<std::string, crow::websocket::connection *> playerToConn;
    std::map<std::string, std::set<crow::websocket::connection *>> roomConnections;

    // ✅ FIXED: Timer tracking with proper thread management
    std::map<std::string, std::future<void>> roomTimers;
    std::map<std::string, std::atomic<bool>> timerActive;
    std::map<std::string, std::chrono::steady_clock::time_point> turnStartTimes;

    // ✅ NEW: WebRTC Signaling
    WebRTCSignaling webrtcSignaling;

    // Thread safety
    std::mutex connectionsMutex;
    std::mutex timerMutex;

    // Random number generator for room IDs
    std::random_device rd;
    std::mt19937 gen;

public:
    WebSocketServer(DatabaseManager &database)
        : db(database), gen(rd()) {}

    ~WebSocketServer()
    {
        // ✅ FIXED: Properly stop all timers before destruction
        std::lock_guard<std::mutex> lock(timerMutex);
        for (auto &pair : timerActive)
        {
            pair.second.store(false);
        }
        // Wait for all futures to complete
        for (auto &pair : roomTimers)
        {
            if (pair.second.valid())
            {
                pair.second.wait();
            }
        }
        roomTimers.clear();
    }

    // Generate unique room ID
    std::string generateRoomID()
    {
        const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        std::uniform_int_distribution<> dis(0, chars.length() - 1);

        std::string roomID;
        int attempts = 0;
        do
        {
            roomID = "";
            for (int i = 0; i < 6; i++)
            {
                roomID += chars[dis(gen)];
            }
            if (++attempts > 100)
            {
                throw std::runtime_error("Failed to generate unique room ID");
            }
        } while (db.roomExists(roomID));

        return roomID;
    }

    // Generate unique player ID
    std::string generatePlayerID()
    {
        return "P_" + std::to_string(std::time(nullptr)) + "_" + std::to_string(rand() % 10000);
    }

    // ✅ FIXED: Proper timer implementation with time tracking
    void startTurnTimer(const std::string &roomID)
    {
        // Stop existing timer if any
        stopTurnTimer(roomID);

        std::lock_guard<std::mutex> lock(timerMutex);
        
        // Record start time for score calculation
        turnStartTimes[roomID] = std::chrono::steady_clock::now();
        
        // Create atomic bool for this room
        timerActive[roomID].store(true);

        // ✅ FIXED: Use std::async instead of detached threads
        roomTimers[roomID] = std::async(std::launch::async, [this, roomID]()
        {
            CROW_LOG_INFO << "⏰ Timer started for room " << roomID;
            auto endTime = std::chrono::steady_clock::now() + 
                          std::chrono::seconds(GameLogic::TURN_DURATION);
            
            while (timerActive[roomID].load(std::memory_order_acquire))
            {
                auto now = std::chrono::steady_clock::now();
                auto remaining = std::chrono::duration_cast<std::chrono::seconds>(endTime - now);
                
                // Send time updates to clients every 5 seconds
                if (remaining.count() > 0 && remaining.count() % 5 == 0)
                {
                    json timeUpdate = {
                        {"type", "TIME_UPDATE"},
                        {"remaining", remaining.count()}
                    };
                    broadcastToRoom(roomID, timeUpdate);
                }
                
                if (now >= endTime)
                {
                    // Time's up! Move to next turn
                    CROW_LOG_INFO << "⏰ Timer expired for room " << roomID;
                    
                    try
                    {
                        Room room = db.getRoom(roomID);
                        if (room.status == "IN_PROGRESS")
                        {
                            nextTurn(roomID);
                        }
                    }
                    catch (const std::exception& e)
                    {
                        CROW_LOG_ERROR << "Error in timer callback: " << e.what();
                    }
                    break;
                }
                
                // Sleep for 1 second
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            
            CROW_LOG_INFO << "⏰ Timer stopped for room " << roomID;
        });
    }

    // ✅ FIXED: Proper timer cleanup
    void stopTurnTimer(const std::string &roomID)
    {
        std::lock_guard<std::mutex> lock(timerMutex);

        // Signal timer to stop
        auto activeIt = timerActive.find(roomID);
        if (activeIt != timerActive.end())
        {
            activeIt->second.store(false, std::memory_order_release);
        }

        // Wait for timer thread to finish
        auto timerIt = roomTimers.find(roomID);
        if (timerIt != roomTimers.end() && timerIt->second.valid())
        {
            try
            {
                timerIt->second.wait();
            }
            catch (const std::exception& e)
            {
                CROW_LOG_ERROR << "Error stopping timer: " << e.what();
            }
            roomTimers.erase(timerIt);
        }

        // Clean up tracking data
        timerActive.erase(roomID);
        turnStartTimes.erase(roomID);
    }

    // ✅ FIXED: Calculate actual time remaining
    int getTimeRemaining(const std::string& roomID)
    {
        std::lock_guard<std::mutex> lock(timerMutex);
        
        auto it = turnStartTimes.find(roomID);
        if (it == turnStartTimes.end())
        {
            return 0;
        }
        
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - it->second);
        int remaining = GameLogic::TURN_DURATION - elapsed.count();
        
        return std::max(0, remaining);
    }

    // Send JSON message to specific connection
    void sendToConnection(crow::websocket::connection *conn, const json &msg)
    {
        if (conn)
        {
            try
            {
                conn->send_text(msg.dump());
            }
            catch (const std::exception &e)
            {
                CROW_LOG_ERROR << "Error sending message: " << e.what();
            }
        }
    }

    // Send to specific player
    void sendToPlayer(const std::string &playerID, const json &msg)
    {
        std::lock_guard<std::mutex> lock(connectionsMutex);

        auto it = playerToConn.find(playerID);
        if (it != playerToConn.end())
        {
            sendToConnection(it->second, msg);
        }
    }

    // Broadcast to all players in a room
    void broadcastToRoom(const std::string &roomID, const json &msg,
                         const std::string &excludePlayerID = "")
    {
        std::vector<crow::websocket::connection *> connsToSend;

        {
            std::lock_guard<std::mutex> lock(connectionsMutex);

            auto it = roomConnections.find(roomID);
            if (it == roomConnections.end())
                return;

            for (auto *conn : it->second)
            {
                auto playerIt = connToPlayer.find(conn);
                if (playerIt != connToPlayer.end())
                {
                    if (excludePlayerID.empty() || playerIt->second != excludePlayerID)
                    {
                        connsToSend.push_back(conn);
                    }
                }
            }
        }

        std::string serialized = msg.dump();
        for (auto *conn : connsToSend)
        {
            try
            {
                conn->send_text(serialized);
            }
            catch (const std::exception &e)
            {
                CROW_LOG_ERROR << "Error broadcasting: " << e.what();
            }
        }
    }

    // Send error message
    void sendError(crow::websocket::connection *conn, const std::string &errorMsg)
    {
        json error = {
            {"type", "ERROR"},
            {"message", errorMsg}};
        sendToConnection(conn, error);
    }

    void handleCreateRoom(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string playerName = data["playerName"];
            std::string playerID = generatePlayerID();

            Player player;
            player.playerID = playerID;
            player.username = playerName;
            player.totalScore = 0;
            player.gamesPlayed = 0;
            player.lastActive = std::time(nullptr);
            db.createPlayer(player);

            Room room;
            room.roomID = generateRoomID();
            room.hostPlayerID = playerID;
            room.playerIDs.push_back(playerID);
            room.maxPlayers = GameLogic::MAX_PLAYERS;
            room.maxRounds = GameLogic::DEFAULT_ROUNDS;
            room.round = 0;
            room.status = "WAITING";
            room.createdAt = std::time(nullptr);
            room.scores[playerID] = 0;
            db.createRoom(room);

            // ✅ Add player to WebRTC signaling
            webrtcSignaling.addPeer(playerID, room.roomID);

            {
                std::lock_guard<std::mutex> lock(connectionsMutex);
                connToPlayer[conn] = playerID;
                playerToConn[playerID] = conn;
                roomConnections[room.roomID].insert(conn);
            }

            json response = {
                {"type", "ROOM_CREATED"},
                {"roomID", room.roomID},
                {"playerID", playerID},
                {"playerName", playerName},
                {"players", json::array()}};

            for (const auto &pid : room.playerIDs)
            {
                try
                {
                    Player p = db.getPlayer(pid);
                    response["players"].push_back({{"playerID", p.playerID},
                                                   {"username", p.username},
                                                   {"score", room.scores[pid]}});
                }
                catch (const std::exception& e)
                {
                    CROW_LOG_WARNING << "Error getting player: " << e.what();
                }
            }

            sendToConnection(conn, response);
            CROW_LOG_INFO << "✓ Room created: " << room.roomID << " by " << playerName;
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error creating room: " << e.what();
            sendError(conn, "Failed to create room: " + std::string(e.what()));
        }
    }

    void handleJoinRoom(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string roomID = data["roomID"];
            std::string playerName = data["playerName"];

            Room room = db.getRoom(roomID);

            if (room.playerIDs.size() >= static_cast<size_t>(room.maxPlayers))
            {
                sendError(conn, "Room is full");
                return;
            }

            if (room.status != "WAITING")
            {
                sendError(conn, "Game already started");
                return;
            }

            std::string playerID = generatePlayerID();
            Player player;
            player.playerID = playerID;
            player.username = playerName;
            player.totalScore = 0;
            player.gamesPlayed = 0;
            player.lastActive = std::time(nullptr);
            db.createPlayer(player);

            room.playerIDs.push_back(playerID);
            room.scores[playerID] = 0;
            db.updateRoom(room);

            // ✅ Add player to WebRTC signaling
            webrtcSignaling.addPeer(playerID, roomID);

            {
                std::lock_guard<std::mutex> lock(connectionsMutex);
                connToPlayer[conn] = playerID;
                playerToConn[playerID] = conn;
                roomConnections[roomID].insert(conn);
            }

            json players = json::array();
            for (const auto &pid : room.playerIDs)
            {
                try
                {
                    Player p = db.getPlayer(pid);
                    players.push_back({{"playerID", p.playerID},
                                       {"username", p.username},
                                       {"score", room.scores[pid]}});
                }
                catch (const std::exception& e)
                {
                    CROW_LOG_WARNING << "Error getting player: " << e.what();
                }
            }

            json response = {
                {"type", "JOINED_ROOM"},
                {"roomID", roomID},
                {"playerID", playerID},
                {"playerName", playerName},
                {"hostPlayerID", room.hostPlayerID},
                {"players", players}};
            sendToConnection(conn, response);

            // ✅ Send WebRTC peer list to new player
            std::vector<std::string> peers = webrtcSignaling.getPeersInRoom(roomID);
            json peerMessage = {
                {"type", "WEBRTC_PEERS"},
                {"peers", peers}
            };
            sendToConnection(conn, peerMessage);

            json broadcast = {
                {"type", "PLAYER_JOINED"},
                {"playerID", playerID},
                {"playerName", playerName},
                {"totalPlayers", room.playerIDs.size()},
                {"players", players}};
            broadcastToRoom(roomID, broadcast, playerID);

            CROW_LOG_INFO << "✓ " << playerName << " joined room " << roomID;
        }
        catch (const std::runtime_error &e)
        {
            sendError(conn, e.what());
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error joining room: " << e.what();
            sendError(conn, "Failed to join room: " + std::string(e.what()));
        }
    }

    void handleStartGame(crow::websocket::connection *conn, const json &data)
    {
        CROW_LOG_INFO << "START_GAME request received";

        try
        {
            std::string playerID, roomID;
            {
                std::lock_guard<std::mutex> lock(connectionsMutex);

                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end())
                {
                    CROW_LOG_ERROR << "Connection not found in map";
                    sendError(conn, "Invalid connection");
                    return;
                }

                playerID = it->second;

                for (const auto &pair : roomConnections)
                {
                    if (pair.second.count(conn) > 0)
                    {
                        roomID = pair.first;
                        break;
                    }
                }

                if (roomID.empty())
                {
                    CROW_LOG_ERROR << "Room not found for player: " << playerID;
                    sendError(conn, "Not in a room");
                    return;
                }
            }

            Room room = db.getRoom(roomID);

            if (room.hostPlayerID != playerID)
            {
                sendError(conn, "Only host can start game");
                return;
            }

            if (room.playerIDs.size() < 2)
            {
                sendError(conn, "Need at least 2 players");
                return;
            }

            room.status = "IN_PROGRESS";
            room.round = 1;
            room.currentDrawerID = room.playerIDs[0];
            room.currentWord = db.getRandomWord();
            db.updateRoom(room);

            std::string drawerName = "Someone";
            try
            {
                Player drawer = db.getPlayer(room.currentDrawerID);
                drawerName = drawer.username;
            }
            catch (const std::exception& e)
            {
                CROW_LOG_WARNING << "Error getting drawer: " << e.what();
            }

            json broadcast = {
                {"type", "GAME_STARTED"},
                {"round", room.round},
                {"drawer", room.currentDrawerID},
                {"drawerName", drawerName},
                {"maxRounds", room.maxRounds},
                {"turnDuration", GameLogic::TURN_DURATION}};
            broadcastToRoom(roomID, broadcast);

            json wordMessage = {
                {"type", "YOUR_WORD"},
                {"word", room.currentWord}};
            sendToPlayer(room.currentDrawerID, wordMessage);

            // ✅ Start timer
            startTurnTimer(roomID);

            CROW_LOG_INFO << "Game started successfully in room " << roomID;
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error starting game: " << e.what();
            sendError(conn, "Failed to start game: " + std::string(e.what()));
        }
    }

    void handleDraw(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string playerID, roomID;

            {
                std::lock_guard<std::mutex> lock(connectionsMutex);

                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end())
                    return;

                playerID = it->second;

                for (const auto &pair : roomConnections)
                {
                    if (pair.second.count(conn) > 0)
                    {
                        roomID = pair.first;
                        break;
                    }
                }

                if (roomID.empty())
                    return;
            }

            Room room = db.getRoom(roomID);

            if (room.currentDrawerID != playerID)
                return;

            if (!GameLogic::isValidDrawing(
                    data["x1"], data["y1"],
                    data["x2"], data["y2"]))
            {
                return;
            }

            json broadcast = {
                {"type", "DRAW_UPDATE"},
                {"x1", data["x1"]},
                {"y1", data["y1"]},
                {"x2", data["x2"]},
                {"y2", data["y2"]},
                {"color", data["color"]},
                {"thickness", data["thickness"]}};

            broadcastToRoom(roomID, broadcast, playerID);
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling draw: " << e.what();
        }
    }

    void handleGuess(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string playerID, roomID;
            std::string guess = data["guess"];

            {
                std::lock_guard<std::mutex> lock(connectionsMutex);

                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end())
                    return;

                playerID = it->second;

                for (const auto &pair : roomConnections)
                {
                    if (pair.second.count(conn) > 0)
                    {
                        roomID = pair.first;
                        break;
                    }
                }

                if (roomID.empty())
                    return;
            }

            Room room = db.getRoom(roomID);

            if (room.currentDrawerID == playerID)
                return;

            Player player = db.getPlayer(playerID);

            if (GameLogic::isCloseGuess(guess, room.currentWord))
            {
                // ✅ FIXED: Calculate score based on actual time remaining
                int timeRemaining = getTimeRemaining(roomID);
                int points = GameLogic::calculateScore(timeRemaining, GameLogic::TURN_DURATION);

                room.scores[playerID] += points;
                db.updateRoom(room);

                player.totalScore += points;
                db.updatePlayer(player);

                // Give drawer bonus
                if (room.scores.find(room.currentDrawerID) != room.scores.end())
                {
                    int drawerBonus = GameLogic::calculateDrawerBonus(1, room.playerIDs.size());
                    room.scores[room.currentDrawerID] += drawerBonus;

                    Player drawer = db.getPlayer(room.currentDrawerID);
                    drawer.totalScore += drawerBonus;
                    db.updatePlayer(drawer);

                    json bonusMsg = {
                        {"type", "DRAWER_BONUS"},
                        {"bonus", drawerBonus},
                        {"total", room.scores[room.currentDrawerID]}};
                    sendToPlayer(room.currentDrawerID, bonusMsg);
                }

                json broadcast = {
                    {"type", "CORRECT_GUESS"},
                    {"playerID", playerID},
                    {"playerName", player.username},
                    {"word", room.currentWord},
                    {"points", points},
                    {"scores", json::object()}};

                for (const auto &pid : room.playerIDs)
                {
                    if (room.scores.find(pid) != room.scores.end())
                    {
                        broadcast["scores"][pid] = room.scores[pid];
                    }
                }

                broadcastToRoom(roomID, broadcast);
                db.updateRoom(room);

                nextTurn(roomID);
            }
            else
            {
                json broadcast = {
                    {"type", "CHAT_MESSAGE"},
                    {"playerID", playerID},
                    {"playerName", player.username},
                    {"message", guess}};
                broadcastToRoom(roomID, broadcast);
            }
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling guess: " << e.what();
        }
    }

    void handleChat(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string playerID, roomID;

            {
                std::lock_guard<std::mutex> lock(connectionsMutex);

                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end())
                    return;

                playerID = it->second;

                for (const auto &pair : roomConnections)
                {
                    if (pair.second.count(conn) > 0)
                    {
                        roomID = pair.first;
                        break;
                    }
                }

                if (roomID.empty())
                    return;
            }

            Player player = db.getPlayer(playerID);

            json broadcast = {
                {"type", "CHAT_MESSAGE"},
                {"playerID", playerID},
                {"playerName", player.username},
                {"message", data["message"]}};

            broadcastToRoom(roomID, broadcast);
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling chat: " << e.what();
        }
    }

    // ✅ NEW: WebRTC Signaling Handlers
    void handleWebRTCOffer(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string fromPlayer, toPlayer;
            
            {
                std::lock_guard<std::mutex> lock(connectionsMutex);
                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end()) return;
                fromPlayer = it->second;
            }
            
            toPlayer = data["to"];
            json offer = data["offer"];
            
            json response = webrtcSignaling.handleOffer(fromPlayer, toPlayer, offer);
            
            if (response.contains("error"))
            {
                sendError(conn, response["error"]);
                return;
            }
            
            // Forward offer to recipient
            sendToPlayer(toPlayer, response);
            
            CROW_LOG_INFO << "WebRTC offer forwarded from " << fromPlayer << " to " << toPlayer;
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling WebRTC offer: " << e.what();
        }
    }

    void handleWebRTCAnswer(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string fromPlayer, toPlayer;
            
            {
                std::lock_guard<std::mutex> lock(connectionsMutex);
                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end()) return;
                fromPlayer = it->second;
            }
            
            toPlayer = data["to"];
            json answer = data["answer"];
            
            json response = webrtcSignaling.handleAnswer(fromPlayer, toPlayer, answer);
            
            if (response.contains("error"))
            {
                sendError(conn, response["error"]);
                return;
            }
            
            // Forward answer to recipient
            sendToPlayer(toPlayer, response);
            
            CROW_LOG_INFO << "WebRTC answer forwarded from " << fromPlayer << " to " << toPlayer;
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling WebRTC answer: " << e.what();
        }
    }

    void handleWebRTCICE(crow::websocket::connection *conn, const json &data)
    {
        try
        {
            std::string fromPlayer, toPlayer;
            
            {
                std::lock_guard<std::mutex> lock(connectionsMutex);
                auto it = connToPlayer.find(conn);
                if (it == connToPlayer.end()) return;
                fromPlayer = it->second;
            }
            
            toPlayer = data["to"];
            json candidate = data["candidate"];
            
            json response = webrtcSignaling.handleICECandidate(fromPlayer, toPlayer, candidate);
            
            if (response.contains("error"))
            {
                sendError(conn, response["error"]);
                return;
            }
            
            // Forward ICE candidate to recipient
            sendToPlayer(toPlayer, response);
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling WebRTC ICE: " << e.what();
        }
    }

    void nextTurn(const std::string &roomID)
    {
        try
        {
            // Stop timer first
            stopTurnTimer(roomID);

            Room room = db.getRoom(roomID);

            auto it = std::find(room.playerIDs.begin(), room.playerIDs.end(),
                                room.currentDrawerID);
            if (it == room.playerIDs.end())
                return;

            size_t currentIndex = std::distance(room.playerIDs.begin(), it);
            size_t nextIndex = (currentIndex + 1) % room.playerIDs.size();

            if (nextIndex == 0)
            {
                room.round++;
                if (room.round > room.maxRounds)
                {
                    endGame(roomID);
                    return;
                }
            }

            room.currentDrawerID = room.playerIDs[nextIndex];
            room.currentWord = db.getRandomWord();
            db.updateRoom(room);

            std::string drawerName = "Someone";
            try
            {
                Player drawer = db.getPlayer(room.currentDrawerID);
                drawerName = drawer.username;
            }
            catch (const std::exception& e)
            {
                CROW_LOG_WARNING << "Error getting drawer: " << e.what();
            }

            json broadcast = {
                {"type", "NEXT_TURN"},
                {"round", room.round},
                {"drawer", room.currentDrawerID},
                {"drawerName", drawerName},
                {"turnDuration", GameLogic::TURN_DURATION}};
            broadcastToRoom(roomID, broadcast);

            json wordMessage = {
                {"type", "YOUR_WORD"},
                {"word", room.currentWord}};
            sendToPlayer(room.currentDrawerID, wordMessage);

            // ✅ Start new timer
            startTurnTimer(roomID);
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error in nextTurn: " << e.what();
        }
    }

    void endGame(const std::string &roomID)
    {
        try
        {
            // Stop timer
            stopTurnTimer(roomID);

            Room room = db.getRoom(roomID);

            room.status = "FINISHED";
            db.updateRoom(room);

            std::string winnerID = "";
            int highestScore = -1;
            std::vector<std::pair<std::string, int>> sortedScores;

            for (const auto &pid : room.playerIDs)
            {
                int score = room.scores[pid];
                sortedScores.emplace_back(pid, score);

                if (score > highestScore)
                {
                    highestScore = score;
                    winnerID = pid;
                }
            }

            std::sort(sortedScores.begin(), sortedScores.end(),
                      [](const auto &a, const auto &b)
                      {
                          return b.second < a.second;
                      });

            json leaderboard = json::array();
            for (size_t i = 0; i < sortedScores.size(); i++)
            {
                const auto &[pid, score] = sortedScores[i];
                try
                {
                    Player p = db.getPlayer(pid);
                    p.gamesPlayed++;
                    p.totalScore += score;
                    db.updatePlayer(p);

                    leaderboard.push_back({{"rank", i + 1},
                                           {"playerID", pid},
                                           {"username", p.username},
                                           {"score", score},
                                           {"isWinner", (pid == winnerID)}});
                }
                catch (const std::exception &e)
                {
                    CROW_LOG_WARNING << "Error updating player stats: " << e.what();
                }
            }

            // Save game history
            GameHistory history;
            history.gameID = "G_" + std::to_string(std::time(nullptr));
            history.roomID = roomID;
            history.finalScores = room.scores;
            history.startTime = room.createdAt;
            history.endTime = std::time(nullptr);

            for (const auto &pid : room.playerIDs)
            {
                try
                {
                    Player p = db.getPlayer(pid);
                    history.playerNames.push_back(p.username);
                }
                catch (const std::exception& e)
                {
                    CROW_LOG_WARNING << "Error getting player name: " << e.what();
                    history.playerNames.push_back("Unknown");
                }
            }
            db.saveGameHistory(history);

            json broadcast = {
                {"type", "GAME_END"},
                {"leaderboard", leaderboard},
                {"winnerID", winnerID},
                {"winnerName", ""},
                {"winnerScore", highestScore}};

            try
            {
                Player winner = db.getPlayer(winnerID);
                broadcast["winnerName"] = winner.username;
            }
            catch (const std::exception& e)
            {
                CROW_LOG_WARNING << "Error getting winner name: " << e.what();
            }

            broadcastToRoom(roomID, broadcast);

            CROW_LOG_INFO << "🎮 Game ended in room " << roomID << ". Winner: " << winnerID;
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error ending game: " << e.what();
        }
    }

    void handleLeaveRoom(crow::websocket::connection *conn)
    {
        std::string playerID, roomID, playerName = "Unknown";

        {
            std::lock_guard<std::mutex> lock(connectionsMutex);

            auto it = connToPlayer.find(conn);
            if (it == connToPlayer.end())
                return;

            playerID = it->second;

            for (auto &pair : roomConnections)
            {
                if (pair.second.count(conn) > 0)
                {
                    roomID = pair.first;
                    pair.second.erase(conn);
                    break;
                }
            }

            playerToConn.erase(playerID);
            connToPlayer.erase(conn);
        }

        if (roomID.empty())
            return;

        // ✅ Remove from WebRTC signaling
        webrtcSignaling.removePeer(playerID);

        try
        {
            Player player = db.getPlayer(playerID);
            playerName = player.username;

            Room room = db.getRoom(roomID);

            room.playerIDs.erase(
                std::remove(room.playerIDs.begin(), room.playerIDs.end(), playerID),
                room.playerIDs.end());

            if (room.playerIDs.empty())
            {
                db.deleteRoom(roomID);
                stopTurnTimer(roomID);
                std::lock_guard<std::mutex> lock(connectionsMutex);
                roomConnections.erase(roomID);
            }
            else
            {
                if (room.hostPlayerID == playerID && !room.playerIDs.empty())
                {
                    room.hostPlayerID = room.playerIDs[0];

                    json hostMsg = {
                        {"type", "YOU_ARE_HOST"},
                        {"message", "You are now the host"}};
                    sendToPlayer(room.hostPlayerID, hostMsg);
                }

                db.updateRoom(room);

                json broadcast = {
                    {"type", "PLAYER_LEFT"},
                    {"playerID", playerID},
                    {"playerName", playerName},
                    {"newHost", room.hostPlayerID}};
                broadcastToRoom(roomID, broadcast);
            }

            json response = {
                {"type", "LEFT_ROOM"},
                {"message", "You left the room"}};
            sendToConnection(conn, response);

            CROW_LOG_INFO << "✓ " << playerName << " left room " << roomID;
        }
        catch (const std::exception &e)
        {
            CROW_LOG_ERROR << "Error handling leave: " << e.what();
        }
    }

    void handleDisconnect(crow::websocket::connection *conn)
    {
        handleLeaveRoom(conn);
    }

    void broadcastScores(const std::string &roomID);

    void setupRoutes(crow::SimpleApp &app)
    {
        CROW_ROUTE(app, "/ws")
            .websocket()
            .onopen([this](crow::websocket::connection &conn)
                    { CROW_LOG_INFO << "New WebSocket connection"; })
            .onclose([this](crow::websocket::connection &conn, const std::string &reason)
                     {
                CROW_LOG_INFO << "WebSocket closed: " << reason;
                handleDisconnect(&conn); })
            .onmessage([this](crow::websocket::connection &conn,
                              const std::string &message, bool is_binary)
                       {
                try {
                    json data = json::parse(message);
                    std::string type = data["type"];
                    
                    CROW_LOG_INFO << "Received: " << type;
                    
                    if (type == "CREATE_ROOM") {
                        handleCreateRoom(&conn, data);
                    } else if (type == "JOIN_ROOM") {
                        handleJoinRoom(&conn, data);
                    } else if (type == "START_GAME") {
                        handleStartGame(&conn, data);
                    } else if (type == "DRAW") {
                        handleDraw(&conn, data);
                    } else if (type == "GUESS") {
                        handleGuess(&conn, data);
                    } else if (type == "CHAT") {
                        handleChat(&conn, data);
                    } else if (type == "LEAVE_ROOM") {
                        handleLeaveRoom(&conn);
                    } else if (type == "WEBRTC_OFFER") {
                        handleWebRTCOffer(&conn, data);
                    } else if (type == "WEBRTC_ANSWER") {
                        handleWebRTCAnswer(&conn, data);
                    } else if (type == "WEBRTC_ICE_CANDIDATE") {
                        handleWebRTCICE(&conn, data);
                    } else {
                        CROW_LOG_WARNING << "Unknown message type: " << type;
                    }
                    
                } catch (const json::parse_error& e) {
                    CROW_LOG_ERROR << "JSON parse error: " << e.what();
                    sendError(&conn, "Invalid JSON format");
                } catch (const std::exception& e) {
                    CROW_LOG_ERROR << "Error handling message: " << e.what();
                    sendError(&conn, "Internal server error");
                } });
    }
};

void WebSocketServer::broadcastScores(const std::string& roomID) {
    try {
        Room room = db.getRoom(roomID);
        
        json scoresArray = json::array();
        
        std::map<std::string, std::string> playerNames;
        for (const auto& pid : room.playerIDs) {
            try {
                Player p = db.getPlayer(pid);
                playerNames[pid] = p.username;
            } catch (const std::exception& e) {
                CROW_LOG_WARNING << "Error getting player name: " << e.what();
                playerNames[pid] = "Player";
            }
        }
        
        for (const auto& pid : room.playerIDs) {
            int score = 0;
            if (room.scores.find(pid) != room.scores.end()) {
                score = room.scores[pid];
            }
            
            scoresArray.push_back({
                {"playerID", pid},
                {"username", playerNames[pid]},
                {"score", score},
                {"isDrawer", (pid == room.currentDrawerID)}
            });
        }
        
        json scoreMsg = {
            {"type", "SCORES_UPDATE"},
            {"scores", scoresArray}
        };
        
        broadcastToRoom(roomID, scoreMsg);
        
    } catch (const std::exception& e) {
        CROW_LOG_ERROR << "Error broadcasting scores: " << e.what();
    }
}

#endif // WEBSOCKET_SERVER_H
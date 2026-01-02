#ifndef WEBRTC_SIGNALING_H
#define WEBRTC_SIGNALING_H

#include "json.hpp"
#include <map>
#include <set>
#include <string>
#include <vector>
#include <mutex>

using json = nlohmann::json;

struct PeerConnection {
    std::string playerID;
    std::string roomID;
    bool isInitiator;
    std::set<std::string> connectedPeers;
    
    PeerConnection() : isInitiator(false) {}
};

class WebRTCSignaling {
private:
    // Map of playerID to their peer connection info
    std::map<std::string, PeerConnection> peerConnections;
    
    // Map of roomID to set of playerIDs
    std::map<std::string, std::set<std::string>> roomPeers;
    
    // Thread safety
    std::mutex peerMutex;

public:
    WebRTCSignaling() {}
    
    ~WebRTCSignaling() {
        std::lock_guard<std::mutex> lock(peerMutex);
        peerConnections.clear();
        roomPeers.clear();
    }
    
    // Peer management
    void addPeer(const std::string& playerID, const std::string& roomID) {
        std::lock_guard<std::mutex> lock(peerMutex);
        
        PeerConnection pc;
        pc.playerID = playerID;
        pc.roomID = roomID;
        pc.isInitiator = roomPeers[roomID].empty(); // First person is initiator
        
        peerConnections[playerID] = pc;
        roomPeers[roomID].insert(playerID);
    }
    
    void removePeer(const std::string& playerID) {
        std::lock_guard<std::mutex> lock(peerMutex);
        
        auto it = peerConnections.find(playerID);
        if (it == peerConnections.end()) {
            return;
        }
        
        std::string roomID = it->second.roomID;
        
        // Remove from room
        roomPeers[roomID].erase(playerID);
        
        // Clean up if room empty
        if (roomPeers[roomID].empty()) {
            roomPeers.erase(roomID);
        }
        
        // Remove peer connection
        peerConnections.erase(playerID);
    }
    
    // Signaling message handlers
    json handleOffer(const std::string& fromPlayer, const std::string& toPlayer, 
                     const json& offer) {
        std::lock_guard<std::mutex> lock(peerMutex);
        
        // Validate both players exist and are in same room
        if (!areInSameRoomLocked(fromPlayer, toPlayer)) {
            return json{{"error", "Players not in same room"}};
        }
        
        // Store connection attempt
        peerConnections[fromPlayer].connectedPeers.insert(toPlayer);
        
        // Return message to forward to recipient
        return json{
            {"type", "WEBRTC_OFFER"},
            {"from", fromPlayer},
            {"to", toPlayer},
            {"offer", offer}
        };
    }
    
    json handleAnswer(const std::string& fromPlayer, const std::string& toPlayer,
                      const json& answer) {
        std::lock_guard<std::mutex> lock(peerMutex);
        
        if (!areInSameRoomLocked(fromPlayer, toPlayer)) {
            return json{{"error", "Players not in same room"}};
        }
        
        peerConnections[fromPlayer].connectedPeers.insert(toPlayer);
        
        return json{
            {"type", "WEBRTC_ANSWER"},
            {"from", fromPlayer},
            {"to", toPlayer},
            {"answer", answer}
        };
    }
    
    json handleICECandidate(const std::string& fromPlayer, const std::string& toPlayer,
                           const json& candidate) {
        std::lock_guard<std::mutex> lock(peerMutex);
        
        if (!areInSameRoomLocked(fromPlayer, toPlayer)) {
            return json{{"error", "Players not in same room"}};
        }
        
        return json{
            {"type", "WEBRTC_ICE_CANDIDATE"},
            {"from", fromPlayer},
            {"to", toPlayer},
            {"candidate", candidate}
        };
    }
    
    // Get list of peers in room
    std::vector<std::string> getPeersInRoom(const std::string& roomID) {
        std::lock_guard<std::mutex> lock(peerMutex);
        
        std::vector<std::string> peers;
        auto it = roomPeers.find(roomID);
        if (it != roomPeers.end()) {
            for (const auto& peer : it->second) {
                peers.push_back(peer);
            }
        }
        return peers;
    }
    
    // Check if two players are in same room
    bool areInSameRoom(const std::string& player1, const std::string& player2) {
        std::lock_guard<std::mutex> lock(peerMutex);
        return areInSameRoomLocked(player1, player2);
    }
    
private:
    // Internal helper without locking (assumes lock is already held)
    bool areInSameRoomLocked(const std::string& player1, const std::string& player2) {
        auto it1 = peerConnections.find(player1);
        auto it2 = peerConnections.find(player2);
        
        if (it1 == peerConnections.end() || it2 == peerConnections.end()) {
            return false;
        }
        
        return it1->second.roomID == it2->second.roomID;
    }
};

#endif // WEBRTC_SIGNALING_H
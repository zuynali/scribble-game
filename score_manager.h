#ifndef SCORE_MANAGER_H
#define SCORE_MANAGER_H

#include <string>
#include <map>
#include <vector>
#include <algorithm>

class ScoreManager {
public:
    struct PlayerScore {
        std::string playerID;
        std::string username;
        int score;
        bool isDrawer;
        
        bool operator<(const PlayerScore& other) const {
            return score > other.score; // Descending order
        }
    };

    // Calculate score for correct guess
    static int calculateGuessScore(int timeRemaining, int totalTime) {
        if (timeRemaining <= 0) return 50; // Minimum for guessing
        
        // Score based on how fast they guessed (100-150 points)
        float ratio = static_cast<float>(timeRemaining) / totalTime;
        return static_cast<int>(100 + (ratio * 50));
    }
    
    // Calculate bonus for drawer
    static int calculateDrawerBonus(int correctGuesses, int totalPlayers) {
        if (totalPlayers <= 1) return 0;
        
        // Drawer gets 10 points per correct guess
        return correctGuesses * 10;
    }
    
    // Get sorted leaderboard
    static std::vector<PlayerScore> getLeaderboard(
        const std::map<std::string, int>& scores,
        const std::map<std::string, std::string>& playerNames,
        const std::string& currentDrawerID = "") {
        
        std::vector<PlayerScore> leaderboard;
        
        for (const auto& [playerID, score] : scores) {
            PlayerScore ps;
            ps.playerID = playerID;
            ps.score = score;
            ps.isDrawer = (playerID == currentDrawerID);
            
            auto it = playerNames.find(playerID);
            ps.username = (it != playerNames.end()) ? it->second : "Player";
            
            leaderboard.push_back(ps);
        }
        
        // Sort by score descending
        std::sort(leaderboard.begin(), leaderboard.end());
        
        return leaderboard;
    }
};

#endif // SCORE_MANAGER_H
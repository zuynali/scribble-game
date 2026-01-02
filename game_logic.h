#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include <string>
#include <vector>
#include <algorithm>
#include <cctype>

class GameLogic {
public:
    // ✅ FIXED: Use constexpr instead of static const for C++17
    static constexpr int TURN_DURATION = 80; // seconds
    static constexpr int MAX_PLAYERS = 8;
    static constexpr int DEFAULT_ROUNDS = 3;
    
    // Optimized Levenshtein distance with space optimization
    static int levenshteinDistance(const std::string& s1, const std::string& s2) {
        const size_t m = s1.length();
        const size_t n = s2.length();
        
        // Edge cases
        if (m == 0) return n;
        if (n == 0) return m;
        
        // Space optimization: Use only 2 rows instead of full matrix
        std::vector<int> prevRow(n + 1);
        std::vector<int> currRow(n + 1);
        
        // Initialize first row
        for (size_t j = 0; j <= n; j++) {
            prevRow[j] = j;
        }
        
        for (size_t i = 1; i <= m; i++) {
            currRow[0] = i;
            
            for (size_t j = 1; j <= n; j++) {
                if (s1[i-1] == s2[j-1]) {
                    currRow[j] = prevRow[j-1];
                } else {
                    currRow[j] = 1 + std::min({
                        prevRow[j],      // deletion
                        currRow[j-1],    // insertion
                        prevRow[j-1]     // substitution
                    });
                }
            }
            
            // Swap rows
            std::swap(prevRow, currRow);
        }
        
        return prevRow[n];
    }
    
    // Check if guess is close to word
    static bool isCloseGuess(std::string guess, std::string word, int threshold = 2) {
        // Convert to lowercase
        std::transform(guess.begin(), guess.end(), guess.begin(), ::tolower);
        std::transform(word.begin(), word.end(), word.begin(), ::tolower);
        
        // Exact match
        if (guess == word) return true;
        
        // Allow small typos
        return levenshteinDistance(guess, word) <= threshold;
    }
    
    // Calculate score based on time
    static int calculateScore(int timeRemaining, int totalTime) {
        if (timeRemaining <= 0) return 50;
        
        float ratio = static_cast<float>(timeRemaining) / totalTime;
        return static_cast<int>(100 + (ratio * 50)); // 100-150 points
    }
    
    // Calculate drawer bonus
    static int calculateDrawerBonus(int correctGuesses, int totalPlayers) {
        if (totalPlayers <= 1) return 0;
        
        float ratio = static_cast<float>(correctGuesses) / (totalPlayers - 1);
        return static_cast<int>(ratio * 100); // 0-100 points
    }
    
    // Added bounds checking
    static bool isValidDrawing(int x1, int y1, int x2, int y2, 
                               int width = 800, int height = 600) {
        return x1 >= 0 && x1 < width && 
               y1 >= 0 && y1 < height &&
               x2 >= 0 && x2 < width && 
               y2 >= 0 && y2 < height;
    }
    
    // Better hint generation with bounds checking
    static std::string generateHint(const std::string& word, int revealCount) {
        
        if (revealCount < 0) revealCount = 0;
        if (revealCount > static_cast<int>(word.length())) {
            revealCount = word.length();
        }
        std::string hint;
        int revealed = 0;
        
        for (size_t i = 0; i < word.length(); i++) {
            if (word[i] == ' ') {
                hint += ' ';
            } else if (revealed < revealCount) {
                hint += word[i];
                revealed++;
            } else {
                hint += '_';
            }
        }
        
        return hint;
    }
};

#endif // GAME_LOGIC_H
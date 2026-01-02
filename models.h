#ifndef MODELS_H
#define MODELS_H

#include <string>
#include <vector>
#include <map>
#include <ctime>
#include <sstream>
#include <stdexcept>

using namespace std;

// âœ… FIXED: Added escape/unescape functions
class SerializationHelper {
public:
    static string escape(const string& str) {
        string result;
        for (char c : str) {
            if (c == '|') result += "\\|";
            else if (c == '\\') result += "\\\\";
            else if (c == '\n') result += "\\n";
            else result += c;
        }
        return result;
    }

    static string unescape(const string& str) {
        string result;
        for (size_t i = 0; i < str.length(); i++) {
            if (str[i] == '\\' && i + 1 < str.length()) {
                if (str[i+1] == '|') { result += '|'; i++; }
                else if (str[i+1] == '\\') { result += '\\'; i++; }
                else if (str[i+1] == 'n') { result += '\n'; i++; }
                else result += str[i];
            } else {
                result += str[i];
            }
        }
        return result;
    }
};

// Player data structure
struct Player {
    string playerID;
    string username;
    string sessionToken;
    int totalScore;
    int gamesPlayed;
    time_t lastActive;

    // âœ… FIXED: Added const and proper escaping
    string serialize() const {
        stringstream ss;
        ss << SerializationHelper::escape(playerID) << "|" 
           << SerializationHelper::escape(username) << "|" 
           << SerializationHelper::escape(sessionToken) << "|"
           << totalScore << "|" << gamesPlayed << "|" << lastActive;
        return ss.str();
    }

    // âœ… FIXED: Better error handling
    static Player deserialize(const string& data) {
        Player p;
        stringstream ss(data);
        string token;
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Player data: missing playerID");
        p.playerID = SerializationHelper::unescape(token);
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Player data: missing username");
        p.username = SerializationHelper::unescape(token);
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Player data: missing sessionToken");
        p.sessionToken = SerializationHelper::unescape(token);
        
        if (!(ss >> p.totalScore)) throw runtime_error("Invalid Player data: invalid totalScore");
        ss.ignore();
        
        if (!(ss >> p.gamesPlayed)) throw runtime_error("Invalid Player data: invalid gamesPlayed");
        ss.ignore();
        
        if (!(ss >> p.lastActive)) throw runtime_error("Invalid Player data: invalid lastActive");
        
        return p;
    }
};

// Room data structure
struct Room {
    string roomID;
    string hostPlayerID;
    vector<string> playerIDs;
    string currentDrawerID;
    string currentWord;
    map<string, int> scores;
    int round;
    int maxRounds;
    int maxPlayers;
    string status; // "WAITING", "IN_PROGRESS", "FINISHED"
    time_t createdAt;

    // âœ… FIXED: Added const and proper escaping
    string serialize() const {
        stringstream ss;
        ss << SerializationHelper::escape(roomID) << "|" 
           << SerializationHelper::escape(hostPlayerID) << "|" 
           << SerializationHelper::escape(currentDrawerID) << "|"
           << SerializationHelper::escape(currentWord) << "|" 
           << round << "|" << maxRounds << "|"
           << maxPlayers << "|" << SerializationHelper::escape(status) << "|" 
           << createdAt;

        // Serialize player IDs
        ss << "|";
        for (size_t i = 0; i < playerIDs.size(); i++) {
            ss << SerializationHelper::escape(playerIDs[i]);
            if (i < playerIDs.size() - 1) ss << ",";
        }

        // Serialize scores
        ss << "|";
        for (const auto& pair : scores) {
            ss << SerializationHelper::escape(pair.first) << ":" << pair.second << ",";
        }

        return ss.str();
    }

    // âœ… FIXED: Better error handling and unescaping
    static Room deserialize(const string& data) {
        Room r;
        stringstream ss(data);
        string token;
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Room data: missing roomID");
        r.roomID = SerializationHelper::unescape(token);
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Room data: missing hostPlayerID");
        r.hostPlayerID = SerializationHelper::unescape(token);
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Room data: missing currentDrawerID");
        r.currentDrawerID = SerializationHelper::unescape(token);
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Room data: missing currentWord");
        r.currentWord = SerializationHelper::unescape(token);
        
        if (!(ss >> r.round)) throw runtime_error("Invalid Room data: invalid round");
        ss.ignore();
        
        if (!(ss >> r.maxRounds)) throw runtime_error("Invalid Room data: invalid maxRounds");
        ss.ignore();
        
        if (!(ss >> r.maxPlayers)) throw runtime_error("Invalid Room data: invalid maxPlayers");
        ss.ignore();
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid Room data: missing status");
        r.status = SerializationHelper::unescape(token);
        
        if (!(ss >> r.createdAt)) throw runtime_error("Invalid Room data: invalid createdAt");
        ss.ignore();

        // Deserialize player IDs
        string playerList;
        if (getline(ss, playerList, '|')) {
            if (!playerList.empty()) {
                stringstream playerStream(playerList);
                string playerId;
                while (getline(playerStream, playerId, ',')) {
                    if (!playerId.empty()) {
                        r.playerIDs.push_back(SerializationHelper::unescape(playerId));
                    }
                }
            }
        }

        // Deserialize scores
        string scoreList;
        if (getline(ss, scoreList, '|')) {
            if (!scoreList.empty()) {
                stringstream scoreStream(scoreList);
                string scorePair;
                while (getline(scoreStream, scorePair, ',')) {
                    if (scorePair.empty()) continue;
                    size_t pos = scorePair.find(':');
                    if (pos != string::npos) {
                        string pid = SerializationHelper::unescape(scorePair.substr(0, pos));
                        int score = stoi(scorePair.substr(pos + 1));
                        r.scores[pid] = score;
                    }
                }
            }
        }

        return r;
    }
};

// Drawing stroke data
struct DrawStroke {
    int x1, y1, x2, y2;
    string color;
    int thickness;
    time_t timestamp;

    // âœ… FIXED: Added const
    string serialize() const {
        stringstream ss;
        ss << x1 << "|" << y1 << "|" << x2 << "|" << y2 << "|"
           << SerializationHelper::escape(color) << "|" 
           << thickness << "|" << timestamp;
        return ss.str();
    }

    static DrawStroke deserialize(const string& data) {
        DrawStroke ds;
        stringstream ss(data);
        string token;
        
        if (!(ss >> ds.x1)) throw runtime_error("Invalid DrawStroke: x1");
        ss.ignore();
        if (!(ss >> ds.y1)) throw runtime_error("Invalid DrawStroke: y1");
        ss.ignore();
        if (!(ss >> ds.x2)) throw runtime_error("Invalid DrawStroke: x2");
        ss.ignore();
        if (!(ss >> ds.y2)) throw runtime_error("Invalid DrawStroke: y2");
        ss.ignore();
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid DrawStroke: color");
        ds.color = SerializationHelper::unescape(token);
        
        if (!(ss >> ds.thickness)) throw runtime_error("Invalid DrawStroke: thickness");
        ss.ignore();
        if (!(ss >> ds.timestamp)) throw runtime_error("Invalid DrawStroke: timestamp");
        
        return ds;
    }
};

// Game history
struct GameHistory {
    string gameID;
    string roomID;
    map<string, int> finalScores;
    vector<string> playerNames;
    time_t startTime;
    time_t endTime;

    // âœ… FIXED: Added const
    string serialize() const {
        stringstream ss;
        ss << SerializationHelper::escape(gameID) << "|" 
           << SerializationHelper::escape(roomID) << "|" 
           << startTime << "|" << endTime << "|";

        for (size_t i = 0; i < playerNames.size(); i++) {
            ss << SerializationHelper::escape(playerNames[i]);
            if (i < playerNames.size() - 1) ss << ",";
        }

        ss << "|";
        for (const auto& pair : finalScores) {
            ss << SerializationHelper::escape(pair.first) << ":" << pair.second << ",";
        }

        return ss.str();
    }

    static GameHistory deserialize(const string& data) {
        GameHistory gh;
        stringstream ss(data);
        string token;
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid GameHistory: gameID");
        gh.gameID = SerializationHelper::unescape(token);
        
        if (!getline(ss, token, '|')) throw runtime_error("Invalid GameHistory: roomID");
        gh.roomID = SerializationHelper::unescape(token);
        
        if (!(ss >> gh.startTime)) throw runtime_error("Invalid GameHistory: startTime");
        ss.ignore();
        if (!(ss >> gh.endTime)) throw runtime_error("Invalid GameHistory: endTime");
        ss.ignore();

        string nameList;
        if (getline(ss, nameList, '|')) {
            if (!nameList.empty()) {
                stringstream nameStream(nameList);
                string name;
                while (getline(nameStream, name, ',')) {
                    if (!name.empty()) {
                        gh.playerNames.push_back(SerializationHelper::unescape(name));
                    }
                }
            }
        }

        string scoreList;
        if (getline(ss, scoreList, '|')) {
            if (!scoreList.empty()) {
                stringstream scoreStream(scoreList);
                string scorePair;
                while (getline(scoreStream, scorePair, ',')) {
                    if (scorePair.empty()) continue;
                    size_t pos = scorePair.find(':');
                    if (pos != string::npos) {
                        string pid = SerializationHelper::unescape(scorePair.substr(0, pos));
                        int score = stoi(scorePair.substr(pos + 1));
                        gh.finalScores[pid] = score;
                    }
                }
            }
        }

        return gh;
    }
};

#endif // MODELS_H
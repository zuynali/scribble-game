#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <iostream>
#include <string>
#include <functional>

using namespace std;

template <typename K, typename V>
class HashNode {
public:
    K key;
    V value;
    HashNode* next;

    HashNode(K k, V v) : key(k), value(v), next(nullptr) {}
};

template <typename K, typename V>
class HashTable {
private:
    static const int TABLE_SIZE = 1000;
    HashNode<K, V>* table[TABLE_SIZE];

    unsigned long djb2Hash(const string& str) {
        unsigned long hash = 5381;
        for (char c : str) {
            hash = ((hash << 5) + hash) + c;
        }
        return hash;
    }

    unsigned long hashFunction(const K& key) {
        if constexpr (is_same<K, string>::value) {
            return djb2Hash(key) % TABLE_SIZE;
        } else {
            return hash<K>{}(key) % TABLE_SIZE;
        }
    }

public:
    HashTable() {
        for (int i = 0; i < TABLE_SIZE; i++) {
            table[i] = nullptr;
        }
    }

    ~HashTable() {
        for (int i = 0; i < TABLE_SIZE; i++) {
            HashNode<K, V>* current = table[i];
            while (current != nullptr) {
                HashNode<K, V>* temp = current;
                current = current->next;
                delete temp;
            }
        }
    }

    // Delete copy operations (or implement deep copy)
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;
    
    // Allow move operations
    HashTable(HashTable&& other) noexcept {
        for (int i = 0; i < TABLE_SIZE; i++) {
            table[i] = other.table[i];
            other.table[i] = nullptr;
        }
    }

    void insert(K key, V value) {
        unsigned long index = hashFunction(key);

        HashNode<K, V>* current = table[index];
        while (current != nullptr) {
            if (current->key == key) {
                current->value = value;
                return;
            }
            current = current->next;
        }

        HashNode<K, V>* newNode = new HashNode<K, V>(key, value);
        newNode->next = table[index];
        table[index] = newNode;
    }

    V* search(K key) {
        unsigned long index = hashFunction(key);
        HashNode<K, V>* current = table[index];

        while (current != nullptr) {
            if (current->key == key) {
                return &(current->value);
            }
            current = current->next;
        }
        return nullptr;
    }

    bool remove(K key) {
        unsigned long index = hashFunction(key);
        HashNode<K, V>* current = table[index];
        HashNode<K, V>* prev = nullptr;

        while (current != nullptr) {
            if (current->key == key) {
                if (prev == nullptr) {
                    table[index] = current->next;
                } else {
                    prev->next = current->next;
                }
                delete current;
                return true;
            }
            prev = current;
            current = current->next;
        }
        return false;
    }

    void update(K key, V value) {
        insert(key, value);
    }

    bool contains(K key) {
        return search(key) != nullptr;
    }

    int size() {
        int count = 0;
        for (int i = 0; i < TABLE_SIZE; i++) {
            HashNode<K, V>* current = table[i];
            while (current != nullptr) {
                count++;
                current = current->next;
            }
        }
        return count;
    }

    float loadFactor() {
        return (float)size() / TABLE_SIZE;
    }

    void printStatistics() {
        cout << "Hash Table Statistics:" << endl;
        cout << "Total entries: " << size() << endl;
        cout << "Table size: " << TABLE_SIZE << endl;
        cout << "Load factor: " << loadFactor() << endl;
    }
};

#endif // HASHTABLE_H
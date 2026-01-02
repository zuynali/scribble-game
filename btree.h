#ifndef BTREE_H
#define BTREE_H

#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <sstream>
#include <cstdio>

using namespace std;

template <typename K, typename V>
class BTreeNode
{
public:
    vector<K> keys;
    vector<V> values;
    vector<BTreeNode *> children;
    bool isLeaf;
    int minDegree;

    BTreeNode(int degree, bool leaf) : minDegree(degree), isLeaf(leaf) {}

    void insertNonFull(K key, V value)
    {
        int i = keys.size() - 1;

        if (isLeaf)
        {
            keys.push_back(key);
            values.push_back(value);

            while (i >= 0 && keys[i] > key)
            {
                keys[i + 1] = keys[i];
                values[i + 1] = values[i];
                i--;
            }
            keys[i + 1] = key;
            values[i + 1] = value;
        }
        else
        {
            while (i >= 0 && keys[i] > key)
                i--;
            i++;

            if (children[i]->keys.size() == 2 * minDegree - 1)
            {
                splitChild(i, children[i]);
                if (keys[i] < key)
                    i++;
            }
            children[i]->insertNonFull(key, value);
        }
    }

    void splitChild(int index, BTreeNode *child)
    {
        BTreeNode *newNode = new BTreeNode(child->minDegree, child->isLeaf);
        int mid = minDegree - 1;

        for (int j = 0; j < minDegree - 1; j++)
        {
            newNode->keys.push_back(child->keys[mid + 1 + j]);
            newNode->values.push_back(child->values[mid + 1 + j]);
        }

        if (!child->isLeaf)
        {
            for (int j = 0; j < minDegree; j++)
            {
                newNode->children.push_back(child->children[mid + 1 + j]);
            }
        }

        K midKey = child->keys[mid];
        V midValue = child->values[mid];

        child->keys.resize(mid);
        child->values.resize(mid);
        if (!child->isLeaf)
        {
            child->children.resize(mid + 1);
        }

        keys.insert(keys.begin() + index, midKey);
        values.insert(values.begin() + index, midValue);
        children.insert(children.begin() + index + 1, newNode);
    }

    V *search(K key)
    {
        int i = 0;
        while (i < keys.size() && key > keys[i])
            i++;

        if (i < keys.size() && keys[i] == key)
        {
            return &values[i];
        }

        if (isLeaf)
            return nullptr;

        return children[i]->search(key);
    }

    void traverse()
    {
        int i;
        for (i = 0; i < keys.size(); i++)
        {
            if (!isLeaf)
                children[i]->traverse();
            cout << keys[i] << " ";
        }
        if (!isLeaf)
            children[i]->traverse();
    }

    ~BTreeNode()
    {
        for (auto child : children)
        {
            delete child;
        }
    }
};

template <typename K, typename V>
class BTree
{
private:
    BTreeNode<K, V> *root;
    int minDegree;
    string fileName;

    // Helper: Escape special characters in strings for safe serialization
    string escape(const string &str)
    {
        string result;
        for (char c : str)
        {
            if (c == '|')
                result += "\\|";
            else if (c == '\n')
                result += "\\n";
            else if (c == '\\')
                result += "\\\\";
            else
                result += c;
        }
        return result;
    }

    // Helper: Unescape strings
    string unescape(const string &str)
    {
        string result;
        for (size_t i = 0; i < str.length(); i++)
        {
            if (str[i] == '\\' && i + 1 < str.length())
            {
                if (str[i + 1] == '|')
                {
                    result += '|';
                    i++;
                }
                else if (str[i + 1] == 'n')
                {
                    result += '\n';
                    i++;
                }
                else if (str[i + 1] == '\\')
                {
                    result += '\\';
                    i++;
                }
                else
                    result += str[i];
            }
            else
            {
                result += str[i];
            }
        }
        return result;
    }

    // Save node to file with proper structure
    void saveNode(BTreeNode<K, V> *node, ofstream &file, int depth)
    {
        if (node == nullptr)
            return;

        // Write node header: [DEPTH|NUM_KEYS|IS_LEAF]
        file << depth << "|" << node->keys.size() << "|" << node->isLeaf << endl;

        // Write keys (one per line, escaped)
        for (const auto &key : node->keys)
        {
            if constexpr (is_same<K, string>::value)
            {
                file << "K:" << escape(key) << endl;
            }
            else
            {
                file << "K:" << key << endl;
            }
        }

        // Write values (one per line, escaped)
        for (const auto &value : node->values)
        {
            if constexpr (is_same<V, string>::value)
            {
                file << "V:" << escape(value) << endl;
            }
            else
            {
                file << "V:" << value << endl;
            }
        }

        // Recursively save children
        if (!node->isLeaf)
        {
            for (auto child : node->children)
            {
                saveNode(child, file, depth + 1);
            }
        }
    }

    // Load node from file
    BTreeNode<K, V> *loadNode(ifstream &file, int expectedDepth)
    {
        string line;

        // Read node header
        if (!getline(file, line))
            return nullptr;

        stringstream ss(line);
        int depth, numKeys;
        bool isLeaf;
        char delim;

        ss >> depth >> delim >> numKeys >> delim >> isLeaf;

        // If depth doesn't match, this node belongs to a sibling/parent
        // Store file position before reading
        std::streampos pos = file.tellg();

        // If validation fails, seek back
        if (depth != expectedDepth)
        {
            file.seekg(pos);
            return nullptr;
        }

        BTreeNode<K, V> *node = new BTreeNode<K, V>(minDegree, isLeaf);

        // Read keys
        for (int i = 0; i < numKeys; i++)
        {
            if (!getline(file, line))
            {
                delete node;
                return nullptr;
            }

            if (line.substr(0, 2) != "K:")
            {
                delete node;
                return nullptr;
            }

            string keyStr = line.substr(2);

            if constexpr (is_same<K, string>::value)
            {
                node->keys.push_back(unescape(keyStr));
            }
            else
            {
                K key;
                stringstream(keyStr) >> key;
                node->keys.push_back(key);
            }
        }

        // Read values
        for (int i = 0; i < numKeys; i++)
        {
            if (!getline(file, line))
            {
                delete node;
                return nullptr;
            }

            if (line.substr(0, 2) != "V:")
            {
                delete node;
                return nullptr;
            }

            string valueStr = line.substr(2);

            if constexpr (is_same<V, string>::value)
            {
                node->values.push_back(unescape(valueStr));
            }
            else
            {
                V value;
                stringstream(valueStr) >> value;
                node->values.push_back(value);
            }
        }

        // Read children if not leaf
        if (!isLeaf)
        {
            for (int i = 0; i <= numKeys; i++)
            {
                BTreeNode<K, V> *child = loadNode(file, expectedDepth + 1);
                if (child != nullptr)
                {
                    node->children.push_back(child);
                }
                else
                {
                    // Error loading child
                    delete node;
                    return nullptr;
                }
            }
        }

        return node;
    }

public:
    BTree(int degree, string filename) : root(nullptr), minDegree(degree), fileName(filename)
    {
        loadFromDisk();
        if (root == nullptr)
        {
            root = new BTreeNode<K, V>(minDegree, true);
        }
    }

    ~BTree()
    {
        if (root)
        {
            delete root;
        }
    }

    void insert(K key, V value)
    {
        if (root == nullptr)
        {
            root = new BTreeNode<K, V>(minDegree, true);
            root->keys.push_back(key);
            root->values.push_back(value);
            saveToDisk();
            return;
        }

        if (root->keys.size() == 2 * minDegree - 1)
        {
            BTreeNode<K, V> *newRoot = new BTreeNode<K, V>(minDegree, false);
            newRoot->children.push_back(root);
            newRoot->splitChild(0, root);

            int i = 0;
            if (newRoot->keys[0] < key)
                i++;
            newRoot->children[i]->insertNonFull(key, value);

            root = newRoot;
        }
        else
        {
            root->insertNonFull(key, value);
        }
        saveToDisk();
    }

    V *search(K key)
    {
        if (root == nullptr)
            return nullptr;
        return root->search(key);
    }

    void update(K key, V value)
    {
        V *existingValue = search(key);
        if (existingValue != nullptr)
        {
            *existingValue = value;
            saveToDisk();
        }
        else
        {
            insert(key, value);
        }
    }

    void traverse()
    {
        if (root != nullptr)
        {
            root->traverse();
            cout << endl;
        }
    }

    // ✅ FIXED: Atomic write to prevent corruption
    void saveToDisk()
    {
        // Write to temporary file first
        string tempFileName = fileName + ".tmp";
        
        ofstream file(tempFileName);
        if (!file.is_open())
        {
            cerr << "Error: Cannot open temp file for writing: " << tempFileName << endl;
            return;
        }

        try
        {
            // Write header
            file << "BTREE_V1" << endl;
            file << minDegree << endl;

            // Save tree structure
            if (root != nullptr)
            {
                saveNode(root, file, 0);
            }

            file.close();

            // ✅ ATOMIC OPERATION: Only if write succeeded, replace original file
            // Use rename which is atomic on most filesystems
            if (std::rename(tempFileName.c_str(), fileName.c_str()) != 0)
            {
                cerr << "Error: Failed to rename temp file to " << fileName << endl;
                // Try to remove temp file if rename failed
                std::remove(tempFileName.c_str());
                return;
            }
        }
        catch (const std::exception& e)
        {
            cerr << "Error during save: " << e.what() << endl;
            file.close();
            // Clean up temp file on error
            std::remove(tempFileName.c_str());
        }
    }

    void loadFromDisk()
    {
        ifstream file(fileName);
        if (!file.is_open())
        {
            // File doesn't exist yet - this is fine for first run
            return;
        }

        try
        {
            string line;

            // Read and verify header
            if (!getline(file, line) || line != "BTREE_V1")
            {
                cerr << "Warning: Invalid B-Tree file format, starting fresh" << endl;
                file.close();
                return;
            }

            // Read min degree
            int savedDegree;
            file >> savedDegree;
            file.ignore(); // Skip newline

            if (savedDegree != minDegree)
            {
                cerr << "Warning: B-Tree degree mismatch (saved: " << savedDegree
                     << ", current: " << minDegree << "), starting fresh" << endl;
                file.close();
                return;
            }

            // Load root node
            if (root != nullptr)
            {
                delete root;
                root = nullptr;
            }

            root = loadNode(file, 0);

            file.close();

            if (root != nullptr)
            {
                cout << "✓ Loaded B-Tree from " << fileName << endl;
            }
        }
        catch (const std::exception& e)
        {
            cerr << "Error loading B-Tree: " << e.what() << endl;
            file.close();
            
            // On load error, start fresh
            if (root != nullptr)
            {
                delete root;
                root = nullptr;
            }
        }
    }
};

#endif
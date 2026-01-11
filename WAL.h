#ifndef WAL_H
#define WAL_H

#include <iostream>
#include <fstream>
#include <string>
#include <filesystem>
#include <cstring> // memcpy

namespace fs = std::filesystem;

class WAL {
public:
    // Initialize with a directory path (e.g., "mydb/wal")
    WAL(const std::string& dir, uint64_t log_id) 
        : dir_(dir), log_id_(log_id) {
        
        // 1. Ensure the directory exists
        if (!fs::exists(dir_)) {
            fs::create_directories(dir_);
        }

        // 2. Open the file in Append Mode (std::ios::app)
        std::string filename = get_filename(log_id_);
        file_.open(filename, std::ios::binary | std::ios::app);
    }

    ~WAL() {
        if (file_.is_open()) {
            file_.flush(); // Make sure OS buffers are emptied
            file_.close();
        }
    }

    // Main Write Function
    bool append(const std::string& key, const std::string& value) {
        if (!file_.is_open()) return false;

        // Write Key Size
        uint64_t k_size = key.size();
        file_.write(reinterpret_cast<const char*>(&k_size), sizeof(uint64_t));

        // Write Key
        file_.write(key.data(), key.size());

        // Write Value Size
        uint64_t v_size = value.size();
        file_.write(reinterpret_cast<const char*>(&v_size), sizeof(uint64_t));

        // Write Value
        file_.write(value.data(), value.size());

        // CRITICAL: Flush to OS immediately. 
        // In strict mode, we might want 'fsync' here, but std::flush is good for now.
        file_.flush(); 
        
        return true;
    }

    // Helper to delete the file (used after we flush MemTable to SST)
    void remove() {
        if (file_.is_open()) file_.close();
        fs::remove(get_filename(log_id_));
    }

private:
    std::string dir_;
    uint64_t log_id_;
    std::ofstream file_;

    std::string get_filename(uint64_t id) {
        return dir_ + "/log_" + std::to_string(id) + ".wal";
    }
};

// ==========================================
// The Recovery Reader
// ==========================================
// This class is ONLY used when the DB starts up to restore data.

class WALIterator {
public:
    WALIterator(const std::string& filename) {
        file_.open(filename, std::ios::binary);
    }

    bool next(std::string& out_key, std::string& out_value) {
        if (!file_.is_open() || file_.peek() == EOF) return false;

        uint64_t k_size, v_size;

        // 1. Read Key Size
        if (!file_.read(reinterpret_cast<char*>(&k_size), sizeof(uint64_t))) return false;
        
        // 2. Read Key
        out_key.resize(k_size);
        if (!file_.read(&out_key[0], k_size)) return false;

        // 3. Read Value Size
        if (!file_.read(reinterpret_cast<char*>(&v_size), sizeof(uint64_t))) return false;

        // 4. Read Value
        out_value.resize(v_size);
        if (!file_.read(&out_value[0], v_size)) return false;

        return true;
    }

private:
    std::ifstream file_;
};

#endif
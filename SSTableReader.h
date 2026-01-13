#ifndef SSTABLE_READER_H
#define SSTABLE_READER_H

#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include "Formats.h"
#include "BlockReader.h"

// Helper struct for our In-Memory Index
struct IndexEntry {
    std::string key;    // First key of the block
    BlockHandle handle; // Where the block is (offset, size)
};

class SSTableReader {
public:
    SSTableReader(const std::string& filename) 
        : filename_(filename) {}

    ~SSTableReader() {
        if (file_.is_open()) file_.close();
    }

    std::string filename() const {
        return filename_;
    }

    // 1. Initialization: Open file, read Footer, read Index
    bool open() {
        file_.open(filename_, std::ios::binary);
        if (!file_.is_open()) return false;

        // A. Seek to end to find file size
        file_.seekg(0, std::ios::end);
        uint64_t file_size = file_.tellg();
        if (file_size < 24) return false; // Too small to contain footer

        // B. Read Footer (Last 24 bytes)
        file_.seekg(file_size - 24);
        char footer_buf[24];
        file_.read(footer_buf, 24);

        // Decode Footer manually
        // (In production we would add a decode() method to Footer struct)
        Footer footer;
        std::memcpy(&footer.index_handle.offset, footer_buf, 8);
        std::memcpy(&footer.index_handle.size, footer_buf + 8, 8);
        std::memcpy(&footer.magic_number, footer_buf + 16, 8);

        // C. Read Index Block
        file_.seekg(footer.index_handle.offset);
        std::string raw_index(footer.index_handle.size, 0);
        file_.read(&raw_index[0], footer.index_handle.size);

        // D. Parse Index Block into our memory vector
        BlockReader index_parser(raw_index);
        while (index_parser.next()) {
            std::string key = index_parser.key();
            std::string val = index_parser.value(); // This is the encoded BlockHandle (16 bytes)
            
            BlockHandle handle;
            std::memcpy(&handle.offset, val.data(), 8);
            std::memcpy(&handle.size, val.data() + 8, 8);

            index_.push_back({key, handle});
        }
        return true;
    }

    // 2. The Main Query Function
    bool get(const std::string& target_key, std::string* out_value) {
        if (index_.empty()) return false;

        // A. Binary Search the Index to find the right block
        // We want the first block where block_key > target_key, then go back one.
        auto it = std::upper_bound(index_.begin(), index_.end(), target_key, 
            [](const std::string& target, const IndexEntry& entry) {
                return target < entry.key;
            });

        // If it points to begin(), the key is smaller than the first block -> Not found
        if (it == index_.begin()) return false;

        // Step back one to find the candidate block
        it--; 
        BlockHandle target_block = it->handle;

        // B. Read the Block from Disk
        std::string raw_block(target_block.size, 0);
        file_.seekg(target_block.offset);
        file_.read(&raw_block[0], target_block.size);

        // C. Search inside the block
        BlockReader block_parser(raw_block);
        while (block_parser.next()) {
            if (block_parser.key() == target_key) {
                *out_value = block_parser.value();
                return true; // Found it!
            }
        }

        return false; // Key not in this block
    }

    size_t index_size() const {
        return index_.size();
    }

    BlockHandle get_block_handle(int idx) const {
        return index_[idx].handle;
    }

    // Move the file reading logic for a block into a public helper
    std::string read_block(const BlockHandle& handle) {
        std::string buffer(handle.size, 0);
        file_.clear(); // Clear any EOF flags
        file_.seekg(handle.offset);
        file_.read(&buffer[0], handle.size);
        return buffer;
    }

private:
    std::string filename_;
    std::ifstream file_;
    std::vector<IndexEntry> index_;
};

#endif
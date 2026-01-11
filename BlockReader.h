#ifndef BLOCK_READER_H
#define BLOCK_READER_H

#include <string>
#include <cstring>
#include <vector>

class BlockReader {
public:
    // Initialize with the raw data of a block
    BlockReader(const std::string& data) 
        : data_(data), offset_(0) {}

    // Advances to the next entry. Returns false if we hit the end.
    bool next() {
        if (offset_ >= data_.size()) {
            return false; // End of block
        }

        // 1. Read Key Size (8 bytes)
        uint64_t key_size = decode_uint64(offset_);
        offset_ += 8;

        // 2. Read Key
        current_key_ = data_.substr(offset_, key_size);
        offset_ += key_size;

        // 3. Read Value Size (8 bytes)
        uint64_t val_size = decode_uint64(offset_);
        offset_ += 8;

        // 4. Read Value
        current_val_ = data_.substr(offset_, val_size);
        offset_ += val_size;

        return true;
    }

    // Accessors for the current entry
    std::string key() const { return current_key_; }
    std::string value() const { return current_val_; }

private:
    std::string data_;
    size_t offset_;
    std::string current_key_;
    std::string current_val_;

    // Helper: decodes 8 bytes from the buffer into a number
    uint64_t decode_uint64(size_t pos) {
        uint64_t val;
        // Check bounds to be safe
        if (pos + 8 > data_.size()) return 0; 
        std::memcpy(&val, &data_[pos], sizeof(uint64_t));
        return val;
    }
};

#endif
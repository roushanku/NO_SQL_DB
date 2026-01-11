#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstring>  // for memcpy
#include <cstdint>  // for uint64_t

// ==========================================
// PART 1: The Formats (Binary Layout)
// ==========================================

// 1. BlockHandle: Point to where a block is in the file
struct BlockHandle {
    uint64_t offset;
    uint64_t size;

    // Encodes this handle into 16 raw bytes
    std::string encode() const {
        std::string dst;
        dst.resize(16);
        char* ptr = &dst[0];
        // We copy the raw memory of the numbers into the string
        std::memcpy(ptr, &offset, sizeof(uint64_t));
        std::memcpy(ptr + 8, &size, sizeof(uint64_t));
        return dst;
    }
};

// 2. Footer: The fixed-size ending of the file
struct Footer {
    BlockHandle index_handle; 
    uint64_t magic_number = 0xDBE1D00; // Unique ID for our DB

    // Encodes the footer into 24 raw bytes
    std::string encode() const {
        std::string dst;
        dst.resize(24);
        char* ptr = &dst[0];
        // Copy Index Handle (16 bytes)
        std::memcpy(ptr, &index_handle.offset, sizeof(uint64_t));
        std::memcpy(ptr + 8, &index_handle.size, sizeof(uint64_t));
        // Copy Magic Number (8 bytes)
        std::memcpy(ptr + 16, &magic_number, sizeof(uint64_t));
        return dst;
    }
};

// ==========================================
// PART 2: The Block Builder (The "Packer")
// ==========================================

class BlockBuilder {
public:
    explicit BlockBuilder(size_t block_size = 4096) 
        : block_limit_(block_size) {
        buffer_.reserve(block_size);
    }

    // Add a key-value pair to the current block buffer
    void add(const std::string& key, const std::string& value) {
        // Write Key Size (8 bytes)
        put_uint64(key.size());
        // Write Key Bytes
        buffer_.append(key);
        // Write Value Size (8 bytes)
        put_uint64(value.size());
        // Write Value Bytes
        buffer_.append(value);
    }

    // Return the raw buffer to write to disk
    std::string finish() {
        return buffer_;
    }

    void reset() {
        buffer_.clear();
    }

    // Check if adding the NEXT key would overflow the 4KB limit
    bool should_flush(size_t next_key_size, size_t next_val_size) const {
        size_t estimated_addition = 8 + next_key_size + 8 + next_val_size;
        return (buffer_.size() + estimated_addition) >= block_limit_;
    }

    bool is_empty() const {
        return buffer_.empty();
    }

private:
    std::string buffer_;
    size_t block_limit_;

    // Helper: Writes a raw number (8 bytes) into the string buffer
    void put_uint64(uint64_t val) {
        char buf[8];
        std::memcpy(buf, &val, sizeof(val));
        buffer_.append(buf, sizeof(buf));
    }
};

// ==========================================
// PART 3: The Main Logic (Simulating a Flush)
// ==========================================

// Simple struct to mimic our in-memory data
struct MemEntry {
    std::string key;
    std::string value;
};

int main() {
    // 1. Mock Data: This is what sits in your RAM (MemTable)
    // It MUST be sorted before we start this process.
    std::vector<MemEntry> memtable = {
        {"apple", "fruit_1"},
        {"apricot", "fruit_2"},
        {"banana", "fruit_3"},
        {"blueberry", "fruit_4"},
        {"carrot", "veg_1"},
        {"cherry", "fruit_5"},
        {"date", "fruit_6"},
        {"elderberry", "fruit_7"},
        {"fig", "fruit_8"},
        {"grape", "fruit_9"}
    };

    // 2. Setup
    // We use a small block size (64 bytes) just to force multiple blocks 
    // so you can see the splitting happen. In real life, this is 4096.
    BlockBuilder data_builder(64); 
    BlockBuilder index_builder(4096); 
    
    std::ofstream sst_file("data/db_file.sst", std::ios::binary);

    bool is_first_key = true;
    std::string first_key_of_block;

    std::cout << "--- Starting SSTable Write ---" << std::endl;

    // 3. Iterate through MemTable and Write Data Blocks
    for (const auto& entry : memtable) {
        
        // CHECK: Is the current block full?
        if (data_builder.should_flush(entry.key.size(), entry.value.size())) {
            
            // A. Finish the Block
            std::string raw_block = data_builder.finish();
            uint64_t offset = sst_file.tellp(); // Get current file position
            uint64_t size = raw_block.size();
            
            // B. Write to Disk
            sst_file.write(raw_block.data(), size);

            std::cout << "Flushed Data Block @ " << offset << " (Size: " << size << ")" 
                      << " First Key: " << first_key_of_block << std::endl;

            // C. Add to Index (In-Memory for now)
            // We map "First Key" -> "Location of Block"
            BlockHandle handle = {offset, size};
            index_builder.add(first_key_of_block, handle.encode());

            // D. Reset
            data_builder.reset();
            is_first_key = true;
        }

        if (is_first_key) {
            first_key_of_block = entry.key;
            is_first_key = false;
        }

        data_builder.add(entry.key, entry.value);
    }

    // 4. Flush the Last Data Block (Cleanup)
    if (!data_builder.is_empty()) {
        std::string raw_block = data_builder.finish();
        uint64_t offset = sst_file.tellp();
        uint64_t size = raw_block.size();
        
        sst_file.write(raw_block.data(), size);
        std::cout << "Flushed Final Data Block @ " << offset << " (Size: " << size << ")" 
                  << " First Key: " << first_key_of_block << std::endl;

        BlockHandle handle = {offset, size};
        index_builder.add(first_key_of_block, handle.encode());
    }

    // 5. Write the Index Block
    std::string raw_index = index_builder.finish();
    uint64_t index_offset = sst_file.tellp();
    uint64_t index_size = raw_index.size();
    sst_file.write(raw_index.data(), index_size);
    
    std::cout << "--- Data Done ---" << std::endl;
    std::cout << "Written Index Block @ " << index_offset << " (Size: " << index_size << ")" << std::endl;

    // 6. Write the Footer
    Footer footer;
    footer.index_handle = {index_offset, index_size};
    std::string raw_footer = footer.encode();
    sst_file.write(raw_footer.data(), raw_footer.size());
    
    std::cout << "Written Footer (24 bytes)" << std::endl;

    sst_file.close();
    return 0;
}
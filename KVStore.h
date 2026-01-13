#ifndef KVSTORE_H
#define KVSTORE_H

#include <map>
#include <vector>
#include <string>
#include <memory>     
#include <filesystem>
#include <algorithm>
#include "WAL.h"
#include "SSTableBuilder.h"
#include "SSTableReader.h"
#include "Compaction.h"

namespace fs = std::filesystem;

// This file ties together everything we have written so far (WAL.h, SSTableBuilder.h, SSTableReader.h).

class KVStore {
public:
    // Config: directories and max memtable size
    KVStore(const std::string& db_dir, size_t memtable_limit_bytes = 1024 * 1024) 
        : db_dir_(db_dir), 
          memtable_limit_(memtable_limit_bytes) {
        
        // 1. Setup folders
        wal_dir_ = db_dir_ + "/wal";
        data_dir_ = db_dir_ + "/data";
        fs::create_directories(wal_dir_);
        fs::create_directories(data_dir_);

        // 2. Recovery / Startup
        // In a real DB, we would scan the data_dir to find existing SSTables.
        // For simplicity, we will just scan for .sst files now.
        scan_sstables();

        // 3. Initialize active WAL
        // Simple logic: we use timestamp or incrementing ID. 
        // Here we just pick a new ID based on current count.
        current_wal_id_ = sstables_.size() + 1000; 
        wal_ = std::make_unique<WAL>(wal_dir_, current_wal_id_);
        
        // 4. (TODO) Replay WAL here to restore crashed MemTable
        // We implemented the Iterator in the previous step for this exact spot.
    }

    // ==========================================
    // THE WRITE PATH
    // ==========================================
    void put(const std::string& key, const std::string& value) {
        // 1. Durability: Write to WAL
        wal_->append(key, value);

        // 2. Speed: Write to MemTable
        // Note: Using std::map keeps keys sorted automatically!
        memtable_[key] = value;
        memtable_size_ += key.size() + value.size();

        // 3. Flush Check
        if (memtable_size_ >= memtable_limit_) {
            flush_memtable();
        }
    }

    // ==========================================
    // THE READ PATH
    // ==========================================
    bool get(const std::string& key, std::string* value) {
        // 1. Check RAM (MemTable) - Most recent data
        auto it = memtable_.find(key);
        if (it != memtable_.end()) {
            *value = it->second;
            return true;
        }

        // 2. Check Disk (SSTables) - Newest to Oldest
        // We iterate in reverse because sstables_ is appended in chronological order.
        for (auto r_it = sstables_.rbegin(); r_it != sstables_.rend(); ++r_it) {
            if ((*r_it)->get(key, value)) {
                return true;
            }
        }

        return false; // Not found anywhere
    }

    // In KVStore.h

void compact() {
    if (sstables_.size() < 2) return;

    std::cout << "--- Starting Iterative Compaction ---" << std::endl;

    // 1. Keep track of original files (to delete at the end)
    std::vector<std::string> original_files;
    for (auto& r : sstables_) original_files.push_back(r->filename());

    // 2. Setup the "Accumulator" (The result of previous merges)
    // We start with the first file.
    std::shared_ptr<SSTableReader> base_reader = sstables_[0];
    
    // Track intermediate files created so we can delete them
    std::vector<std::string> temp_files_created;

    // 3. The Loop
    for (size_t i = 1; i < sstables_.size(); ++i) {
        std::shared_ptr<SSTableReader> next_reader = sstables_[i];
        
        // Generate unique name for this step
        uint64_t new_id = current_wal_id_ + i + 5000; 
        std::string output_path = data_dir_ + "/compaction_step_" + std::to_string(new_id) + ".sst";

        std::cout << "Merging: " << base_reader->filename() << " + " << next_reader->filename() 
                  << " -> " << output_path << std::endl;

        // Merge (O(N+M))
        Compactor::merge_two_files(base_reader, next_reader, output_path);

        // If 'base_reader' was a temp file from the previous step, delete it now!
        // We don't need the intermediate steps anymore.
        std::string old_base_file = base_reader->filename();
        
        // Update base to point to the new result
        base_reader = std::make_shared<SSTableReader>(output_path);
        base_reader->open();
        
        // Add new file to our tracking list
        temp_files_created.push_back(output_path);

        // cleanup immediate garbage
        // If the previous base was a "compaction_step" file, delete it from disk immediately.
        // We check if it starts with our temp prefix to be safe.
        if (old_base_file.find("compaction_step_") != std::string::npos) {
             // Close the file first (managed by shared_ptr, but we force drop logic here naturally 
             // because base_reader was reassigned above).
             // However, we need to explicitly remove it from disk.
             fs::remove(old_base_file);
             std::cout << "  (Deleted intermediate temp file: " << old_base_file << ")" << std::endl;
        }
    }

    // 4. Final Cleanup
    // Now 'base_reader' holds the final result.
    std::string final_file = base_reader->filename();

    // Clear memory
    sstables_.clear();
    sstables_.push_back(base_reader);

    // Delete the Original Source Files (1.sst, 2.sst, etc.)
    std::cout << "Cleaning up original files..." << std::endl;
    for (const auto& f : original_files) {
        if (fs::exists(f)) {
            fs::remove(f);
        }
    }

    // Rename the final temp file to something permanent (Optional but cleaner)
    std::string permanent_name = data_dir_ + "/compacted_" + std::to_string(current_wal_id_ + 1) + ".sst";
    
    // We must close the reader before renaming!
    sstables_.clear(); // Close handle
    fs::rename(final_file, permanent_name); // Rename
    
    // Re-open nicely
    auto final_reader = std::make_shared<SSTableReader>(permanent_name);
    final_reader->open();
    sstables_.push_back(final_reader);

    std::cout << "--- Compaction Complete. Final File: " << permanent_name << " ---" << std::endl;
}

private:
    std::string db_dir_;
    std::string wal_dir_;
    std::string data_dir_;
    size_t memtable_limit_;
    
    // The "Brain" Components
    std::map<std::string, std::string> memtable_; // The In-Memory sorted map
    size_t memtable_size_ = 0;
    
    std::unique_ptr<WAL> wal_;
    uint64_t current_wal_id_;

    // List of open readers for immutable files on disk
    std::vector<std::shared_ptr<SSTableReader>> sstables_;

    // Move RAM -> Disk
    void flush_memtable() {
        if (memtable_.empty()) return;

        std::cout << "[KVStore] Flushing MemTable to Disk..." << std::endl;

        // 1. Generate filename (e.g., data/1000.sst)
        uint64_t file_id = current_wal_id_; 
        std::string filename = data_dir_ + "/" + std::to_string(file_id) + ".sst";

        // 2. Write SSTable
        SSTableBuilder builder(filename);
        for (const auto& [key, val] : memtable_) {
            builder.add(key, val);
        }
        builder.finish();

        // 3. Open a Reader for this new file and add to our list
        auto reader = std::make_shared<SSTableReader>(filename);
        if (reader->open()) {
            sstables_.push_back(reader);
        }

        // 4. Reset Memory
        memtable_.clear();
        memtable_size_ = 0;

        // 5. Rotate WAL
        // Delete old WAL (since data is now safe in SST)
        wal_->remove();
        
        // Start new WAL
        current_wal_id_++;
        wal_ = std::make_unique<WAL>(wal_dir_, current_wal_id_);
    }

    // Helper to load existing files on startup
    void scan_sstables() {
        // Iterate directory, find .sst files, create Readers
        // In a real DB, we read a MANIFEST file to know the order.
        // Here, we just rely on OS sorting (not 100% robust but works for demo).
        std::vector<std::string> files;
        for (const auto& entry : fs::directory_iterator(data_dir_)) {
            if (entry.path().extension() == ".sst") {
                files.push_back(entry.path().string());
            }
        }
        // Sort files to ensure we read them in chronological order
        std::sort(files.begin(), files.end());

        for (const auto& f : files) {
            auto reader = std::make_shared<SSTableReader>(f);
            if (reader->open()) {
                sstables_.push_back(reader);
                std::cout << "[KVStore] Loaded SSTable: " << f << std::endl;
            }
        }
    }
};

#endif
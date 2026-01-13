#ifndef COMPACTION_H
#define COMPACTION_H

#include <vector>
#include <queue>
#include <memory>
#include "SSTableIterator.h"
#include "SSTableBuilder.h"

// Helper struct for the Priority Queue
struct MergeNode {
    std::string key;
    std::string value;
    int file_index; // 0 = Oldest, N = Newest
    SSTableIterator* iterator; // Pointer to the iterator

    // We want the Priority Queue to give us the SMALLEST key.
    // If keys are equal, we want the LARGEST file_index (Newer data wins).
    bool operator>(const MergeNode& other) const {
        if (key != other.key) {
            return key > other.key; // Min-Heap based on Key
        }
        return file_index < other.file_index; // Max-Heap based on File Index (Newer is better)
    }
};

class Compactor {
public:
    // Merges 'old_reader' and 'new_reader' into 'output_file'.
    // Logic is strictly O(N + M).
    static void merge_two_files(
        std::shared_ptr<SSTableReader> old_reader,
        std::shared_ptr<SSTableReader> new_reader,
        const std::string& output_file) 
    {
        // 1. Create Iterators
        SSTableIterator it_old(old_reader);
        SSTableIterator it_new(new_reader);
        
        SSTableBuilder builder(output_file);

        // 2. The Two-Pointer Loop
        while (it_old.valid() && it_new.valid()) {
            std::string k1 = it_old.key();
            std::string k2 = it_new.key();

            if (k1 < k2) {
                // Old key is smaller. No newer version exists. Keep it.
                builder.add(k1, it_old.value());
                it_old.next();
            } 
            else if (k1 > k2) {
                // New key is smaller. It's a fresh insert. Keep it.
                builder.add(k2, it_new.value());
                it_new.next();
            } 
            else {
                // Keys are EQUAL! (k1 == k2)
                // This implies an Update happened.
                // We keep the NEW value (k2) and discard the OLD one (k1).
                builder.add(k2, it_new.value());
                it_old.next();
                it_new.next();
            }
        }

        // 3. Flush Remaining Data
        // If Old file has leftovers, append them
        while (it_old.valid()) {
            builder.add(it_old.key(), it_old.value());
            it_old.next();
        }

        // If New file has leftovers, append them
        while (it_new.valid()) {
            builder.add(it_new.key(), it_new.value());
            it_new.next();
        }

        builder.finish();
    }
};

#endif
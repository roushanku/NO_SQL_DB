#include <iostream>
#include <vector>
#include "WAL.h"

int main() {
    std::string wal_dir = "mydb_wal";
    uint64_t current_log_id = 100;

    // ============================================
    // 1. THE WRITE (Simulating Database running)
    // ============================================
    {
        std::cout << "[DB] Starting up. Opening WAL..." << std::endl;
        WAL wal(wal_dir, current_log_id);

        wal.append("user_1", "Alice");
        wal.append("user_2", "Bob");
        wal.append("user_3", "Charlie");

        std::cout << "[DB] Written 3 entries to WAL. Simulating 'Crash' (Closing writer)..." << std::endl;
        // Destructor closes the file.
    }

    // ============================================
    // 2. THE RECOVERY (Simulating DB Restart)
    // ============================================
    std::cout << "\n[RECOVERY] Database restarting..." << std::endl;
    std::cout << "[RECOVERY] Checking WAL for unsaved data..." << std::endl;

    std::string log_file = wal_dir + "/log_100.wal";
    WALIterator reader(log_file);

    std::string key, value;
    int restored_count = 0;

    while (reader.next(key, value)) {
        std::cout << "  -> Restored: " << key << " = " << value << std::endl;
        // In a real DB, we would do: memtable.put(key, value);
        restored_count++;
    }

    if (restored_count == 0) {
        std::cout << "[RECOVERY] No data found in WAL." << std::endl;
    } else {
        std::cout << "[RECOVERY] Successfully restored " << restored_count << " records to MemTable." << std::endl;
    }

    return 0;
}
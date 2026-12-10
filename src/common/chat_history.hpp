#pragma once

#include <chrono>
#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

namespace chat {

enum class Direction {
    Incoming,
    Outgoing
};

struct Entry {
    std::chrono::system_clock::time_point timestamp;
    Direction direction;
    std::string text;
};

class ChatHistory {
public:
    explicit ChatHistory(std::string file_path = "chat_history.txt");

    void add_message(Direction direction, std::string text);

    std::vector<Entry> snapshot() const;

    std::string serialize_payload() const;

private:
    void load_from_file();

    std::string file_path_;
    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
};

}

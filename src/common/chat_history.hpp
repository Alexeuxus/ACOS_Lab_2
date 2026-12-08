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
    void add_message(Direction direction, std::string text);

    std::vector<Entry> snapshot() const;

    std::string serialize_payload() const;

private:
    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
};

} // namespace chat

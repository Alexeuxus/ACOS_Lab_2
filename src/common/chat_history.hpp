#pragma once

#include <iostream>
#include <mutex>
#include <string>
#include <vector>

namespace common {

enum class MessageDirection {
    Outgoing,
    Incoming
};

struct ChatEntry {
    std::string timestamp;
    MessageDirection direction;
    std::string text;
};

class ChatHistory {
public:
    explicit ChatHistory(std::string file_path);

    ChatHistory(const ChatHistory&) = delete;
    ChatHistory& operator=(const ChatHistory&) = delete;

    void add_message(MessageDirection dir, const std::string& text);

    std::vector<ChatEntry> get_all() const;

    void print(std::ostream& out = std::cout) const;

    std::size_t size() const;

private:
    void load_from_file();
    void append_to_file(const ChatEntry& entry) const;
    static std::string current_timestamp();

    std::string file_path_;
    mutable std::mutex mutex_;
    std::vector<ChatEntry> entries_;
};

} // namespace common

#include <stdexcept>
#include <utility>

#include "chat_history.hpp"

namespace chat {

void ChatHistory::add_message(Direction direction, std::string text) {
    if (text.find('\n') != std::string::npos ||
        text.find('\r') != std::string::npos ||
        text.find('|') != std::string::npos) {
        throw std::invalid_argument("Invalid chat message text");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    entries_.push_back(Entry{
        std::chrono::system_clock::now(),
        direction,
        std::move(text)
    });
}

std::vector<Entry> ChatHistory::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
}

std::string ChatHistory::serialize_payload() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::string payload;

    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (i != 0) {
            payload += '|';
        }
        payload += entries_[i].text;
    }

    return payload;
}

} // namespace chat

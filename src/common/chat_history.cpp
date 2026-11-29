#include "chat_history.hpp"

#include <chrono>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace common {

namespace {

std::string direction_to_tag(MessageDirection dir) {
    return (dir == MessageDirection::Outgoing) ? "OUT" : "IN";
}

MessageDirection tag_to_direction(const std::string& tag) {
    return (tag == "OUT") ? MessageDirection::Outgoing : MessageDirection::Incoming;
}


std::string format_file_line(const ChatEntry& entry) {
    return "[" + entry.timestamp + "] | " + direction_to_tag(entry.direction) + " | " + entry.text + "\n";
}

bool parse_file_line(const std::string& line, ChatEntry& out_entry) {
    if (line.size() < 26 || line.front() != '[') {
        return false;
    }
    const auto close_bracket = line.find(']');
    if (close_bracket == std::string::npos) {
        return false;
    }

    const std::string ts = line.substr(1, close_bracket - 1);
    const std::string sep1 = " | ";
    if (line.compare(close_bracket + 1, sep1.size(), sep1) != 0) {
        return false;
    }

    const auto dir_start = close_bracket + 1 + sep1.size();
    const auto second_sep = line.find(sep1, dir_start);
    if (second_sep == std::string::npos) {
        return false;
    }

    const std::string dir_str = line.substr(dir_start, second_sep - dir_start);
    const std::string text = line.substr(second_sep + sep1.size());

    out_entry = ChatEntry{ts, tag_to_direction(dir_str), text};
    return true;
}

} // namespace

ChatHistory::ChatHistory(std::string file_path)
    : file_path_(std::move(file_path)) {
    load_from_file();
}

std::string ChatHistory::current_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t now_c = std::chrono::system_clock::to_time_t(now);

    std::tm tm_buf{};
    localtime_r(&now_c, &tm_buf);

    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void ChatHistory::add_message(MessageDirection dir, const std::string& text) {
    ChatEntry entry{current_timestamp(), dir, text};

    std::lock_guard<std::mutex> lock(mutex_);
    entries_.push_back(entry);
    append_to_file(entry);
}

std::vector<ChatEntry> ChatHistory::get_all() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
}

std::size_t ChatHistory::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

void ChatHistory::print(std::ostream& out) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (entries_.empty()) {
        out << "[История пуста]\n";
        return;
    }

    out << "=== История переписки (" << entries_.size() << ") ===\n";
    for (const auto& entry : entries_) {
        const char* prefix = (entry.direction == MessageDirection::Outgoing) ? "Я" : "Собеседник";
        out << "[" << entry.timestamp << "] " << prefix << ": " << entry.text << "\n";
    }
    out << "=================================\n";
}

void ChatHistory::load_from_file() {
    std::ifstream ifs(file_path_);
    if (!ifs.is_open()) {
        return; 
    }

    std::string line;
    while (std::getline(ifs, line)) {
        ChatEntry entry;
        if (parse_file_line(line, entry)) {
            entries_.push_back(std::move(entry));
        }
    }
}

void ChatHistory::append_to_file(const ChatEntry& entry) const {
    const int fd = ::open(file_path_.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) {
        return; 
    }

    const std::string line = format_file_line(entry);
    const char* data = line.data();
    std::size_t total_written = 0;

    while (total_written < line.size()) {
        const ssize_t written = ::write(fd, data + total_written, line.size() - total_written);
        if (written <= 0) {
            break;
        }
        total_written += static_cast<std::size_t>(written);
    }

    ::close(fd);
}

} // namespace common

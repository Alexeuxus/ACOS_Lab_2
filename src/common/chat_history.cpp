#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

#include "chat_history.hpp"

namespace chat {

ChatHistory::ChatHistory(std::string file_path)
    : file_path_(std::move(file_path)) {
    load_from_file();
}

void ChatHistory::load_from_file() {
    std::ifstream input(file_path_);
    if (!input) {
        std::error_code error;
        const bool exists = std::filesystem::exists(file_path_, error);
        if (error || exists) {
            throw std::runtime_error(
                "Unable to read chat history file: " + file_path_
            );
        }
        return;
    }

    std::string line;
    while (std::getline(input, line)) {
        const std::size_t first_separator = line.find('|');
        const std::size_t second_separator =
            first_separator == std::string::npos
                ? std::string::npos
                : line.find('|', first_separator + 1);

        if (first_separator == std::string::npos ||
            second_separator == std::string::npos ||
            line.find('|', second_separator + 1) != std::string::npos) {
            throw std::runtime_error(
                "Invalid entry in chat history file: " + file_path_
            );
        }

        const std::string_view timestamp_text(
            line.data(),
            first_separator
        );
        std::int64_t timestamp_ms = 0;
        const auto result = std::from_chars(
            timestamp_text.data(),
            timestamp_text.data() + timestamp_text.size(),
            timestamp_ms
        );

        if (result.ec != std::errc{} ||
            result.ptr != timestamp_text.data() + timestamp_text.size()) {
            throw std::runtime_error(
                "Invalid timestamp in chat history file: " + file_path_
            );
        }

        const std::string_view direction_text(
            line.data() + first_separator + 1,
            second_separator - first_separator - 1
        );
        Direction direction;
        if (direction_text == "IN") {
            direction = Direction::Incoming;
        } else if (direction_text == "OUT") {
            direction = Direction::Outgoing;
        } else {
            throw std::runtime_error(
                "Invalid direction in chat history file: " + file_path_
            );
        }

        const std::string text = line.substr(second_separator + 1);
        if (text.find('|') != std::string::npos) {
            throw std::runtime_error(
                "Invalid message text in chat history file: " + file_path_
            );
        }

        entries_.push_back(Entry{
            std::chrono::system_clock::time_point{
                std::chrono::milliseconds{timestamp_ms}
            },
            direction,
            text
        });
    }

    if (input.bad()) {
        throw std::runtime_error(
            "Error while reading chat history file: " + file_path_
        );
    }
}

void ChatHistory::add_message(Direction direction, std::string text) {
    if (text.empty() ||
        text.find('\n') != std::string::npos ||
        text.find('\r') != std::string::npos ||
        text.find('|') != std::string::npos) {
        throw std::invalid_argument("Invalid chat message text");
    }

    const auto timestamp = std::chrono::system_clock::now();
    const auto timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        timestamp.time_since_epoch()
    ).count();

    const char* direction_text = nullptr;
    switch (direction) {
        case Direction::Incoming:
            direction_text = "IN";
            break;
        case Direction::Outgoing:
            direction_text = "OUT";
            break;
        default:
            throw std::invalid_argument("Invalid chat message direction");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream output(file_path_, std::ios::app);
    if (!output) {
        throw std::runtime_error(
            "Unable to write chat history file: " + file_path_
        );
    }

    output << timestamp_ms << '|' << direction_text << '|' << text << '\n';
    output.flush();
    if (!output) {
        throw std::runtime_error(
            "Error while writing chat history file: " + file_path_
        );
    }

    entries_.push_back(Entry{timestamp, direction, std::move(text)});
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

}

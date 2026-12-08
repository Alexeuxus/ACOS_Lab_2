#include "socket_io.hpp"

#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

void send_all(int fd, std::string_view data) {
    std::size_t total_sent = 0;
    while (total_sent < data.size()) {
        const ssize_t sent = ::send(
            fd,
            data.data() + total_sent,
            data.size() - total_sent,
            MSG_NOSIGNAL
        );
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw std::runtime_error(std::string("send_all failed: ") + std::strerror(errno));
        }
        if (sent == 0) {
            throw std::runtime_error("send_all failed: peer closed connection");
        }
        total_sent += static_cast<std::size_t>(sent);
    }
}

LineReader::LineReader(int fd) noexcept
    : fd_(fd) {}

std::optional<std::string> LineReader::recv_line() {
    while (true) {
        const std::size_t nl_pos = buffer_.find('\n');
        if (nl_pos != std::string::npos) {
            std::string line = buffer_.substr(0, nl_pos);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            buffer_.erase(0, nl_pos + 1);
            return line;
        }

        char chunk[1024];
        const ssize_t received = ::recv(fd_, chunk, sizeof(chunk), 0);
        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw std::runtime_error(std::string("recv_line failed: ") + std::strerror(errno));
        }
        if (received == 0) {
            if (buffer_.empty()) {
                return std::nullopt;
            }
            std::string remaining = std::move(buffer_);
            buffer_.clear();
            return remaining;
        }

        buffer_.append(chunk, static_cast<std::size_t>(received));
    }
}

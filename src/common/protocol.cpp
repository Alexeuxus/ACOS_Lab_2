#include <charconv>
#include <stdexcept>
#include <string>
#include <system_error>

#include "protocol.hpp"

namespace protocol {

namespace {

// extracts word from line
std::string_view next_token(std::string_view& input) noexcept {
    while (!input.empty() && input.front() == ' ') {
        input.remove_prefix(1);
    }

    if (input.empty()) {
        return {};
    }

    const std::size_t separator = input.find(' ');

    if (separator == std::string_view::npos) {
        const std::string_view token = input;
        input = {};
        return token;
    }

    const std::string_view token = input.substr(0, separator);
    input.remove_prefix(separator);

    return token;
}

void validate_payload(const std::string& payload, bool is_message) {
    if (payload.find('\n') != std::string::npos ||
        payload.find('\r') != std::string::npos) {
        throw std::invalid_argument(
            "Payload must contain exactly one line"
        );
    }

    if (is_message && payload.find('|') != std::string::npos) {
        throw std::invalid_argument(
            "Message payload cannot contain '|'");
    }
}

} // namespace

// forms message into a string
std::string serialize(const Message& message) {
    if (message.id == 0) {
        throw std::invalid_argument("Message ID cannot be zero");
    }

    const char* kind_text = nullptr;
    const char* command_text = nullptr;
    bool include_payload = false;
    bool is_message = false;

    switch (message.kind) {
        case MessageKind::Request:
            kind_text = "REQ";

            switch (message.command) {
                case Command::Ping:
                    command_text = "PING";
                    break;

                case Command::Msg:
                    command_text = "MSG";
                    include_payload = true;
                    is_message = true;
                    break;

                case Command::History:
                    command_text = "HISTORY";
                    break;

                default:
                    throw std::invalid_argument(
                        "Invalid command for REQUEST"
                    );
            }
            break;

        case MessageKind::Response:
            kind_text = "RES";

            switch (message.command) {
                case Command::Pong:
                    command_text = "PONG";
                    break;

                case Command::Ok:
                    command_text = "OK";
                    break;

                case Command::History:
                    command_text = "HISTORY";
                    include_payload = !message.payload.empty();
                    break;

                default:
                    throw std::invalid_argument(
                        "Invalid command for RESPONSE"
                    );
            }
            break;

        default:
            throw std::invalid_argument("Unknown message kind");
    }

    if (!include_payload && !message.payload.empty()) {
        throw std::invalid_argument(
            "This command cannot contain a payload"
        );
    }

    validate_payload(message.payload, is_message);

    // example: REQ <id> PING
    // RES <id> PONG

    // REQ <id> MSG <text>
    // RES <id> OK

    // REQ <id> HISTORY
    // RES <id> HISTORY <payload>
    std::string result = std::string(kind_text) + " " +
                         std::to_string(message.id) + " " +
                         command_text;

    if (include_payload) {
        result += " ";
        result += message.payload;
    }

    return result;
}

// forms string into a message
Message parse(std::string_view line) {
    if (line.find('\n') != std::string_view::npos ||
        line.find('\r') != std::string_view::npos) {
        throw std::invalid_argument(
            "Message must contain exactly one line"
        );
    }

    const std::string_view kind_token = next_token(line);
    const std::string_view id_token = next_token(line);
    const std::string_view command_token = next_token(line);
    const bool has_payload_separator = !line.empty();

    if (kind_token.empty() || id_token.empty() || command_token.empty()) {
        throw std::invalid_argument(
            "Invalid message format"
        );
    }

    std::string_view payload;

    if (has_payload_separator) {
        if (line.front() != ' ') {
            throw std::invalid_argument(
                "Invalid payload separator"
            );
        }
        line.remove_prefix(1);
        payload = line;
    }

    MessageKind kind;

    if (kind_token == "REQ") {
        kind = MessageKind::Request;
    } else if (kind_token == "RES") {
        kind = MessageKind::Response;
    } else {
        throw std::invalid_argument(
            "Unknown message kind: " + std::string(kind_token)
        );
    }

    std::uint64_t id = 0;

    const auto result = std::from_chars(
        id_token.data(),
        id_token.data() + id_token.size(),
        id,
        10
    );

    if (result.ec != std::errc{} ||
        result.ptr != id_token.data() + id_token.size() ||
        id == 0) {
        throw std::invalid_argument("Invalid message ID");
    }

    Command command;
    bool needs_payload = false;
    bool is_message = false;

    if (kind == MessageKind::Request) {
        if (command_token == "PING") {
            command = Command::Ping;
        } else if (command_token == "MSG") {
            command = Command::Msg;
            needs_payload = true;
            is_message = true;
        } else if (command_token == "HISTORY") {
            command = Command::History;
        } else {
            throw std::invalid_argument(
                "Unknown request command: " + std::string(command_token)
            );
        }
    } else {
        if (command_token == "PONG") {
            command = Command::Pong;
        } else if (command_token == "OK") {
            command = Command::Ok;
        } else if (command_token == "HISTORY") {
            command = Command::History;
        } else {
            throw std::invalid_argument(
                "Unknown response command: " + std::string(command_token)
            );
        }
    }

    if (needs_payload && !has_payload_separator) {
        throw std::invalid_argument(
            "MSG request requires a payload separator"
        );
    }

    if (is_message) {
        validate_payload(std::string(payload), true);
    } else if (payload.find('\n') != std::string_view::npos ||
               payload.find('\r') != std::string_view::npos) {
        throw std::invalid_argument(
            "Payload must contain exactly one line"
        );
    }

    const bool permits_payload =
        (kind == MessageKind::Request && command == Command::Msg) ||
        (kind == MessageKind::Response && command == Command::History);

    if (has_payload_separator && !permits_payload) {
        throw std::invalid_argument(
            "This command cannot contain a payload"
        );
    }

    return Message{kind, id, command, std::string(payload)};
}

} // namespace protocol

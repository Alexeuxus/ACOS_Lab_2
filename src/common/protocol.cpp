#include "protocol.hpp"

#include <charconv>
#include <stdexcept>
#include <utility>

namespace protocol {

namespace {

std::string_view command_to_string(Command cmd) {
    switch (cmd) {
        case Command::Ping:    return "PING";
        case Command::Pong:    return "PONG";
        case Command::Msg:     return "MSG";
        case Command::Ok:      return "OK";
        case Command::History: return "HISTORY";
    }
    throw std::invalid_argument("Unknown protocol command");
}

Command string_to_command(std::string_view str) {
    if (str == "PING")    return Command::Ping;
    if (str == "PONG")    return Command::Pong;
    if (str == "MSG")     return Command::Msg;
    if (str == "OK")      return Command::Ok;
    if (str == "HISTORY") return Command::History;
    throw std::invalid_argument("Unknown command token: " + std::string(str));
}

} // namespace

std::string serialize(const Message& message) {
    if (message.id == 0) {
        throw std::invalid_argument("Message ID cannot be zero");
    }
    if (message.payload.find('\n') != std::string::npos ||
        message.payload.find('\r') != std::string::npos) {
        throw std::invalid_argument("Payload must not contain newline characters");
    }

    std::string out;
    out += (message.kind == MessageKind::Request) ? "REQ " : "RES ";
    out += std::to_string(message.id);
    out += ' ';
    out += command_to_string(message.command);

    if (message.command == Command::Msg ||
        (message.kind == MessageKind::Response && message.command == Command::History)) {
        out += ' ';
        out += message.payload;
    }

    return out;
}

Message parse(std::string_view line) {
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.remove_suffix(1);
    }

    const auto sp1 = line.find(' ');
    if (sp1 == std::string_view::npos) {
        throw std::invalid_argument("Malformed message: missing kind");
    }

    const std::string_view kind_tok = line.substr(0, sp1);
    MessageKind kind;
    if (kind_tok == "REQ") {
        kind = MessageKind::Request;
    } else if (kind_tok == "RES") {
        kind = MessageKind::Response;
    } else {
        throw std::invalid_argument("Invalid message kind");
    }

    const std::string_view rest1 = line.substr(sp1 + 1);
    const auto sp2 = rest1.find(' ');
    if (sp2 == std::string_view::npos) {
        throw std::invalid_argument("Malformed message: missing id");
    }

    const std::string_view id_tok = rest1.substr(0, sp2);
    std::uint64_t id = 0;
    const auto [ptr, ec] = std::from_chars(id_tok.data(), id_tok.data() + id_tok.size(), id);
    if (ec != std::errc() || ptr != id_tok.data() + id_tok.size() || id == 0) {
        throw std::invalid_argument("Invalid message id");
    }

    const std::string_view rest2 = rest1.substr(sp2 + 1);
    const auto sp3 = rest2.find(' ');

    const std::string_view cmd_tok = (sp3 == std::string_view::npos) ? rest2 : rest2.substr(0, sp3);
    const Command command = string_to_command(cmd_tok);

    std::string payload;
    if (sp3 != std::string_view::npos) {
        payload = std::string(rest2.substr(sp3 + 1));
    }

    return Message{kind, id, command, std::move(payload)};
}

} // namespace protocol

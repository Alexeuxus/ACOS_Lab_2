#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace protocol {

enum class MessageKind {
    Request,
    Response
};

enum class Command {
    Ping,
    Pong,
    Msg,
    Ok,
    History
};

struct Message {
    MessageKind kind;
    std::uint64_t id;
    Command command;
    std::string payload;
};

std::string serialize(const Message& message);

Message parse(std::string_view line);

} // namespace protocol

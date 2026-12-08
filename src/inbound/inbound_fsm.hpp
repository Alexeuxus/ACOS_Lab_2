#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "../common/chat_history.hpp"
#include "../common/protocol.hpp"
#include "../common/socket_writer.hpp"

namespace inbound {

enum class State {
    WaitRequest,
    ValidateRequest,
    ExecuteCommand,
    SendResponse,
    ProtocolError
};

class InboundFSM {
public:
    InboundFSM();
    explicit InboundFSM(chat::ChatHistory& history);

    State state() const noexcept;

    void handle_request(
        SocketWriter& writer,
        const protocol::Message& request
    );

private:
    State state_;
    std::optional<std::uint64_t> last_request_id_;
    chat::ChatHistory owned_history_;
    chat::ChatHistory* history_;
};

} // namespace inbound

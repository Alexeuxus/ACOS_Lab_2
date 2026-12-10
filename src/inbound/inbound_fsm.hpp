#pragma once

#include <cstdint>
#include <optional>

#include "../common/chat_history.hpp"
#include "../common/protocol.hpp"
#include "../common/socket_writer.hpp"

namespace inbound {

enum class State {
    WaitRequest,
    ValidateRequest,
    ExecuteCommand,
    SendResponse,
    ProtocolError,
    Stopped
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
    void transition_to(State next);

    State state_ = State::WaitRequest;
    std::optional<std::uint64_t> last_request_id_;
    chat::ChatHistory owned_history_;
    chat::ChatHistory* history_;
};

}

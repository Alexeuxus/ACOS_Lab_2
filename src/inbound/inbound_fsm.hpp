#pragma once

#include "../common/chat_history.hpp"
#include "../common/protocol.hpp"
#include "../common/socket_writer.hpp"

namespace inbound {

enum class State {
    WaitingRequest,
    ProcessingRequest,
    SendingResponse,
    Error,
    Stopped
};

class InboundFSM {
public:
    InboundFSM();
    explicit InboundFSM(chat::ChatHistory& history);

    void handle_request(
        SocketWriter& writer,
        const protocol::Message& request
    );

    State state() const noexcept;

private:
    void transition_to(State next);

    chat::ChatHistory owned_history_;
    chat::ChatHistory* history_;
    State state_ = State::WaitingRequest;
};

} // namespace inbound

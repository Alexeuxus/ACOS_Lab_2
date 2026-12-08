#include <stdexcept>
#include <utility>

#include "inbound_fsm.hpp"

namespace inbound {

InboundFSM::InboundFSM()
    : state_(State::WaitRequest),
      last_request_id_(std::nullopt),
      history_(&owned_history_) {}

InboundFSM::InboundFSM(chat::ChatHistory& history)
    : state_(State::WaitRequest),
      last_request_id_(std::nullopt),
      history_(&history) {}

State InboundFSM::state() const noexcept {
    return state_;
}

void InboundFSM::handle_request(
    SocketWriter& writer,
    const protocol::Message& request
) {
    state_ = State::ValidateRequest;

    if (request.kind != protocol::MessageKind::Request) {
        state_ = State::ProtocolError;
        throw std::invalid_argument("Expected request message");
    }

    if (request.id == 0) {
        state_ = State::ProtocolError;
        throw std::invalid_argument("Request id must be positive");
    }

    if (last_request_id_.has_value() && request.id <= *last_request_id_) {
        state_ = State::ProtocolError;
        throw std::invalid_argument("Request id must be strictly increasing");
    }

    if (request.command == protocol::Command::Ping ||
        request.command == protocol::Command::History) {
        if (!request.payload.empty()) {
            state_ = State::ProtocolError;
            throw std::invalid_argument("Unexpected payload for command");
        }
    } else if (request.command == protocol::Command::Msg) {
        if (request.payload.empty()) {
            state_ = State::ProtocolError;
            throw std::invalid_argument("MSG payload must not be empty");
        }
        if (request.payload.find('\n') != std::string::npos ||
            request.payload.find('\r') != std::string::npos ||
            request.payload.find('|') != std::string::npos) {
            state_ = State::ProtocolError;
            throw std::invalid_argument("MSG payload contains forbidden characters");
        }
    } else {
        state_ = State::ProtocolError;
        throw std::invalid_argument("Unsupported request command");
    }

    last_request_id_ = request.id;

    state_ = State::ExecuteCommand;

    protocol::Message response{
        protocol::MessageKind::Response,
        request.id,
        protocol::Command::Pong,
        ""
    };

    if (request.command == protocol::Command::Ping) {
        response.command = protocol::Command::Pong;
    } else if (request.command == protocol::Command::Msg) {
        history_->add_message(chat::Direction::Incoming, request.payload);
        response.command = protocol::Command::Ok;
    } else if (request.command == protocol::Command::History) {
        response.command = protocol::Command::History;
        response.payload = history_->serialize_payload();
    }

    state_ = State::SendResponse;

    const std::string serialized = protocol::serialize(response);
    writer.send_line(serialized);

    state_ = State::WaitRequest;
}

} // namespace inbound

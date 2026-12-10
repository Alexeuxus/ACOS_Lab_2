#include <stdexcept>
#include <string>

#include "inbound_fsm.hpp"

namespace inbound {

InboundFSM::InboundFSM()
    : history_(&owned_history_) {
}

InboundFSM::InboundFSM(chat::ChatHistory& history)
    : history_(&history) {
}

State InboundFSM::state() const noexcept {
    return state_;
}

void InboundFSM::transition_to(State next) {
    bool allowed = false;

    switch (state_) {
        case State::WaitRequest:
            allowed =
                next == State::ValidateRequest ||
                next == State::Stopped;
            break;

        case State::ValidateRequest:
            allowed =
                next == State::ExecuteCommand ||
                next == State::ProtocolError;
            break;

        case State::ExecuteCommand:
            allowed =
                next == State::SendResponse ||
                next == State::ProtocolError;
            break;

        case State::SendResponse:
            allowed =
                next == State::WaitRequest ||
                next == State::ProtocolError;
            break;

        case State::ProtocolError:
            allowed =
                next == State::WaitRequest ||
                next == State::Stopped;
            break;

        case State::Stopped:
            allowed = false;
            break;
    }

    if (!allowed) {
        throw std::logic_error("Invalid FSM state transition");
    }

    state_ = next;
}

void InboundFSM::handle_request(
    SocketWriter& writer,
    const protocol::Message& request
) {
    if (state_ != State::WaitRequest) {
        throw std::logic_error("FSM is not waiting for a request");
    }

    transition_to(State::ValidateRequest);

    try {
        if (request.kind != protocol::MessageKind::Request) {
            throw std::invalid_argument("Expected request message");
        }

        if (request.id == 0) {
            throw std::invalid_argument("Request id must be positive");
        }

        if (last_request_id_.has_value() &&
            request.id <= *last_request_id_) {
            throw std::invalid_argument(
                "Request id must be strictly increasing"
            );
        }

        switch (request.command) {
            case protocol::Command::Ping:
            case protocol::Command::History:
                if (!request.payload.empty()) {
                    throw std::invalid_argument(
                        "Unexpected payload for command"
                    );
                }
                break;

            case protocol::Command::Msg:
                if (request.payload.empty()) {
                    throw std::invalid_argument(
                        "MSG payload must not be empty"
                    );
                }
                if (request.payload.find('\n') != std::string::npos ||
                    request.payload.find('\r') != std::string::npos ||
                    request.payload.find('|') != std::string::npos) {
                    throw std::invalid_argument(
                        "MSG payload contains forbidden characters"
                    );
                }
                break;

            default:
                throw std::invalid_argument(
                    "Unsupported request command"
                );
        }

        last_request_id_ = request.id;
        transition_to(State::ExecuteCommand);

        protocol::Message response{
            protocol::MessageKind::Response,
            request.id,
            protocol::Command::Pong,
            {}
        };

        switch (request.command) {
            case protocol::Command::Ping:
                response.command = protocol::Command::Pong;
                break;

            case protocol::Command::Msg:
                history_->add_message(
                    chat::Direction::Incoming,
                    request.payload
                );
                response.command = protocol::Command::Ok;
                break;

            case protocol::Command::History:
                response.command = protocol::Command::History;
                response.payload = history_->serialize_payload();
                break;

            default:
                throw std::invalid_argument(
                    "Unsupported request command"
                );
        }

        transition_to(State::SendResponse);
        writer.send_line(protocol::serialize(response));
        transition_to(State::WaitRequest);
    } catch (...) {
        if (state_ == State::ValidateRequest ||
            state_ == State::ExecuteCommand) {
            transition_to(State::ProtocolError);
            transition_to(State::WaitRequest);
        } else if (state_ == State::SendResponse) {
            transition_to(State::ProtocolError);
            transition_to(State::Stopped);
        }
        throw;
    }
}

}

#include <iostream>
#include <stdexcept>

#include "connection_loop.hpp"
#include "../common/socket_io.hpp"
#include "inbound_fsm.hpp"

namespace inbound {

namespace {

void run_connection_impl(
    int fd,
    SocketWriter& writer,
    InboundFSM& fsm,
    const ResponseHandler& on_response
) {
    LineReader reader(fd);

    while (true) {
        const auto line = reader.recv_line();
        if (!line.has_value()) {
            return;
        }

        const protocol::Message message = protocol::parse(*line);

        switch (message.kind) {
            case protocol::MessageKind::Request:
                if (message.command == protocol::Command::Msg) {
                    std::cout << "\n[Собеседник]: " << message.payload
                              << "\n> " << std::flush;
                }
                fsm.handle_request(writer, message);
                break;

            case protocol::MessageKind::Response:
                if (!on_response) {
                    throw std::logic_error(
                        "Response handler is not configured"
                    );
                }
                on_response(message);
                break;

            default:
                throw std::invalid_argument("Unknown message kind");
        }
    }
}

}

void run_connection(
    int fd,
    SocketWriter& writer,
    const ResponseHandler& on_response
) {
    InboundFSM fsm;
    run_connection_impl(fd, writer, fsm, on_response);
}

void run_connection(
    int fd,
    SocketWriter& writer,
    chat::ChatHistory& history,
    const ResponseHandler& on_response
) {
    InboundFSM fsm(history);
    run_connection_impl(fd, writer, fsm, on_response);
}

}

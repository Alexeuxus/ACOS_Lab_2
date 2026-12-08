#pragma once

#include <atomic>
#include <iostream>
#include <string>

#include "../common/chat_history.hpp"
#include "outbound_fsm.hpp"

namespace outbound {

class Cli {
public:
    Cli(
        OutboundFSM& fsm,
        chat::ChatHistory& history,
        std::istream& in = std::cin,
        std::ostream& out = std::cout
    );

    void run();

    void stop() noexcept;

private:
    void handle_line(const std::string& line);
    void handle_ping();
    void handle_msg(const std::string& text);
    void handle_history();
    void print_help();

    OutboundFSM& fsm_;
    chat::ChatHistory& history_;
    std::istream& in_;
    std::ostream& out_;
    std::atomic<bool> running_{false};
};

}

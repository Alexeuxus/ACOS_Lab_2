#include <sys/socket.h>

#include <atomic>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include "common/chat_history.hpp"
#include "common/fd_guard.hpp"
#include "common/socket_writer.hpp"
#include "inbound/connection_loop.hpp"
#include "inbound/listener.hpp"
#include "outbound/cli.hpp"
#include "outbound/connector.hpp"
#include "outbound/outbound_fsm.hpp"

namespace {

struct Config {
    std::uint16_t listen_port = 9001;
    std::string peer_host = "127.0.0.1";
    std::uint16_t peer_port = 9002;
};

std::uint16_t parse_port(const std::string& raw) {
    size_t idx = 0;
    const int value = std::stoi(raw, &idx, 10);
    if (idx != raw.size() || value <= 0 || value > 65535) {
        throw std::invalid_argument("Некорректный порт: " + raw);
    }
    return static_cast<std::uint16_t>(value);
}

Config parse_args(int argc, char* argv[]) {
    Config cfg;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--listen-port" && i + 1 < argc) {
            cfg.listen_port = parse_port(argv[++i]);
        } else if (arg == "--peer-host" && i + 1 < argc) {
            cfg.peer_host = argv[++i];
        } else if (arg == "--peer-port" && i + 1 < argc) {
            cfg.peer_port = parse_port(argv[++i]);
        } else {
            throw std::invalid_argument("Неизвестный или неполный аргумент: " + arg);
        }
    }
    return cfg;
}

FdGuard establish_peer_connection(const Config& cfg) {
    try {
        std::cout << "Попытка подключения к " << cfg.peer_host << ":" << cfg.peer_port << "...\n";
        FdGuard peer_fd = outbound::connect_to_peer(cfg.peer_host, cfg.peer_port);
        std::cout << "Подключено к peer " << cfg.peer_host << ":" << cfg.peer_port << "!\n";
        return peer_fd;
    } catch (const std::exception&) {
        std::cout << "Peer недоступен. Ожидание входящего подключения на порту "
                  << cfg.listen_port << "...\n";
        FdGuard listener = network::create_listener(cfg.listen_port);
        FdGuard peer_fd = network::accept_connection(listener.get());
        std::cout << "Входящее подключение установлено!\n";
        return peer_fd;
    }
}

class ThreadGuard {
public:
    explicit ThreadGuard(std::thread& t) noexcept : t_(t) {}
    ~ThreadGuard() {
        if (t_.joinable()) {
            t_.join();
        }
    }
private:
    std::thread& t_;
};

} // namespace

int main(int argc, char* argv[]) {
    try {
        const Config cfg = parse_args(argc, argv);

        FdGuard peer_fd = establish_peer_connection(cfg);
        SocketWriter writer(peer_fd.get());

        const std::string history_file =
            "chat_history_" + std::to_string(cfg.listen_port) + ".txt";
        chat::ChatHistory history(history_file);
        outbound::OutboundFSM outbound_fsm(writer);
        outbound::Cli cli(outbound_fsm, history);

        std::thread reader_thread([&]() {
            try {
                inbound::run_connection(
                    peer_fd.get(),
                    writer,
                    history,
                    [&outbound_fsm](const protocol::Message& resp) {
                        outbound_fsm.on_response(resp);
                    }
                );
            } catch (const std::exception& ex) {
                std::cerr << "\n[Сеть] " << ex.what() << "\n";
            }
            outbound_fsm.on_disconnect();
            cli.stop();
        });
        ThreadGuard reader_guard(reader_thread);

        cli.run();

        outbound_fsm.on_disconnect();
        ::shutdown(peer_fd.get(), SHUT_RDWR);

        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка запуска: " << ex.what() << "\n";
        return 1;
    }
}

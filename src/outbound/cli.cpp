#include "cli.hpp"

#include <chrono>
#include <string_view>
#include <vector>

namespace outbound {

namespace {

std::string trim_left(std::string_view sv) {
    const auto pos = sv.find_first_not_of(" \t\r\n");
    if (pos == std::string_view::npos) {
        return "";
    }
    return std::string(sv.substr(pos));
}

std::vector<std::string> split_payload(std::string_view payload) {
    std::vector<std::string> items;
    if (payload.empty()) {
        return items;
    }

    std::size_t start = 0;
    while (true) {
        const std::size_t pos = payload.find('|', start);
        if (pos == std::string_view::npos) {
            items.emplace_back(payload.substr(start));
            break;
        }
        items.emplace_back(payload.substr(start, pos - start));
        start = pos + 1;
    }
    return items;
}

}

Cli::Cli(OutboundFSM& fsm, chat::ChatHistory& history, std::istream& in, std::ostream& out)
    : fsm_(fsm), history_(history), in_(in), out_(out) {}

void Cli::stop() noexcept {
    running_.store(false);
}

void Cli::run() {
    running_.store(true);
    print_help();

    std::string line;
    while (running_.load()) {
        out_ << "> " << std::flush;
        if (!std::getline(in_, line)) {
            out_ << "\nЗавершение работы CLI...\n";
            running_.store(false);
            break;
        }

        if (!running_.load()) {
            break;
        }

        handle_line(line);
    }
}

void Cli::handle_line(const std::string& line) {
    const std::string trimmed = trim_left(line);
    if (trimmed.empty()) {
        return;
    }

    if (trimmed == "/ping") {
        handle_ping();
    } else if (trimmed == "/history") {
        handle_history();
    } else if (trimmed == "/quit" || trimmed == "/exit") {
        out_ << "Выход из чата...\n";
        stop();
    } else if (trimmed == "/help") {
        print_help();
    } else if (trimmed == "/msg") {
        out_ << "[Ошибка] Укажите текст сообщения: /msg <текст>\n";
    } else if (trimmed.rfind("/msg ", 0) == 0) {
        const std::string text = trim_left(std::string_view(trimmed).substr(5));
        if (text.empty()) {
            out_ << "[Ошибка] Сообщение не может быть пустым.\n";
            return;
        }
        handle_msg(text);
    } else if (trimmed[0] == '/') {
        out_ << "[Ошибка] Неизвестная команда. Введите /help для списка команд.\n";
    } else {
        out_ << "[Подсказка] Используйте /msg <текст> для отправки сообщения или /help.\n";
    }
}

void Cli::handle_ping() {
    const auto start = std::chrono::steady_clock::now();
    const RequestResult res = fsm_.send_request(protocol::Command::Ping);
    const auto end = std::chrono::steady_clock::now();

    const auto rtt_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    switch (res.status) {
        case RequestStatus::Success:
            out_ << "[PONG] Ответ получен (id=" << res.response->id
                 << ", rtt=" << rtt_ms << " мс)\n";
            break;
        case RequestStatus::Timeout:
            out_ << "[Таймаут] " << res.error_message << "\n";
            break;
        case RequestStatus::Disconnected:
            out_ << "[Отключено] " << res.error_message << "\n";
            stop();
            break;
        case RequestStatus::ProtocolError:
            out_ << "[Ошибка протокола] " << res.error_message << "\n";
            break;
    }
}

void Cli::handle_msg(const std::string& text) {
    if (text.find('|') != std::string::npos ||
        text.find('\n') != std::string::npos ||
        text.find('\r') != std::string::npos) {
        out_ << "[Ошибка] Сообщение не должно содержать символ '|' или перевод строки.\n";
        return;
    }

    const RequestResult res = fsm_.send_request(protocol::Command::Msg, text);

    switch (res.status) {
        case RequestStatus::Success:
            history_.add_message(chat::Direction::Outgoing, text);
            out_ << "[Отправлено] " << text << "\n";
            break;
        case RequestStatus::Timeout:
            out_ << "[Таймаут] Не удалось доставить сообщение: " << res.error_message << "\n";
            break;
        case RequestStatus::Disconnected:
            out_ << "[Отключено] " << res.error_message << "\n";
            stop();
            break;
        case RequestStatus::ProtocolError:
            out_ << "[Ошибка протокола] " << res.error_message << "\n";
            break;
    }
}

void Cli::handle_history() {
    const RequestResult res = fsm_.send_request(protocol::Command::History);

    switch (res.status) {
        case RequestStatus::Success: {
            const std::vector<std::string> messages = split_payload(res.response->payload);
            if (messages.empty()) {
                out_ << "[История на удаленном узле пуста]\n";
            } else {
                out_ << "=== История сообщений peer (" << messages.size() << ") ===\n";
                for (std::size_t i = 0; i < messages.size(); ++i) {
                    out_ << "  " << (i + 1) << ". " << messages[i] << "\n";
                }
                out_ << "=================================\n";
            }
            break;
        }
        case RequestStatus::Timeout:
            out_ << "[Таймаут] " << res.error_message << "\n";
            break;
        case RequestStatus::Disconnected:
            out_ << "[Отключено] " << res.error_message << "\n";
            stop();
            break;
        case RequestStatus::ProtocolError:
            out_ << "[Ошибка протокола] " << res.error_message << "\n";
            break;
    }
}

void Cli::print_help() {
    out_ << "Доступные команды:\n"
         << "  /ping         — проверить связь с узлом\n"
         << "  /msg <текст>  — отправить сообщение\n"
         << "  /history      — запросить историю переписки у собеседника\n"
         << "  /quit         — выйти из программы\n";
}

}

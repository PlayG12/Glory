#include "console.h"

#include <iostream>
#include <thread>
#include <utility>

namespace glory {

Console::Console() : state_(std::make_shared<State>()) {
    auto state = state_;
    std::thread([state]() {
        std::string line;
        while (state->running.load()) {
            if (!std::getline(std::cin, line)) {
                break;
            }

            std::lock_guard<std::mutex> lock(state->mutex);
            state->lines.push_back(std::move(line));
        }
    }).detach();
}

Console::~Console() {
    if (state_ != nullptr) {
        state_->running.store(false);
    }
}

bool Console::poll(std::string& line) {
    if (state_ == nullptr) {
        return false;
    }

    std::lock_guard<std::mutex> lock(state_->mutex);
    if (state_->lines.empty()) {
        return false;
    }

    line = std::move(state_->lines.front());
    state_->lines.pop_front();
    return true;
}

} // namespace glory

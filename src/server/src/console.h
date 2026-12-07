#pragma once

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <string>

namespace glory {

// 服务器控制台输入：后台线程读取 stdin，主循环非阻塞轮询指令
class Console {
public:
    Console();
    ~Console();

    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // 取出一条待处理指令；没有指令时返回 false
    bool poll(std::string& line);

private:
    struct State {
        std::mutex mutex;
        std::deque<std::string> lines;
        std::atomic<bool> running{true};
    };

    std::shared_ptr<State> state_;
};

} // namespace glory

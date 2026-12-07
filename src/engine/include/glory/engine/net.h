#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include <enet.h>

namespace glory {

struct NetEvent {
    enum class Type {
        None,
        Connected,
        Disconnected,
        Received,
    };

    Type type = Type::None;
    uint32_t peer_id = 0;
    uint8_t channel = 0;
    bool reliable = false;
    std::vector<uint8_t> payload;
};

// 对 ENet 的轻量封装：用自增 peer_id 屏蔽 ENetPeer*，避免上层持有裸指针
class NetHost {
public:
    NetHost() = default;
    ~NetHost();

    NetHost(const NetHost&) = delete;
    NetHost& operator=(const NetHost&) = delete;

    bool start_server(uint16_t port, int max_clients);
    bool start_client();
    void stop();

    bool connect(const char* host, uint16_t port);
    bool poll(NetEvent& event, uint32_t timeout_ms = 0);

    void send(uint32_t peer_id, const void* data, size_t size, bool reliable, uint8_t channel);
    void flush();
    void disconnect(uint32_t peer_id);

    bool valid() const { return host_ != nullptr; }
    size_t peer_count() const { return peers_.size(); }

private:
    ENetHost* host_ = nullptr;
    std::unordered_map<ENetPeer*, uint32_t> peer_ids_;
    std::unordered_map<uint32_t, ENetPeer*> peers_;
    uint32_t next_peer_id_ = 1;
};

} // namespace glory

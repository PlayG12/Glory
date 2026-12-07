#include "glory/engine/net.h"

#include "glory/engine/log.h"
#include "glory/shared/config.h"

namespace glory {
namespace {

bool ensure_enet() {
    static const bool initialized = enet_initialize() == 0;
    if (!initialized) {
        log_error("ENet 初始化失败");
    }
    return initialized;
}

} // namespace

NetHost::~NetHost() {
    stop();
}

bool NetHost::start_server(uint16_t port, int max_clients) {
    if (!ensure_enet()) {
        return false;
    }
    stop();

    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = port;

    host_ = enet_host_create(&address, static_cast<size_t>(max_clients), config::kChannelCount, 0, 0);
    if (host_ == nullptr) {
        log_error("创建服务器失败，端口 %u 可能已被占用", static_cast<unsigned>(port));
        return false;
    }

    log_info("服务器监听端口 %u，最大连接数 %d", static_cast<unsigned>(port), max_clients);
    return true;
}

bool NetHost::start_client() {
    if (!ensure_enet()) {
        return false;
    }
    stop();

    host_ = enet_host_create(nullptr, 1, config::kChannelCount, 0, 0);
    if (host_ == nullptr) {
        log_error("创建客户端网络失败");
        return false;
    }
    return true;
}

bool NetHost::connect(const char* host, uint16_t port) {
    if (host_ == nullptr) {
        return false;
    }

    ENetAddress address{};
    if (enet_address_set_host(&address, host) != 0) {
        log_error("无法解析服务器地址: %s", host);
        return false;
    }
    address.port = port;

    ENetPeer* peer = enet_host_connect(host_, &address, config::kChannelCount, 0);
    if (peer == nullptr) {
        log_error("发起连接失败");
        return false;
    }

    const uint32_t peer_id = next_peer_id_++;
    peer_ids_[peer] = peer_id;
    peers_[peer_id] = peer;

    log_info("正在连接 %s:%u", host, static_cast<unsigned>(port));
    return true;
}

void NetHost::stop() {
    if (host_ == nullptr) {
        return;
    }

    for (const auto& [peer, id] : peer_ids_) {
        enet_peer_disconnect_now(peer, 0);
    }
    enet_host_flush(host_);
    enet_host_destroy(host_);

    host_ = nullptr;
    peer_ids_.clear();
    peers_.clear();
    next_peer_id_ = 1;
}

bool NetHost::poll(NetEvent& event, uint32_t timeout_ms) {
    event = NetEvent{};
    if (host_ == nullptr) {
        return false;
    }

    ENetEvent enet_event{};
    if (enet_host_service(host_, &enet_event, timeout_ms) <= 0) {
        return false;
    }

    switch (enet_event.type) {
    case ENET_EVENT_TYPE_CONNECT: {
        const uint32_t peer_id = next_peer_id_++;
        peer_ids_[enet_event.peer] = peer_id;
        peers_[peer_id] = enet_event.peer;

        event.type = NetEvent::Type::Connected;
        event.peer_id = peer_id;
        return true;
    }
    case ENET_EVENT_TYPE_DISCONNECT: {
        const auto it = peer_ids_.find(enet_event.peer);
        if (it == peer_ids_.end()) {
            return false;
        }

        event.type = NetEvent::Type::Disconnected;
        event.peer_id = it->second;
        peers_.erase(it->second);
        peer_ids_.erase(it);
        return true;
    }
    case ENET_EVENT_TYPE_RECEIVE: {
        const auto it = peer_ids_.find(enet_event.peer);
        if (it != peer_ids_.end()) {
            event.type = NetEvent::Type::Received;
            event.peer_id = it->second;
            event.channel = static_cast<uint8_t>(enet_event.channelID);
            event.reliable = (enet_event.packet->flags & ENET_PACKET_FLAG_RELIABLE) != 0;
            event.payload.assign(enet_event.packet->data,
                                 enet_event.packet->data + enet_event.packet->dataLength);
        }
        enet_packet_destroy(enet_event.packet);
        return event.type == NetEvent::Type::Received;
    }
    default:
        return false;
    }
}

void NetHost::send(uint32_t peer_id, const void* data, size_t size, bool reliable, uint8_t channel) {
    if (host_ == nullptr || data == nullptr || size == 0) {
        return;
    }

    const auto it = peers_.find(peer_id);
    if (it == peers_.end() || it->second == nullptr) {
        return;
    }

    const enet_uint32 flags = reliable ? ENET_PACKET_FLAG_RELIABLE : 0;
    ENetPacket* packet = enet_packet_create(data, size, flags);
    if (packet == nullptr) {
        log_error("创建网络数据包失败");
        return;
    }

    enet_peer_send(it->second, channel, packet);
    enet_host_flush(host_);
}

void NetHost::flush() {
    if (host_ != nullptr) {
        enet_host_flush(host_);
    }
}

void NetHost::disconnect(uint32_t peer_id) {
    const auto it = peers_.find(peer_id);
    if (it == peers_.end() || it->second == nullptr) {
        return;
    }

    enet_peer_disconnect(it->second, 0);
    enet_host_flush(host_);
}

} // namespace glory

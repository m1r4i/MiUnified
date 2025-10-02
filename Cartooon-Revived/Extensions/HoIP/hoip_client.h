#pragma once
#define ASIO_STANDALONE
#include <asio.hpp>
#include <thread>
#include <atomic>
#include <mutex>
#include <queue>
#include <optional>
#include <unordered_set>
#include <deque>
#include <array>

#include "hoip_protocol.h"
#include "../../MiUnified/Event/EventDispatcher.h"

using asio::ip::udp;

namespace hoip {

    struct HandFrame {
        uint32_t timestamp{};
        uint32_t seq{};
        HandDataPayload data{};
    };

    struct ThrowEvent {
        uint32_t timestamp{};
        uint32_t seq{};
        ShakePayload data{};
    };

    struct ClientOptions {
        int heartbeat_ms = 1000;      // HOIPDECORATED ëóêMä‘äu
        int throw_dedup_window = 128; // ìäù±Seqèdï°ñhé~ÉEÉBÉìÉhÉE
        uint16_t discover_port = 20000;
    };

    class Client {
    public:
        explicit Client(const ClientOptions& opt = {});
        ~Client();

        void start();
        void stop();

        void send_shake_start();
        void send_complete();

        bool is_connected() const { return connected_; }
        EventDispatcher& GetDispatcher() { return dispatcher_; }
        const EventDispatcher& GetDispatcher() const { return dispatcher_; }

        void poll_events();

    private:
        void do_discover();
        void on_discover_received(const asio::error_code& ec, std::size_t n,
            const udp::endpoint& sender,
            std::shared_ptr<std::array<uint8_t, 65536>> rx_buf);
        void bind_data_socket_and_handshake(uint16_t server_port);
        void schedule_heartbeat();
        void do_receive_data();
        void handle_packet(uint8_t* data, std::size_t len, const asio::ip::udp::endpoint&);

        void send_ack(uint32_t seq);
        void remember_seq(uint32_t s);
        bool seen_seq(uint32_t s) const;

    private:
        ClientOptions opt_;
        asio::io_context io_;
        std::unique_ptr<std::thread> io_thread_;

        // UDP
        udp::socket  discover_sock_;
        udp::endpoint broadcast_ep_;
        udp::socket  data_sock_;
        udp::endpoint server_ep_;
        udp::endpoint sender_ep_;

        std::unique_ptr<asio::steady_timer> hb_timer_;

        std::atomic<bool> running_{ false };
        std::atomic<bool> connected_{ false };

        std::deque<uint32_t> recent_seqs_;
        std::unordered_set<uint32_t> recent_set_;

        EventDispatcher dispatcher_;

        std::mutex event_mtx_;
        std::queue<std::unique_ptr<Event>> event_q_;

        asio::executor_work_guard<asio::io_context::executor_type> work_guard_{ io_.get_executor() };

        mutable std::mutex seq_mtx_;
    };

} // namespace hoip

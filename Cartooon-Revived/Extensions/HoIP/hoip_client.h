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
#include <chrono>
#include "hoip_protocol.h"
#include "../../MiUnified/Event/EventDispatcher.h"

using asio::ip::udp;

namespace hoip {

    // ============================
    // データ構造
    // ============================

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

    // ============================
    // クライアント設定
    // ============================

    struct ClientOptions {
        int heartbeat_ms = 1000;           // HOIPDECORATED 送信間隔
        int timeout_ms = 5000;             // 接続タイムアウト時間
        int throw_dedup_window = 128;      // 投擲Seq重複防止ウィンドウ
        uint16_t discover_port = 20000;    // サーバー探索ポート
    };

    // ============================
    // HoIP クライアント
    // ============================

    class Client {
    public:
        explicit Client(const ClientOptions& opt = {});
        ~Client();

        // ---- 基本操作 ----
        void start();
        void stop();

        // ---- ステータス確認 ----
        bool is_connected() const { return connected_; }
        bool is_running() const { return running_; }

        // ---- メッセージ送信 ----
        void send_shake_start();
        void send_complete();

        // ---- イベント処理 ----
        EventDispatcher& GetDispatcher() { return dispatcher_; }
        const EventDispatcher& GetDispatcher() const { return dispatcher_; }
        void poll_events();

    private:
        // ---- サーバー探索 ----
        void do_discover();
        void on_discover_received(
            const asio::error_code& ec,
            std::size_t n,
            const udp::endpoint& sender,
            std::shared_ptr<std::array<uint8_t, 65536>> rx_buf
        );

        // ---- 接続・切断管理 ----
        void bind_data_socket_and_handshake(uint16_t server_port);
        void handle_disconnect();

        // ---- タイマー管理 ----
        void schedule_heartbeat();
        void schedule_timeout_check();

        // ---- データ受信 ----
        void do_receive_data();
        void handle_packet(uint8_t* data, std::size_t len, const udp::endpoint& ep);

        // ---- ACK送信 ----
        void send_ack(uint32_t seq);

        // ---- シーケンス番号管理 ----
        void remember_seq(uint32_t s);
        bool seen_seq(uint32_t s) const;

    private:
        // ---- 設定 ----
        ClientOptions opt_;

        // ---- ASIO ----
        asio::io_context io_;
        asio::executor_work_guard<asio::io_context::executor_type> work_guard_;
        std::unique_ptr<std::thread> io_thread_;

        // ---- ソケット ----
        udp::socket discover_sock_;
        udp::socket data_sock_;
        udp::endpoint broadcast_ep_;
        udp::endpoint server_ep_;

        // ---- タイマー ----
        std::unique_ptr<asio::steady_timer> hb_timer_;
        std::unique_ptr<asio::steady_timer> timeout_timer_;

        // ---- 状態管理 ----
        std::atomic<bool> running_{ false };
        std::atomic<bool> connected_{ false };
        std::chrono::steady_clock::time_point last_packet_time_;

        // ---- シーケンス番号重複防止 ----
        mutable std::mutex seq_mtx_;
        std::deque<uint32_t> recent_seqs_;
        std::unordered_set<uint32_t> recent_set_;

        // ---- イベント管理 ----
        EventDispatcher dispatcher_;
        std::mutex event_mtx_;
        std::queue<std::unique_ptr<Event>> event_q_;
    };

} // namespace hoip
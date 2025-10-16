#include "../../MiUnified/Logger/DebugLog.h"
#include "hoip_client.h"
#include "Event/hoip_event.h"
#include <iostream>

namespace hoip {
    using asio::ip::udp;

    // ============================
    // HoIP クライアント実装
    // ============================

    Client::Client(const ClientOptions& opt)
        : opt_(opt), io_(), work_guard_(asio::make_work_guard(io_)),
        discover_sock_(io_), data_sock_(io_) {
        // コンストラクタ
        // io_context と work_guard、UDPソケット(discover/data)を初期化
    }

    Client::~Client() { stop(); }

    // ---- クライアント開始 ----
    void Client::start() {
        if (running_.exchange(true)) return; // 二重起動防止

        DBG_INFO("HoIP Client Started...");

        try {
            asio::error_code ec;

            // --- Discover用UDPソケットの準備 ---
            discover_sock_.open(udp::v4(), ec);
            if (ec) { DBG_ERROR("discover open err: " + ec.message()); running_ = false; return; }

            // ブロードキャストを許可
            discover_sock_.set_option(asio::socket_base::broadcast(true), ec);
            if (ec) { DBG_ERROR("broadcast option err: " + ec.message()); discover_sock_.close(); running_ = false; return; }

            // サーバー探索先（ブロードキャストアドレス）
            broadcast_ep_ = udp::endpoint(asio::ip::address_v4::broadcast(), opt_.discover_port);
            do_discover();

            // io_context を別スレッドで実行
            io_thread_ = std::make_unique<std::thread>([this]() {
                try { io_.run(); }
                catch (const std::exception& e) { DBG_ERROR(std::string("io_context run exception: ") + e.what()); }
                catch (...) { DBG_ERROR("io_context run unknown exception"); }
                });
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("Client::start exception: ") + e.what());
            running_ = false;
        }
    }

    // ---- クライアント停止 ----
    void Client::stop() {
        if (!running_.exchange(false)) return;

        // io_context 上でタイマーとソケットを安全に停止
        asio::post(io_, [this] {
            asio::error_code ec;
            if (hb_timer_) { hb_timer_->cancel(); hb_timer_.reset(); }
            if (timeout_timer_) { timeout_timer_->cancel(); timeout_timer_.reset(); }
            if (discover_sock_.is_open()) discover_sock_.close(ec);
            if (data_sock_.is_open())     data_sock_.close(ec);
            });

        io_.stop();
        if (io_thread_ && io_thread_->joinable()) io_thread_->join();
        io_thread_.reset();

        io_.restart();
        connected_ = false;

        // シーケンス番号・イベントキューをクリア
        { std::scoped_lock lk(seq_mtx_); recent_seqs_.clear(); recent_set_.clear(); }
        { std::scoped_lock lk(event_mtx_); std::queue<std::unique_ptr<Event>> empty; std::swap(event_q_, empty); }

        DBG_INFO("HoIP Client Stopped.");
    }

    // ---- 切断検知と再接続 ----
    void Client::handle_disconnect() {
        if (!running_) return;

        bool was_connected = connected_.exchange(false);
        if (!was_connected) return; // 既に切断済み

        DBG_WARN("Connection lost. Attempting to reconnect...");

        // 切断イベントを発行
        auto ev = std::make_unique<ConnectionStatusEvent>();
        ev->connected = false;
        {
            std::scoped_lock lk(event_mtx_);
            event_q_.push(std::move(ev));
        }

        // タイマーとソケットをクリーンアップ
        asio::post(io_, [this] {
            asio::error_code ec;
            if (hb_timer_) { hb_timer_->cancel(); hb_timer_.reset(); }
            if (timeout_timer_) { timeout_timer_->cancel(); timeout_timer_.reset(); }
            if (data_sock_.is_open()) data_sock_.close(ec);
            });

        // 再探索を開始
        do_discover();
    }

    // ---- タイムアウト監視タイマー開始 ----
    void Client::schedule_timeout_check() {
        if (!running_ || !connected_) return;

        try {
            timeout_timer_ = std::make_unique<asio::steady_timer>(io_);
            timeout_timer_->expires_after(std::chrono::milliseconds(opt_.timeout_ms));
            timeout_timer_->async_wait([this](const asio::error_code& ec) {
                if (ec || !running_) return;

                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                    now - last_packet_time_).count();

                if (elapsed > opt_.timeout_ms) {
                    DBG_WARN("Connection timeout: no packets for " + std::to_string(elapsed) + "ms");
                    handle_disconnect();
                }
                else {
                    schedule_timeout_check(); // 再スケジュール
                }
                });
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("schedule_timeout_check exception: ") + e.what());
        }
    }

    // ---- Discover（サーバー探索） ----
    void Client::do_discover() {
        if (!running_) return;

        try {
            auto buf = std::make_shared<std::vector<uint8_t>>(hoip::pack(MsgType::HOIPDISCOVER));
            // ブロードキャストで HOIPDISCOVER を送信
            discover_sock_.async_send_to(asio::buffer(*buf), broadcast_ep_,
                [this, buf](const asio::error_code& ec, std::size_t) {
                    if (!running_) return;
                    if (ec) { DBG_ERROR("discover send err: " + ec.message()); return; }

                    // 応答(IMHERE)を非同期で待つ
                    auto rx_buf = std::make_shared<std::array<uint8_t, 65536>>();
                    auto ep = std::make_shared<udp::endpoint>();

                    discover_sock_.async_receive_from(asio::buffer(*rx_buf), *ep,
                        [this, rx_buf, ep](const asio::error_code& e, std::size_t n) {
                            if (!running_) return;
                            on_discover_received(e, n, *ep, rx_buf);
                        });
                });
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("do_discover exception: ") + e.what());
        }
    }

    // ---- Discover 応答処理 (IMHERE) ----
    void Client::on_discover_received(const asio::error_code& ec, std::size_t n,
        const udp::endpoint& sender,
        std::shared_ptr<std::array<uint8_t, 65536>> rx_buf) {
        if (!running_ || connected_) return;
        if (ec || n < sizeof(Header)) { if (running_) do_discover(); return; }

        Header h{};
        if (!parse_header(rx_buf->data(), h) ||
            h.type != static_cast<uint8_t>(MsgType::IMHERE)) {
            // HOIPDISCOVER 応答でない場合、再度探索
            if (running_) do_discover();
            return;
        }

        // サーバーポート番号をパケットから取り出す
        uint16_t server_port = 0;
        const auto body_len = n - sizeof(Header);
        const uint8_t* body = rx_buf->data() + sizeof(Header);

        if (body_len >= 1 && body[0] == '{') {
            // JSON 形式 {"port":30000}
            std::string s(reinterpret_cast<const char*>(body), body_len);
            auto pos = s.find("\"port\"");
            if (pos != std::string::npos) {
                auto p = s.find_first_of("0123456789", pos);
                if (p != std::string::npos) {
                    server_port = static_cast<uint16_t>(std::stoi(s.substr(p)));
                }
            }
        }
        else if (body_len >= 2) {
            // 2byte BE (ビッグエンディアン)
            uint16_t be; std::memcpy(&be, body, 2);
            server_port = ntohs(be);
        }

        if (server_port == 0) {
            DBG_WARN("IMHERE payload had no valid port; retry discover.");
            do_discover(); return;
        }

        server_ep_ = udp::endpoint(sender.address(), server_port);
        DBG_INFO("Discovered server: " + server_ep_.address().to_string() + ":" + std::to_string(server_port));

        // データソケットをバインドし、StartTracking送信
        bind_data_socket_and_handshake(server_port);
    }

    // ---- データ用ソケットをバインド & StartTracking送信 ----
    void Client::bind_data_socket_and_handshake(uint16_t /*server_port*/) {
        if (!running_) return;

        asio::error_code ec;

        if (data_sock_.is_open()) {
            DBG_INFO("Closing existing data socket");
            data_sock_.close(ec);
        }

        data_sock_.open(udp::v4(), ec);
        if (ec) {
            DBG_ERROR("data socket open error: " + ec.message());
            return;
        }

#if defined(_WIN32)
        // Windows特有のICMPポートアンリーチャブル問題を回避
        {
            DWORD bytes = 0;
            BOOL  newBehavior = FALSE;
            ::WSAIoctl(data_sock_.native_handle(), SIO_UDP_CONNRESET,
                &newBehavior, sizeof(newBehavior),
                NULL, 0, &bytes, NULL, NULL);
        }
#endif

        // クライアントの受信ポートは 31000-31100 の範囲を優先
        uint16_t lport = 0;
        bool bound = false;

        for (uint16_t port = 31000; port <= 31100 && !bound; ++port) {
            ec.clear();
            data_sock_.bind(udp::endpoint(udp::v4(), port), ec);
            if (!ec) {
                lport = port;
                bound = true;
                DBG_INFO("Successfully bound to port " + std::to_string(port));
            }
        }

        if (!bound) {
            // 指定範囲でバインドできなければ OS に任せる
            DBG_WARN("Failed to bind to 31000-31100 range, using OS-assigned port");
            data_sock_.bind(udp::endpoint(udp::v4(), 0), ec);
            if (ec) {
                DBG_ERROR("data socket bind error: " + ec.message());
                return;
            }
            lport = data_sock_.local_endpoint(ec).port();
        }

        auto local_ep = data_sock_.local_endpoint(ec);
        DBG_INFO("Client data socket: " + local_ep.address().to_string() + ":" + std::to_string(lport));
        DBG_INFO("Server endpoint: " + server_ep_.address().to_string() + ":" + std::to_string(server_ep_.port()));

        // StartTracking パケット作成（クライアントのポート番号を通知）
        auto pkt = std::make_shared<std::vector<uint8_t>>(pack(MsgType::StartTracking));
        uint16_t port_be = htons(lport);
        pkt->insert(pkt->end(),
            reinterpret_cast<uint8_t*>(&port_be),
            reinterpret_cast<uint8_t*>(&port_be) + sizeof(port_be));

        auto* hdr = reinterpret_cast<Header*>(pkt->data());
        hdr->length = htons(static_cast<uint16_t>(pkt->size()));

        DBG_INFO("Sending StartTracking (" + std::to_string(pkt->size()) + " bytes) with client port " + std::to_string(lport));

        data_sock_.async_send_to(asio::buffer(*pkt), server_ep_,
            [this, pkt, lport](const asio::error_code& send_ec, std::size_t bytes_sent) {
                if (send_ec) {
                    DBG_ERROR("send StartTracking error: " + send_ec.message());
                }
                else {
                    DBG_INFO("StartTracking sent: " + std::to_string(bytes_sent) + " bytes");
                }
            });

        do_receive_data();   // サーバーからのデータ受信開始
        schedule_heartbeat(); // 定期ハートビート開始
    }

    // ---- ハートビート送信 ----
    void Client::schedule_heartbeat() {
        if (!running_) return;

        try {
            hb_timer_ = std::make_unique<asio::steady_timer>(io_);
            hb_timer_->expires_after(std::chrono::milliseconds(opt_.heartbeat_ms));
            hb_timer_->async_wait([this](const asio::error_code& ec) {
                if (ec || !running_) return;

                try {
                    auto pkt = std::make_shared<std::vector<uint8_t>>(hoip::pack(MsgType::HOIPDECORATED));
                    data_sock_.async_send_to(asio::buffer(*pkt), server_ep_,
                        [pkt](const asio::error_code& e, std::size_t) {
                            if (e) DBG_WARN("heartbeat send err(" + std::to_string(e.value()) + "): " + e.message());
                        });
                    schedule_heartbeat(); // 再スケジュール
                }
                catch (const std::exception& e) {
                    DBG_ERROR(std::string("heartbeat exception: ") + e.what());
                }
                });
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("schedule_heartbeat exception: ") + e.what());
        }
    }

    // ---- サーバーからのデータ受信ループ ----
    void Client::do_receive_data() {
        if (!running_) return;

        try {
            auto rx_buf = std::make_shared<std::array<uint8_t, 65536>>();
            auto ep = std::make_shared<udp::endpoint>();

            data_sock_.async_receive_from(asio::buffer(*rx_buf), *ep,
                [this, rx_buf, ep](const asio::error_code& ec, std::size_t n) {
                    if (!running_) return;

                    if (ec) {
                        if (ec == asio::error::operation_aborted) {
                            DBG_INFO("Receive operation cancelled");
                            return;
                        }

                        DBG_ERROR("async_receive_from error(" + std::to_string(ec.value()) + "): " + ec.message());

                        // ネットワークエラーは切断として扱う
                        if (connected_) {
                            handle_disconnect();
                        }
                        return;
                    }

                    DBG_INFO("Received packet: " + std::to_string(n) + " bytes from " +
                        ep->address().to_string() + ":" + std::to_string(ep->port()));

                    // パケット受信時刻を更新
                    last_packet_time_ = std::chrono::steady_clock::now();

                    handle_packet(rx_buf->data(), n, *ep);

                    if (running_) do_receive_data(); // 再度待機
                });
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("do_receive_data exception: ") + e.what());
        }
    }

    // ---- パケット解析・イベント生成 ----
    void Client::handle_packet(uint8_t* data, std::size_t len, const udp::endpoint& ep) {

        if (len < sizeof(Header)) {
            DBG_ERROR("Packet too small: " + std::to_string(len));
            return;
        }

        Header h{};
        if (!parse_header(data, h)) {
            DBG_ERROR("parse_header failed: raw_magic=" + std::to_string(*(uint16_t*)data));
            return;
        }
        if (!connected_) {
            connected_ = true;
            last_packet_time_ = std::chrono::steady_clock::now();

            auto ev = std::make_unique<ConnectionStatusEvent>();
            ev->connected = true;
            {
                std::scoped_lock lk(event_mtx_);
                event_q_.push(std::move(ev));
            }

            // タイムアウト監視を開始
            schedule_timeout_check();
        }

        server_ep_ = ep;
        auto type = static_cast<MsgType>(h.type);

        try {
            switch (type) {

            case MsgType::HandData:
            {
                // 手のトラッキングデータ
                constexpr std::size_t expected = sizeof(Header) + sizeof(HandDataPayload);
                if (h.length != expected) {
                    DBG_WARN("HandData length mismatch");
                    break;
                }

                HandFrame f{ h.timestamp, h.seq };
                std::memcpy(&f.data, data + sizeof(Header), sizeof(HandDataPayload));

                auto ev = std::make_unique<HandDataEvent>();
                ev->frame = f;
                {
                    std::scoped_lock lk(event_mtx_);
                    event_q_.push(std::move(ev));
                }
                break;
            }

            case MsgType::HOIPSHAKED:
            {
                // ダーツ投擲完了イベント
                DBG_INFO("Processing HOIPSHAKED with seq=" + std::to_string(h.seq));
                constexpr std::size_t expected = sizeof(Header) + sizeof(ShakePayload);
                if (h.length != expected) {
                    DBG_ERROR("HOIPSHAKED length mismatch");
                    break;
                }

                // 重複シーケンスなら ACK だけ返して無視
                if (seen_seq(h.seq)) {
                    DBG_INFO("HOIPSHAKED seq=" + std::to_string(h.seq) + " already seen, skipping");
                    send_ack(h.seq);
                    break;
                }

                // 新規シーケンス
                remember_seq(h.seq);
                DBG_INFO("HOIPSHAKED seq=" + std::to_string(h.seq) + " is new, processing");

                ThrowEvent f{ h.timestamp, h.seq };
                std::memcpy(&f.data, data + sizeof(Header), sizeof(ShakePayload));

                auto ev = std::make_unique<ThrowDetectedEvent>();
                ev->event = f;
                {
                    std::scoped_lock lk(event_mtx_);
                    event_q_.push(std::move(ev));
                }

                DBG_INFO("Sending ACK for seq=" + std::to_string(h.seq));
                send_ack(h.seq);
                DBG_INFO("ThrowDetectedEvent queued successfully");
                break;
            }

            default:
                DBG_WARN("Unknown message type: 0x" + std::to_string(h.type));
                break;
            }
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("handle_packet exception: ") + e.what());
        }
    }

    // ---- ACK(受信確認)をサーバーに送信 ----
    void Client::send_ack(uint32_t seq) {
        if (!running_) {
            DBG_WARN("send_ack called but client not running");
            return;
        }

        if (!data_sock_.is_open()) {
            DBG_ERROR("send_ack: data socket is not open");
            return;
        }

        try {
            auto pkt = std::make_shared<std::vector<uint8_t>>(hoip::pack(MsgType::HOIPDRUNK, seq));

            DBG_INFO("Sending HOIPDRUNK ACK for seq=" + std::to_string(seq));

            data_sock_.async_send_to(asio::buffer(*pkt), server_ep_,
                [this, pkt, seq](const asio::error_code& e, std::size_t bytes_sent) {
                    if (e) {
                        DBG_ERROR("send_ack error for seq=" + std::to_string(seq) + ": " + e.message());
                    }
                    else {
                        DBG_INFO("ACK sent successfully for seq=" + std::to_string(seq));
                    }
                });
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("send_ack exception for seq=") + std::to_string(seq) + ": " + e.what());
        }
    }

    // ---- 任意API: Shake開始通知 ----
    void Client::send_shake_start() {
        if (!running_) return;
        try {
            auto pkt = hoip::pack(MsgType::HOIPSHAKESTART);
            asio::error_code ec;
            data_sock_.send_to(asio::buffer(pkt), server_ep_, 0, ec);
            if (ec) DBG_ERROR("send_shake_start error: " + ec.message());
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("send_shake_start exception: ") + e.what());
        }
    }

    // ---- 任意API: 完了通知 ----
    void Client::send_complete() {
        if (!running_) return;
        try {
            auto pkt = hoip::pack(MsgType::HOIPCOMPLETE);
            asio::error_code ec;
            data_sock_.send_to(asio::buffer(pkt), server_ep_, 0, ec);
            if (ec) DBG_ERROR("send_complete error: " + ec.message());
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("send_complete exception: ") + e.what());
        }
    }

    // ---- シーケンス番号重複防止 ----
    void Client::remember_seq(uint32_t s) {
        std::scoped_lock lk(seq_mtx_);
        if (recent_set_.count(s)) return;
        recent_seqs_.push_back(s);
        recent_set_.insert(s);
        while (static_cast<int>(recent_seqs_.size()) > opt_.throw_dedup_window) {
            auto old = recent_seqs_.front();
            recent_seqs_.pop_front();
            recent_set_.erase(old);
        }
    }

    bool Client::seen_seq(uint32_t s) const {
        std::scoped_lock lk(seq_mtx_);
        return recent_set_.count(s) > 0;
    }

    // ---- イベントディスパッチ ----
    void Client::poll_events() {
        std::queue<std::unique_ptr<Event>> q;
        { std::scoped_lock lk(event_mtx_); std::swap(q, event_q_); }
        while (!q.empty()) {
            try { dispatcher_.Dispatch(*q.front()); }
            catch (const std::exception& e) { DBG_ERROR(std::string("Event dispatch exception: ") + e.what()); }
            q.pop();
        }
    }

} // namespace hoip
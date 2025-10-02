#pragma once
#include <string>
#include <chrono>
#include <sstream>
#include <atomic>
#include <vector>
#include <queue>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <iostream>
#include <filesystem>

#define ASIO_STANDALONE
#include <asio.hpp>

#include "../Utilities/CharConvert.h"

#pragma warning(disable: 4996)

#undef ERROR // Windows系のマクロ衝突回避

namespace dbg {

    // ======== レベル ========
    enum class Level : int {
        Info = 0,
        Warn = 1,
        Error = 2,
        Debug = 3
    };

    // ======== 呼び出し元マクロ（行/ファイルを自動付与） ========
#define DBG_INFO(msg)  dbg::Logger::Log(dbg::MakeLog(dbg::Level::Info,  __FILE__, __LINE__, (msg)))
#define DBG_WARN(msg)  dbg::Logger::Log(dbg::MakeLog(dbg::Level::Warn,  __FILE__, __LINE__, (msg)))
#define DBG_ERROR(msg) dbg::Logger::Log(dbg::MakeLog(dbg::Level::Error, __FILE__, __LINE__, (msg)))
#define DBG_DEBUG(msg) dbg::Logger::Log(dbg::MakeLog(dbg::Level::Debug, __FILE__, __LINE__, (msg)))

// ======== メッセージ ========
    struct LogMsg {
        Level level{};
        std::string message;
        std::string file;
        int line = 0;
        std::chrono::system_clock::time_point tp{};

        // JSONエスケープ（ASCII制御文字にも対応）
        static std::string Escape(const std::string& s) {
            std::string out;
            out.reserve(s.size() + 16);
            for (unsigned char c : s) {
                switch (c) {
                case '\"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b";  break;
                case '\f': out += "\\f";  break;
                case '\n': out += "\\n";  break;
                case '\r': out += "\\r";  break;
                case '\t': out += "\\t";  break;
                default:
                    if (c < 0x20) {
                        char buf[7];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    }
                    else {
                        out += static_cast<char>(c);
                    }
                }
            }
            return out;
        }

        static std::string LevelStr(Level lv) {
            switch (lv) {
            case Level::Info:  return "INFO";
            case Level::Warn:  return "WARNING";
            case Level::Error: return "ERROR";
            case Level::Debug: return "DEBUG";
            }
            return "UNKNOWN";
        }

        // ISO8601（ローカル時刻）ミリ秒付き
        static std::string Iso8601(const std::chrono::system_clock::time_point& t) {
            using namespace std::chrono;
            auto z = time_point_cast<milliseconds>(t);
            auto secs = time_point_cast<seconds>(z);
            auto ms = duration_cast<milliseconds>(z - secs).count();

            std::time_t tt = system_clock::to_time_t(secs);
            std::tm tm{};
            // スレッドセーフ
#if defined(_WIN32)
            localtime_s(&tm, &tt);
#else
            localtime_r(&tt, &tm);
#endif
            char buf[64];
            std::snprintf(buf, sizeof(buf),
                "%04d-%02d-%02dT%02d:%02d:%02d.%03lld",
                tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                tm.tm_hour, tm.tm_min, tm.tm_sec,
                static_cast<long long>(ms)
            );
            return std::string(buf);
        }

        std::string Serialize(const std::string& project, const std::string& client_id = "") const {
            std::ostringstream ss;
            ss << "{"
                << "\"project\":\"" << Escape(project) << "\""
                << ",\"client\":\"" << Escape(client_id) << "\""
                << ",\"type\":" << static_cast<int>(level)
                << ",\"level\":\"" << LevelStr(level) << "\""
                << ",\"timestamp\":\"" << Iso8601(tp) << "\""
                << ",\"file\":\"" << Escape(file) << "\""
                << ",\"line\":" << line
                << ",\"message\":\"" << Escape(message) << "\""
                << "}";
            return ss.str();
        }
    };

    inline LogMsg MakeLog(Level lv, const char* file, int line, const std::string& msg) {
        LogMsg m;
        m.level = lv;
        m.message = msg;
        m.file = file ? file : "";
        m.line = line;
        m.tp = std::chrono::system_clock::now();
        return m;
    }

    // ======== パフォーマンス・テレメトリ ========
    struct PerfMsg {
        // 例： {"fps": 60, "cpu": 12.4, "mem": 48.9}
        int fps = 0;
        double cpu = 0.0;
        double mem = 0.0;
		std::wstring gpu = L"";
        std::chrono::system_clock::time_point tp{ std::chrono::system_clock::now() };

        std::string Serialize(const std::string& project, const std::string& client_id = "") const {
            std::ostringstream ss;
            ss << "{"
                << "\"project\":\"" << LogMsg::Escape(project) << "\""
                << ",\"client\":\"" << LogMsg::Escape(client_id) << "\""
                << ",\"timestamp\":\"" << LogMsg::Iso8601(tp) << "\""
                << ",\"fps\":" << fps
                << ",\"cpu\":" << cpu
                << ",\"mem\":" << mem
                << ",\"gpu\":\"" << LogMsg::Escape(ToString(gpu.c_str())) << "\""
                << "}";
            return ss.str();
        }
    };

    // ======== 送信ワーカー（TCP / 改行区切りJSON） ========
    class TcpSender {
    public:
        TcpSender() = default;

        void Start(const std::string& host, int port, size_t maxQueue = 10000,
            size_t batch = 32, int flushMs = 200) {
            Stop();
            host_ = host;
            port_ = port;
            maxQueue_ = maxQueue;
            batchSize_ = batch;
            flushIntervalMs_ = flushMs;
            stop_ = false;
            worker_ = std::thread([this] { this->Loop(); });
        }

        void Stop() {
            if (!worker_.joinable()) return;
            {
                std::lock_guard<std::mutex> lk(mtx_);
                stop_ = true;
                cv_.notify_all();
            }
            worker_.join();
        }

        // キューに投入（満杯なら古いものをドロップ）
        void Enqueue(std::string line) {
            std::lock_guard<std::mutex> lk(mtx_);
            if (queue_.size() >= maxQueue_) {
                // 古いものドロップ（“最新を優先”）
                queue_.pop();
            }
            queue_.push(std::move(line));
            cv_.notify_all();
        }

    private:
        void Loop() {
            while (true) {
                if (stop_) break;

                asio::io_context io;
                asio::ip::tcp::socket sock(io);

                // 接続試行（再接続ループ）
                std::error_code ec;
                try {
                    asio::ip::tcp::resolver resolver(io);
                    auto endpoints = resolver.resolve(host_, std::to_string(port_), ec);
                    if (ec) { SleepReconnect(); continue; }

                    asio::connect(sock, endpoints, ec);
                    if (ec) { SleepReconnect(); continue; }
                }
                catch (...) {
                    SleepReconnect();
                    continue;
                }

                // 接続中：バッチで吐く
                auto lastFlush = std::chrono::steady_clock::now();
                while (!stop_) {
                    std::vector<std::string> out;
                    out.reserve(batchSize_);

                    {
                        std::unique_lock<std::mutex> lk(mtx_);
                        cv_.wait_for(lk, std::chrono::milliseconds(flushIntervalMs_), [&] {
                            return stop_ || !queue_.empty();
                            });
                        if (stop_ && queue_.empty()) break;

                        while (!queue_.empty() && out.size() < batchSize_) {
                            out.push_back(std::move(queue_.front()));
                            queue_.pop();
                        }
                    }

                    if (out.empty()) {
                        // タイムアウトフラッシュ
                        auto now = std::chrono::steady_clock::now();
                        if (now - lastFlush > std::chrono::milliseconds(flushIntervalMs_)) {
                            lastFlush = now;
                        }
                        continue;
                    }

                    // まとめてwrite
                    try {
                        std::string blob;
                        blob.reserve(out.size() * 128);
                        for (auto& l : out) {
                            blob += l;
                            if (l.empty() || l.back() != '\n') blob += '\n';
                        }
                        asio::write(sock, asio::buffer(blob), ec);
                        if (ec) {
                            throw("[TcpSender] write failed: " + ec.message());
                            break;
                        }
                        if (ec) break; // 切断 → 再接続
                    }
                    catch (...) {
                        break;
                    }
                }
            }
        }

        void SleepReconnect() {
            std::this_thread::sleep_for(std::chrono::milliseconds(800));
        }

        // 状態
        std::string host_;
        int port_{ 0 };
        std::thread worker_;
        std::queue<std::string> queue_;
        std::mutex mtx_;
        std::condition_variable cv_;
        std::atomic<bool> stop_{ true };
        size_t maxQueue_{ 10000 };
        size_t batchSize_{ 32 };
        int flushIntervalMs_{ 200 };
    };

    // ======== ロガー本体 ========
    class Logger {
    public:
        static void Initialize(const std::string& logHost, int logPort,
            const std::string& perfHost, int perfPort,
            const std::string& projectName = "UnnamedProject",
            const std::string& clientId = "") {
            if (inited_) return;
            project_ = projectName;
            client_ = clientId;
            minLevel_ = Level::Debug;

            logSender_.Start(logHost, logPort);
            perfSender_.Start(perfHost, perfPort);

            inited_ = true;
            Log(MakeLog(Level::Info, __FILE__, __LINE__, "Logger Connected"));
        }

        static void Initialize(
            const std::string& projectName = "UnnamedProject",
            const std::string& clientId = "") {
            if (inited_) return;
            project_ = projectName;
            client_ = clientId;
            minLevel_ = Level::Debug;

            LaunchLogViewer();

            logSender_.Start("localhost", 5000);
            perfSender_.Start("localhost", 5001);

            inited_ = true;
            Log(MakeLog(Level::Info, __FILE__, __LINE__, "Logger Connected"));
        }

        static void Shutdown() {
            if (!inited_) return;
            Log(MakeLog(Level::Info, __FILE__, __LINE__, "Logger Disconnecting..."));
            // 少し待ってから停止（溜まった分を吐き切る猶予）
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            logSender_.Stop();
            perfSender_.Stop();
            inited_ = false;
        }

        static void SetProjectName(const std::string& name) { project_ = name; }
        static void SetClientId(const std::string& id) { client_ = id; }
        static void SetMinLevel(Level lv) { minLevel_ = lv; }

        static void Log(const LogMsg& m) {
            if (!inited_) return;
            if (static_cast<int>(m.level) < static_cast<int>(minLevel_)) return;
            logSender_.Enqueue(m.Serialize(project_, client_));
        }

        static void SendPerf(int fps, double cpuPercent, double memPercent, std::wstring gpu) {
            if (!inited_) return;
            PerfMsg p;
            p.fps = fps;
            p.cpu = cpuPercent;
            p.mem = memPercent;
			p.gpu = gpu;
            perfSender_.Enqueue(p.Serialize(project_, client_));
        }

    private:
        static inline std::atomic<bool> inited_{ false };
        static inline std::string project_;
        static inline std::string client_;
        static inline Level minLevel_{ Level::Info };
        static inline TcpSender logSender_;
        static inline TcpSender perfSender_;

        static void LaunchLogViewer() {
            // 既に起動しているかチェック
            HANDLE hMutex = OpenMutex(SYNCHRONIZE, FALSE, L"Global\\MiUnifiedLogViewerMutex1");
            if (hMutex) {
                CloseHandle(hMutex);
                return; // すでに起動中
            }

            auto logViewerPath = LOGVIEWER_PATH;

            if (!std::filesystem::exists(logViewerPath)) {
                return; // ロガーがなかった場合
            }


            STARTUPINFOW si = { sizeof(si) };
            PROCESS_INFORMATION pi{};
            if (CreateProcessW(logViewerPath, NULL, NULL, NULL, FALSE,
                DETACHED_PROCESS, NULL, NULL, &si, &pi))
            {
                CloseHandle(pi.hProcess);
                CloseHandle(pi.hThread);
            }
        }
    };

} // namespace dbg

#pragma once
#include <cstdint>
#include <array>
#include <chrono>
#include <cstring>
#include <vector>
#include <type_traits>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#endif

namespace hoip {

    // ã§í 
    constexpr uint16_t MAGIC = 0x484F; // "HO"

    enum class MsgType : uint8_t {
        HOIPDISCOVER = 0x01,
        IMHERE = 0x02,
        StartTracking = 0x03,
        HandData = 0x04,
        HOIPDECORATED = 0x05,
        HOIPCOMPLETE = 0x06,
        HOIPSHAKESTART = 0x10,
        HOIPSHAKING = 0x11,
        HOIPSHAKED = 0x12,
        HOIPDRUNK = 0x13,
    };

#pragma pack(push, 1)
    struct Header {
        uint16_t magic;      // 0x484F (BE)
        uint8_t  type;       // MsgType
        uint16_t length;     // Header+Body (BE)
        uint32_t timestamp;  // ms unix (BE)
        uint32_t seq;        // (BE)
    };
#pragma pack(pop)

    static_assert(sizeof(Header) == 13, "Header must be 13 bytes packed");

    // ----- Payloads (Little Endian, POD memcpy) -----

#pragma pack(push, 1)
    struct HandDataPayload {
        float   handCenterPos[3];   // x,y,z
        float   handRotation[3];    // pitch,yaw,roll
        float   fingerOpenness[5];  // thumb..pinky
        float   joints[21][3];      // [21][x,y,z]
        int32_t handRL;             // 0:left,1:right,9:unknown
    };
#pragma pack(pop)

#pragma pack(push, 1)
    struct ShakePayload {
        float speed[3];
        float accel[3];
        float direction[3]; // normalized
    };
#pragma pack(pop)

    template<class T>
    inline std::vector<uint8_t> to_bytes(const T& pod) {
        static_assert(std::is_trivially_copyable<T>::value, "POD only");
        std::vector<uint8_t> buf(sizeof(T));
        std::memcpy(buf.data(), &pod, sizeof(T));
        return buf;
    }

    inline uint32_t now_ms_unix() {
        using namespace std::chrono;
        auto ms = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
        return static_cast<uint32_t>(ms);
    }

    // Header+BodyÅiHeaderÇÕBEÇ≈äiî[ÅABodyÇÕÇªÇÃÇ‹Ç‹Åj
    inline std::vector<uint8_t> pack(MsgType t, uint32_t seq = 0) {
        uint16_t total = static_cast<uint16_t>(sizeof(Header));
        Header h{};
        h.magic = htons(MAGIC);
        h.type = static_cast<uint8_t>(t);
        h.length = htons(total);
        h.timestamp = htonl(now_ms_unix());
        h.seq = htonl(seq);

        std::vector<uint8_t> out(sizeof(Header));
        std::memcpy(out.data(), &h, sizeof(Header));
        return out;
    }

    template<class BodyPOD>
    inline std::vector<uint8_t> pack(MsgType t, const BodyPOD& body, uint32_t seq = 0) {
        uint16_t total = static_cast<uint16_t>(sizeof(Header) + sizeof(BodyPOD));
        Header h{};
        h.magic = htons(MAGIC);
        h.type = static_cast<uint8_t>(t);
        h.length = htons(total);
        h.timestamp = htonl(now_ms_unix());
        h.seq = htonl(seq);

        std::vector<uint8_t> out(sizeof(Header) + sizeof(BodyPOD));
        std::memcpy(out.data(), &h, sizeof(Header));
        std::memcpy(out.data() + sizeof(Header), &body, sizeof(BodyPOD));
        return out;
    }

    inline bool parse_header(const uint8_t* data, Header& out) {
        std::memcpy(&out, data, sizeof(Header));
        out.magic = ntohs(out.magic);
        out.length = ntohs(out.length);
        out.timestamp = ntohl(out.timestamp);
        out.seq = ntohl(out.seq);
        return out.magic == MAGIC;
    }

    inline bool validate_header(const Header& h, MsgType expect) {
        return h.magic == MAGIC
            && h.type == static_cast<uint8_t>(expect)
            && h.length >= sizeof(Header);
    }

} // namespace hoip

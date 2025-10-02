import socket
import struct
import time

# ==== HoIP プロトコル定義 ====
HO_MAGIC = 0x484F  # "HO"
MSG_DISCOVER = 0x01
MSG_IMHERE = 0x02
MSG_START_TRACKING = 0x03
MSG_HANDDATA = 0x04
MSG_HEARTBEAT = 0x05
MSG_COMPLETE = 0x06
MSG_SHAKESTART = 0x10
MSG_SHAKING = 0x11
MSG_SHAKED = 0x12
MSG_DRUNK = 0x13

def build_header(msg_type, body_len):
    timestamp_ms = int(time.time() * 1000) & 0xFFFFFFFF  # ここを修正！
    total_len = 9 + body_len
    return struct.pack("!H B H I", HO_MAGIC, msg_type, total_len, timestamp_ms)


def build_packet(msg_type, body=b""):
    return build_header(msg_type, len(body)) + body

def parse_packet(data):
    if len(data) < 9:
        return None, None, None, None
    magic, msg_type, length, timestamp = struct.unpack("!H B H I", data[:9])
    return magic, msg_type, length, timestamp

def msg_type_to_name(msg_type):
    mapping = {
        MSG_DISCOVER: "HOIPDISCOVER",
        MSG_IMHERE: "IMHERE",
        MSG_START_TRACKING: "StartTracking",
        MSG_HANDDATA: "HandData",
        MSG_HEARTBEAT: "HOIPDECORATED",
        MSG_COMPLETE: "HOIPCOMPLETE",
        MSG_SHAKESTART: "HOIPSHAKESTART",
        MSG_SHAKING: "HOIPSHAKING",
        MSG_SHAKED: "HOIPSHAKED",
        MSG_DRUNK: "HOIPDRUNK"
    }
    return mapping.get(msg_type, f"Unknown({msg_type})")


def udp_client():
    SERVER_IP = input("接続するサーバーIP (例: 127.0.0.1): ").strip()
    SERVER_PORT = int(input("接続するポート (例: 30000): ").strip())

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.settimeout(1.0)  # 1秒で受信タイムアウト

    print("\n=== HoIP簡易クライアント ===")
    print("1) discover → IMHERE応答確認")
    print("2) start_tracking")
    print("3) send heartbeat")
    print("4) 投擲検出要求 (shake_start)")
    print("5) 投擲完了応答 (drunk)")
    print("6) 任意のmsg_type送信")
    print("q) 終了\n")

    while True:
        cmd = input("送信コマンド番号 >> ").strip().lower()
        if cmd == "q":
            print("終了します")
            break

        if cmd == "1":
            pkt = build_packet(MSG_DISCOVER)
        elif cmd == "2":
            pkt = build_packet(MSG_START_TRACKING)
        elif cmd == "3":
            pkt = build_packet(MSG_HEARTBEAT)
        elif cmd == "4":
            pkt = build_packet(MSG_SHAKESTART)
        elif cmd == "5":
            pkt = build_packet(MSG_DRUNK)
        elif cmd == "6":
            custom_type = int(input("msg_type番号を入力: "))
            pkt = build_packet(custom_type)
        else:
            print("無効なコマンド")
            continue

        sock.sendto(pkt, (SERVER_IP, SERVER_PORT))
        print(f"送信 → {SERVER_IP}:{SERVER_PORT} ({msg_type_to_name(pkt[2])})")

        # サーバー応答を待つ (1秒)
        try:
            data, addr = sock.recvfrom(4096)
            magic, msg_type, length, ts = parse_packet(data)
            if magic == HO_MAGIC:
                print(f"受信 ← {addr} [{msg_type_to_name(msg_type)}] len={length} ts={ts}")
                if msg_type == MSG_HANDDATA:
                    print("   (HandDataパケット)")
                elif msg_type == MSG_SHAKED:
                    speed, accel, direction = struct.unpack("!3f3f3f", data[9:9+36])
                    print(f"   speed={speed} accel={accel} dir={direction}")
            else:
                print("不明なデータ:", data)

        except socket.timeout:
            print("応答なし (タイムアウト)")

if __name__ == "__main__":
    udp_client()

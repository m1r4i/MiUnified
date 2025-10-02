import asyncio
import struct
import random
import time
import cv2
import mediapipe as mp
import numpy as np
from collections import deque

########################################################
# === HoIP プロトコル定義 ===
########################################################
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

SERVER_PORT = random.randint(30000, 30100)
clients = set()
last_heartbeat = {}

def build_header(msg_type, body_len):
    timestamp_ms = int(time.time() * 1000) & 0xFFFFFFFF  # ここを修正！
    total_len = 9 + body_len
    return struct.pack("!H B H I", HO_MAGIC, msg_type, total_len, timestamp_ms)


def build_imhere_response():
    # サーバー応答 (使用ポート通知)
    body = struct.pack("!H", SERVER_PORT)
    return build_header(MSG_IMHERE, len(body)) + body

def build_handdata_packet(hand_center, rotation, finger_open, joints, hand_rl=1):
    body = struct.pack("!3f3f5f", *hand_center, *rotation, *finger_open)
    for j in joints:
        body += struct.pack("!3f", *j)
    body += struct.pack("!i", hand_rl)
    return build_header(MSG_HANDDATA, len(body)) + body

def build_shaking_response():
    return build_header(MSG_SHAKING, 0)

def build_shaked_packet(speed, accel, direction):
    body = struct.pack("!3f3f3f", *speed, *accel, *direction)
    return build_header(MSG_SHAKED, len(body)) + body


########################################################
# === UDPサーバー ===
########################################################
class HoIPServer(asyncio.DatagramProtocol):
    def __init__(self):
        super().__init__()
        self.transport = None

    def connection_made(self, transport):
        self.transport = transport
        print(f"HoIPサーバー起動: ポート {SERVER_PORT}")

    def datagram_received(self, data, addr):
        if len(data) < 9:
            return

        magic, msg_type, length, timestamp = struct.unpack("!H B H I", data[:9])
        if magic != HO_MAGIC:
            return

        # 新規クライアント登録
        if addr not in clients:
            clients.add(addr)
            print(f"新規クライアント登録: {addr}")
        last_heartbeat[addr] = time.time()

        if msg_type == MSG_DISCOVER:
            print(f"[UDP] DISCOVER from {addr}")
            self.transport.sendto(build_imhere_response(), addr)

        elif msg_type == MSG_START_TRACKING:
            print(f"[UDP] StartTracking from {addr}")

        elif msg_type == MSG_HEARTBEAT:
            print(f"[UDP] Heartbeat from {addr}")

        elif msg_type == MSG_SHAKESTART:
            print(f"[UDP] 投擲検出要求 from {addr}")
            self.transport.sendto(build_shaking_response(), addr)

        elif msg_type == MSG_DRUNK:
            print(f"[UDP] 投擲検出完了応答 from {addr}")

    def send_to_all(self, packet):
        if not self.transport:
            return
        for c in list(clients):
            # タイムアウト判定(10秒以上未更新なら削除)
            if time.time() - last_heartbeat.get(c, 0) > 10:
                print(f"[UDP] クライアントタイムアウト: {c}")
                clients.discard(c)
                continue
            self.transport.sendto(packet, c)

udp_protocol: HoIPServer = None  # グローバル参照用

########################################################
# === Mediapipe Hand Tracking (既存) ===
########################################################
CONFIG_AVE_DISTANCE_DETERMINE_OPENED = 0.1
MAX_RECORDING_TIME = 3.0
ACC_THRESHOLD_FOR_THROW = 0.02

mp_hands = mp.solutions.hands
hands = mp_hands.Hands(static_image_mode=False,
                       max_num_hands=1,
                       min_detection_confidence=0.7,
                       min_tracking_confidence=0.5)
mp_draw = mp.solutions.drawing_utils

positions = []
timestamps = []
recording = False
position_buffer = deque(maxlen=5)

last_max_acceleration = 0
last_angle = 0
last_max_velocity = 0
trajectory_angle = 0

rec_start_time = 0

def smooth_position(current_pos, buffer):
    buffer.append(current_pos)
    if len(buffer) > 1:
        return np.mean(buffer, axis=0)
    return current_pos

def is_hand_open(landmarks):
    thumb_tip = landmarks[mp_hands.HandLandmark.THUMB_TIP]
    index_tip = landmarks[mp_hands.HandLandmark.INDEX_FINGER_TIP]
    middle_tip = landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_TIP]

    index_dist = np.linalg.norm([index_tip.x - thumb_tip.x, index_tip.y - thumb_tip.y])
    middle_dist = np.linalg.norm([middle_tip.x - thumb_tip.x, middle_tip.y - thumb_tip.y])
    avg_distance = (index_dist + middle_dist) / 2.0
    return avg_distance > CONFIG_AVE_DISTANCE_DETERMINE_OPENED

def calculate_velocity(positions, timestamps):
    if len(positions) < 2: return []
    velocities = []
    for i in range(1, len(positions)):
        dx = np.array(positions[i]) - np.array(positions[i - 1])
        dt = timestamps[i] - timestamps[i - 1]
        if dt > 0:
            velocities.append(dx / dt)
    return velocities

def calculate_acceleration(velocities, timestamps):
    if len(velocities) < 2: return []
    accelerations = []
    for i in range(1, len(velocities)):
        dv = velocities[i] - velocities[i - 1]
        dt = timestamps[i + 1] - timestamps[i]
        if dt > 0:
            accelerations.append(dv / dt)
    return accelerations

def calculate_trajectory_angle(positions):
    if len(positions) < 2: return 0
    v = np.array(positions[-1]) - np.array(positions[0])
    return np.degrees(np.arctan2(v[1], v[0])) if np.linalg.norm(v) > 0 else 0


########################################################
# === OpenCV + UDP送信ループ ===
########################################################
async def camera_loop():
    global recording, positions, timestamps, rec_start_time
    global last_max_velocity, last_max_acceleration, trajectory_angle

    cap = cv2.VideoCapture(0)
    if not cap.isOpened():
        print("カメラを開けませんでした")
        return

    while True:
        ret, frame = cap.read()
        if not ret:
            break
        frame = cv2.flip(frame, 1)
        rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        results = hands.process(rgb)

        if results.multi_hand_landmarks:
            for hand_landmarks in results.multi_hand_landmarks:
                mp_draw.draw_landmarks(frame, hand_landmarks, mp_hands.HAND_CONNECTIONS)
                wrist = hand_landmarks.landmark[mp_hands.HandLandmark.WRIST]
                smoothed = smooth_position([wrist.x, wrist.y], position_buffer)
                now = time.time()

                open_state = is_hand_open(hand_landmarks.landmark)
                if recording and (now - rec_start_time > MAX_RECORDING_TIME):
                    print("タイムアウト: データ破棄")
                    recording = False
                    positions.clear()
                    timestamps.clear()

                if not open_state:
                    if not recording:
                        positions = []
                        timestamps = []
                        recording = True
                        rec_start_time = now
                        print("記録開始")

                    positions.append(smoothed)
                    timestamps.append(now)

                elif open_state and recording:
                    # 記録終了・解析
                    velocities = calculate_velocity(positions, timestamps)
                    accels = calculate_acceleration(velocities, timestamps)

                    vel_mag = [np.linalg.norm(v) for v in velocities]
                    acc_mag = [np.linalg.norm(a) for a in accels]

                    last_max_velocity = max(vel_mag) if vel_mag else 0
                    last_max_acceleration = max(acc_mag) if acc_mag else 0
                    trajectory_angle = calculate_trajectory_angle(positions)

                    if last_max_acceleration > ACC_THRESHOLD_FOR_THROW:
                        print("=== 有効な投げ動作検出 ===")
                        # UDPでHOIPSHAKED送信
                        if udp_protocol:
                            dir_vec = [
                                np.cos(np.radians(trajectory_angle)),
                                np.sin(np.radians(trajectory_angle)),
                                0
                            ]
                            packet = build_shaked_packet(
                                [last_max_velocity, 0, 0],
                                [last_max_acceleration, 0, 0],
                                dir_vec
                            )
                            udp_protocol.send_to_all(packet)
                    else:
                        print("ノイズ動作 - 無効")

                    recording = False

                # HandDataを定期送信 (単純にWRISTのみ)
                if udp_protocol:
                    # 回転・指開閉度は仮値
                    hand_center = [wrist.x, wrist.y, 0.0]
                    rotation = [0.0, 0.0, trajectory_angle]
                    finger_open = [1,1,1,1,1]
                    joints = [[0,0,0]]*21
                    packet = build_handdata_packet(hand_center, rotation, finger_open, joints, hand_rl=1)
                    udp_protocol.send_to_all(packet)

        cv2.imshow("Dart Throw + HoIP", frame)
        if cv2.waitKey(1) & 0xFF == 27:
            break

        await asyncio.sleep(0.01)

    cap.release()
    cv2.destroyAllWindows()


########################################################
# === メイン (UDP + カメラ並列実行) ===
########################################################
async def main():
    global udp_protocol

    loop = asyncio.get_running_loop()
    transport, udp_protocol = await loop.create_datagram_endpoint(
        lambda: HoIPServer(),
        local_addr=("0.0.0.0", SERVER_PORT)
    )

    # カメラ + UDP同時実行
    await camera_loop()

    transport.close()


if __name__ == "__main__":
    asyncio.run(main())

import cv2
import mediapipe as mp
import numpy as np
import time
from collections import deque
import socket
import struct
import threading
import json
import random

# ===== HoIP 定数 =====
MAGIC = 0x484F

HOIPDISCOVER   = 0x01
IMHERE         = 0x02
STARTTRACKING  = 0x03
HANDDATA       = 0x04
HOIPDECORATED  = 0x05
HOIPCOMPLETE   = 0x06
HOIPSHAKESTART = 0x10
HOIPSHAKING    = 0x11
HOIPSHAKED     = 0x12
HOIPDRUNK      = 0x13

DISCOVER_PORT = 20000
DATA_PORT     = 30000  # サーバのデータ通信用ポート（固定）

HEARTBEAT_TIMEOUT = 5.0  # ハートビートタイムアウト時間

# ===== ユーティリティ =====
def pack_header(msg_type, payload=b"", seq=0):
    ts = int(time.time() * 1000) & 0xFFFFFFFF
    length = (13 + len(payload)) & 0xFFFF
    seq = seq & 0xFFFFFFFF
    return struct.pack("!H B H I I", MAGIC, msg_type & 0xFF, length, ts, seq) + payload

# HandDataPayload (LE)
# float*74 + int32 = 75 * 4 = 300 bytes
def pack_handdata_payload(d):
    # d: dict with keys (HandCenterPos[3], HandRotation[3], FingerOpenness[5],
    #                    Joints[21][3], HandRL:int)
    hc = d["HandCenterPos"]          # 3
    rot = d["HandRotation"]          # 3
    opn = d["FingerOpenness"]        # 5
    jts = sum(d["Joints"], [])       # 63 (=21*3)
    handrl = int(d["HandRL"])
    floats = hc + rot + opn + jts
    assert len(floats) == 3+3+5+63
    payload = struct.pack("<" + "f"*len(floats) + "i", *floats, handrl)
    return payload

def pack_shake_payload(ev):
    # ev: dict {Speed[3], Accel[3], Direction[3]}
    vals = ev["Speed"] + ev["Accel"] + ev["Direction"]
    return struct.pack("<" + "f"*len(vals), *vals)

# ===== サーバ =====
class HoIPServer:
    def __init__(self):
        # Discover
        self.discover_socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.discover_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.discover_socket.bind(("", DISCOVER_PORT))

        # Data (固定ポートで1回だけ bind)
        self.data_socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.data_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.data_socket.bind(("", DATA_PORT))

        self.client_addr = None  # (ip, port)
        self.seq = 0
        self.tracking = False
        self.last_heartbeat = 0

        self._sender_thread = None
        self._sender_stop = threading.Event()
        self._latest_hand_data = None
        self._latest_lock = threading.Lock()

        self._ack_waiters = {}
        self._ack_lock = threading.Lock()

        # ハートビート監視用
        self._heartbeat_thread = None
        self._heartbeat_stop = threading.Event()

        threading.Thread(target=self._listen_discover, daemon=True).start()
        threading.Thread(target=self._listen_data, daemon=True).start()

    # ---- Discover ----
    def _listen_discover(self):
        print(f"[Server] Listening for discover on UDP:{DISCOVER_PORT}")
        while True:
            data, addr = self.discover_socket.recvfrom(1024)
            try:
                magic, msg_type, length, ts, seq = struct.unpack("!H B H I I", data[:13])
            except Exception:
                continue
            if magic != MAGIC:
                continue
            if msg_type == HOIPDISCOVER:
                print(f"[Server] Client discovered from {addr}, reply IMHERE:{DATA_PORT}")
                # Body = 2byte の server_port (BE)
                body = struct.pack("!H", DATA_PORT)
                self.discover_socket.sendto(pack_header(IMHERE, body), addr)

    # ---- Data ----
    def _listen_data(self):
        while True:
            data, addr = self.data_socket.recvfrom(4096)
            try:
                magic, msg_type, length, ts, seq = struct.unpack("!H B H I I", data[:13])
            except Exception:
                continue
            if magic != MAGIC:
                continue

            if msg_type == STARTTRACKING:
                payload_port = None
                if len(data) >= 15:
                    try:
                        payload_port = struct.unpack("!H", data[13:15])[0]
                    except Exception as e:
                        print("[Server] payload-port parse err:", e)

                src_port = addr[1]
                chosen = payload_port if payload_port else src_port
                new_client_addr = (addr[0], chosen)
                
                # 新規接続 or 再接続
                is_reconnect = (self.client_addr is not None and 
                              self.client_addr != new_client_addr and 
                              self.tracking)
                
                if is_reconnect:
                    print(f"[Server] Client reconnecting: {self.client_addr} -> {new_client_addr}")
                    # 既存セッションをクリーンアップ
                    self._cleanup_session()
                else:
                    print(f"[Server] StartTracking src={addr} payload-port={payload_port} -> use {new_client_addr}")
                
                self.client_addr = new_client_addr
                self.tracking = True
                self.last_heartbeat = time.time()
                self._start_sender()
                self._start_heartbeat_monitor()

            elif msg_type == HOIPDECORATED:
                # ハートビート受信
                if addr[0] == self.client_addr[0] if self.client_addr else False:
                    self.last_heartbeat = time.time()

            elif msg_type == HOIPCOMPLETE:
                print("[Server] Session complete from client")
                self._cleanup_session()

            elif msg_type == HOIPDRUNK:
                with self._ack_lock:
                    evt = self._ack_waiters.get(seq)
                if evt:
                    evt.set()
                print(f"[Server] ACK received for seq={seq}")

    # ---- セッションクリーンアップ ----
    def _cleanup_session(self):
        """現在のセッションをクリーンアップ"""
        print("[Server] Cleaning up session")
        self.tracking = False
        self._stop_sender()
        self._stop_heartbeat_monitor()
        
        # ACK待ちをクリア
        with self._ack_lock:
            for evt in self._ack_waiters.values():
                evt.set()
            self._ack_waiters.clear()

    # ---- ハートビート監視 ----
    def _start_heartbeat_monitor(self):
        """ハートビート監視スレッドを開始"""
        if self._heartbeat_thread and self._heartbeat_thread.is_alive():
            return
        self._heartbeat_stop.clear()
        self._heartbeat_thread = threading.Thread(target=self._monitor_heartbeat, daemon=True)
        self._heartbeat_thread.start()

    def _stop_heartbeat_monitor(self):
        """ハートビート監視スレッドを停止"""
        self._heartbeat_stop.set()

    def _monitor_heartbeat(self):
        """ハートビートタイムアウトを監視"""
        while not self._heartbeat_stop.is_set():
            time.sleep(1.0)
            if self.tracking:
                elapsed = time.time() - self.last_heartbeat
                if elapsed > HEARTBEAT_TIMEOUT:
                    print(f"[Server] Heartbeat timeout ({elapsed:.1f}s > {HEARTBEAT_TIMEOUT}s)")
                    print("[Server] Client disconnected, waiting for reconnection...")
                    self._cleanup_session()

    # ---- HandData送信 ----
    def _start_sender(self):
        if self._sender_thread and self._sender_thread.is_alive():
            return
        self._sender_stop.clear()
        self._sender_thread = threading.Thread(target=self._send_handdata_loop, daemon=True)
        self._sender_thread.start()

    def _stop_sender(self):
        self._sender_stop.set()

    def update_hand_data(self, hand_data: dict):
        with self._latest_lock:
            self._latest_hand_data = hand_data

    def _send_handdata_loop(self):
        tick = 1.0 / 20.0
        consecutive_errors = 0
        max_errors = 5
        
        while not self._sender_stop.is_set():
            if self.tracking and self.client_addr:
                with self._latest_lock:
                    payload_dict = self._latest_hand_data
                    
                if payload_dict is not None:
                    self.seq += 1
                    body = pack_handdata_payload(payload_dict)
                    pkt  = pack_header(HANDDATA, body, self.seq)
                    try:
                        self.data_socket.sendto(pkt, self.client_addr)
                        consecutive_errors = 0  # 成功したらカウンタリセット
                    except Exception as e:
                        consecutive_errors += 1
                        print(f"[Server] send HANDDATA error ({consecutive_errors}/{max_errors}): {e}")
                        
                        # 連続エラーが続いたら切断扱い
                        if consecutive_errors >= max_errors:
                            print("[Server] Too many send errors, assuming client disconnected")
                            self._cleanup_session()
                            break
            time.sleep(tick)

    # ---- 投擲イベント送信（ACK必須） ----
    def send_throw_event(self, event_dict: dict):
        if not self.client_addr or not self.tracking:
            print("[Server] No active client to send throw event.")
            return

        self.seq += 1
        seq_local = self.seq
        body = pack_shake_payload(event_dict)
        packet = pack_header(HOIPSHAKED, body, seq_local)

        ack_evt = threading.Event()
        with self._ack_lock:
            self._ack_waiters[seq_local] = ack_evt

        def resend():
            deadline = time.time() + 1.0
            retries = 0
            max_retries = 10
            
            while not ack_evt.is_set() and time.time() < deadline and retries < max_retries:
                try:
                    self.data_socket.sendto(packet, self.client_addr)
                    retries += 1
                except Exception as e:
                    print(f"[Server] send HOIPSHAKED error: {e}")
                    # 送信エラーが続く場合は切断と判断
                    if retries >= 3:
                        print("[Server] Send errors suggest client disconnected")
                        break
                ack_evt.wait(0.1)

            with self._ack_lock:
                self._ack_waiters.pop(seq_local, None)
                
            if not ack_evt.is_set():
                print(f"[Server] HOIPSHAKED seq={seq_local} timed out (no ACK)")

        threading.Thread(target=resend, daemon=True).start()


# ====== 可搬な平滑化（scipy があれば使う） ======
try:
    from scipy.signal import savgol_filter
    _HAS_SG = True
except Exception:
    _HAS_SG = False

# ====== パラメータ ======
CONFIG_AVE_DISTANCE_DETERMINE_OPENED = 0.2  # 2D距離/画像正規化の閾値
MAX_RECORDING_TIME = 2.0                    # 記録のタイムアウト秒数
ACC_THRESHOLD_FOR_THROW = 0.002              # 投げとみなす加速度の最低しきい値（正規化空間）
VEL_THRESHOLD_FOR_THROW = 0.03              # 最低速度しきい値
DIST_THRESHOLD_FOR_THROW = 0.05             # 記録中の移動距離の下限
COOLDOWN_TIME = 0.6                         # 検出後クールダウン [s]

POS_BUFFER = 5                              # Savitzky–Golay窓（奇数）
POS_POLY = 2                                # Savitzky–Golay次数

# ====== MediaPipe ======
mp_hands = mp.solutions.hands
hands = mp_hands.Hands(
    static_image_mode=False,
    max_num_hands=1,
    min_detection_confidence=0.7,
    min_tracking_confidence=0.5
)
mp_draw = mp.solutions.drawing_utils

# ====== 状態管理 ======
class State:
    IDLE = 0
    PREPARING = 1
    RELEASE_CHECK = 2
    COOLDOWN = 3

state = State.IDLE
last_state_change = 0.0

# ====== バッファ ======
positions = []     # [[x,y,z], ...]
timestamps = []    # [t, ...]
position_buffer = deque(maxlen=5)

# ====== 可視化用 ======
last_max_acceleration = 0.0
last_max_velocity = 0.0
last_angle_simple = 0.0  # 既存の簡易角度
last_traj_angle = 0.0

# ====== 直近の解析結果 ======
last_hand_rotation = np.array([0.0, 0.0, 0.0])  # pitch, yaw, roll (deg, left-handed)
last_finger_open = np.zeros(5)
last_hand_rl = 9  # 0: left, 1: right, 9: unknown

# ====== ユーティリティ ======
def now():
    return time.time()

def remove_outliers(values, m=2.0):
    if isinstance(values, list):
        values = np.array(values)
    if len(values) < 3:
        return values
    median = np.median(values)
    diff = np.abs(values - median)
    mad = np.median(diff)
    if mad == 0:
        return values
    mz = 0.6745 * diff / mad
    return values[mz < m]

def smooth_position(current_pos, buffer):
    buffer.append(current_pos)
    if len(buffer) > 1:
        return np.mean(buffer, axis=0)
    return current_pos

def is_hand_open(landmarks):
    # 距離のスケールを手の大きさで正規化（WRIST–MIDDLE_MCPを基準）
    thumb_tip = landmarks[mp_hands.HandLandmark.THUMB_TIP]
    index_tip = landmarks[mp_hands.HandLandmark.INDEX_FINGER_TIP]
    middle_tip = landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_TIP]
    wrist = landmarks[mp_hands.HandLandmark.WRIST]
    middle_mcp = landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_MCP]

    base = np.linalg.norm(np.array([middle_mcp.x - wrist.x, middle_mcp.y - wrist.y])) + 1e-6

    index_dist = np.linalg.norm(
        np.array([index_tip.x - thumb_tip.x, index_tip.y - thumb_tip.y])
    ) / base
    middle_dist = np.linalg.norm(
        np.array([middle_tip.x - thumb_tip.x, middle_tip.y - thumb_tip.y])
    ) / base

    avg_distance = (index_dist + middle_dist) / 2.0
    return avg_distance > CONFIG_AVE_DISTANCE_DETERMINE_OPENED

def calc_velocity_accel_sg(pos_list, ts_list):
    """Savitzky–Golay で位置→速度→加速度を算出。scipy無ければ移動平均+gradient。"""
    if len(pos_list) < 3:
        return None, None

    arr = np.array(pos_list)  # (N,3)
    t = np.array(ts_list)
    dt = np.mean(np.diff(t)) if len(t) > 1 else 0.01

    if _HAS_SG and len(arr) >= POS_BUFFER and POS_BUFFER % 2 == 1:
        smoothed = savgol_filter(arr, POS_BUFFER, POS_POLY, axis=0)
        vel = np.gradient(smoothed, dt, axis=0)
        acc = np.gradient(vel, dt, axis=0)
    else:
        # フォールバック：移動平均（小窓）→ gradient
        win = min(5, len(arr))
        if win >= 3:
            kernel = np.ones((win, 1)) / win
            pad = (win // 2)
            pad_arr = np.pad(arr, ((pad, pad), (0, 0)), mode='edge')
            smoothed = np.apply_along_axis(
                lambda m: np.convolve(m, kernel.ravel(), mode='valid'), axis=0, arr=pad_arr
            )
        else:
            smoothed = arr
        vel = np.gradient(smoothed, dt, axis=0)
        acc = np.gradient(vel, dt, axis=0)
    return vel, acc

def calculate_projection_angle(positions_2d):
    if len(positions_2d) < 2:
        return 0.0
    start_pos = np.array(positions_2d[0])
    second_pos = np.array(positions_2d[1])
    v = second_pos - start_pos
    n = np.linalg.norm(v)
    if n > 0:
        return np.degrees(np.arctan2(v[1], v[0]))
    return 0.0

def calculate_trajectory_angle(positions_2d):
    if len(positions_2d) < 2:
        return 0.0
    start_pos = np.array(positions_2d[0])
    end_pos = np.array(positions_2d[-1])
    v = end_pos - start_pos
    n = np.linalg.norm(v)
    if n > 0:
        return np.degrees(np.arctan2(v[1], v[0]))
    return 0.0

def calculate_hand_angle_simple(hand_landmarks):
    try:
        wrist = hand_landmarks[mp_hands.HandLandmark.WRIST]
        index_tip = hand_landmarks[mp_hands.HandLandmark.INDEX_FINGER_TIP]
        thumb_tip = hand_landmarks[mp_hands.HandLandmark.THUMB_TIP]
        v1 = np.array([index_tip.x - wrist.x, index_tip.y - wrist.y])
        v2 = np.array([thumb_tip.x - wrist.x, thumb_tip.y - wrist.y])
        n1, n2 = np.linalg.norm(v1), np.linalg.norm(v2)
        if n1 > 0 and n2 > 0:
            cosang = np.clip(np.dot(v1, v2) / (n1 * n2), -1.0, 1.0)
            return np.degrees(np.arccos(cosang))
        return 0.0
    except:
        return 0.0

def calculate_hand_rotation(landmarks, use_left_handed=True):
    """
    HandRotation(pitch,yaw,roll) 左手座標系で返す（deg）
    pitch: x軸回転, yaw: y軸回転, roll: z軸回転
    """
    # 必要ランドマーク
    wrist = np.array([landmarks[mp_hands.HandLandmark.WRIST].x,
                      landmarks[mp_hands.HandLandmark.WRIST].y,
                      landmarks[mp_hands.HandLandmark.WRIST].z])
    index_mcp = np.array([landmarks[mp_hands.HandLandmark.INDEX_FINGER_MCP].x,
                          landmarks[mp_hands.HandLandmark.INDEX_FINGER_MCP].y,
                          landmarks[mp_hands.HandLandmark.INDEX_FINGER_MCP].z])
    pinky_mcp = np.array([landmarks[mp_hands.HandLandmark.PINKY_MCP].x,
                          landmarks[mp_hands.HandLandmark.PINKY_MCP].y,
                          landmarks[mp_hands.HandLandmark.PINKY_MCP].z])
    middle_tip = np.array([landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_TIP].x,
                           landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_TIP].y,
                           landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_TIP].z])

    # 手の法線（掌方向）
    v1 = index_mcp - wrist
    v2 = pinky_mcp - wrist
    hand_normal = np.cross(v1, v2)
    n = np.linalg.norm(hand_normal)
    hand_normal = hand_normal / (n if n > 0 else 1.0)

    # 前方（中指方向）
    hand_forward = middle_tip - wrist
    n = np.linalg.norm(hand_forward)
    hand_forward = hand_forward / (n if n > 0 else 1.0)

    # 右方向
    hand_right = np.cross(hand_forward, hand_normal)
    n = np.linalg.norm(hand_right)
    hand_right = hand_right / (n if n > 0 else 1.0)

    if use_left_handed:
        hand_right = -hand_right  # 左手系化

    # 直交補正
    hand_normal = np.cross(hand_right, hand_forward)

    # 回転行列（列が各軸）
    R = np.column_stack((hand_right, hand_forward, hand_normal))

    # 行列→オイラー角（左手系前提の簡易分解）
    yaw = np.arctan2(R[2, 0], R[0, 0])
    pitch = np.arctan2(-R[1, 0], np.sqrt(R[1, 1] ** 2 + R[1, 2] ** 2))
    roll = np.arctan2(R[1, 2], R[1, 1])

    return np.degrees([pitch, yaw, roll])

def finger_openness_all(landmarks):
    """
    親指〜小指の開閉度を 0..1 に正規化して返す（基部-先端の距離/手スケール）。
    """
    wrist = landmarks[mp_hands.HandLandmark.WRIST]
    middle_mcp = landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_MCP]
    scale = np.linalg.norm(np.array([middle_mcp.x - wrist.x, middle_mcp.y - wrist.y])) + 1e-6

    def norm_dist(a, b):
        return np.linalg.norm(np.array([a.x - b.x, a.y - b.y])) / scale

    fingers = [
        (mp_hands.HandLandmark.THUMB_CMC, mp_hands.HandLandmark.THUMB_TIP),
        (mp_hands.HandLandmark.INDEX_FINGER_MCP, mp_hands.HandLandmark.INDEX_FINGER_TIP),
        (mp_hands.HandLandmark.MIDDLE_FINGER_MCP, mp_hands.HandLandmark.MIDDLE_FINGER_TIP),
        (mp_hands.HandLandmark.RING_FINGER_MCP, mp_hands.HandLandmark.RING_FINGER_TIP),
        (mp_hands.HandLandmark.PINKY_MCP, mp_hands.HandLandmark.PINKY_TIP),
    ]
    vals = []
    for root, tip in fingers:
        vals.append(np.clip(norm_dist(landmarks[root], landmarks[tip]), 0.0, 1.0))
    return np.array(vals)

def hand_center(landmarks):
    """手の中心（WRIST と MIDDLE_MCP の中点）を3Dで返す"""
    w = landmarks[mp_hands.HandLandmark.WRIST]
    m = landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_MCP]
    return np.array([(w.x + m.x) * 0.5, (w.y + m.y) * 0.5, (w.z + m.z) * 0.5])

def handedness_to_flag(results):
    """0=左,1=右,9=不明"""
    try:
        if results.multi_handedness:
            label = results.multi_handedness[0].classification[0].label
            return 0 if label.lower().startswith('left') else 1
    except Exception:
        pass
    return 9

# ====== 描画 ======
def draw_analysis_info(image, state):
    cv2.putText(image, f'State    : {["IDLE","PREP","REL","COOL"][state]}', (30, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 0, 255), 2)

def draw_recording_status(image, active):
    if active:
        cv2.circle(image, (image.shape[1] - 30, 30), 15, (0, 0, 255), -1)
        cv2.putText(image, 'REC', (image.shape[1] - 60, 80),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 0, 255), 2)

def draw_connection_status(image, server):
    """接続状態を表示"""
    status_color = (0, 255, 0) if server.tracking else (128, 128, 128)
    status_text = "Connected" if server.tracking else "Waiting..."
    cv2.putText(image, f'Client: {status_text}', (30, 60), 
                cv2.FONT_HERSHEY_SIMPLEX, 0.6, status_color, 2)

# ===== 起動 =====
if __name__ == "__main__":
    # ====== メイン ======
    cap = cv2.VideoCapture(0)
    if not cap.isOpened():
        print("カメラを開けませんでした")
        exit()

    print("ダーツ投げ動作検出開始（改良版・左手座標系・再接続対応）")
    print("ESCキーで終了")

    rec_start_time = 0.0
    cooldown_until = 0.0

    server = HoIPServer()
    print("[Server] Running with reconnection support...")

    while True:
        ret, frame = cap.read()
        if not ret:
            break

        frame = cv2.flip(frame, 1)
        image_rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        results = hands.process(image_rgb)
        image = cv2.cvtColor(image_rgb, cv2.COLOR_RGB2BGR)

        # HandRL（右/左）
        last_hand_rl = handedness_to_flag(results)

        if results.multi_hand_landmarks:
            hand_landmarks = results.multi_hand_landmarks[0].landmark
            mp_draw.draw_landmarks(image, results.multi_hand_landmarks[0], mp_hands.HAND_CONNECTIONS)

            # 現在位置（3D, 手首を使う）
            wrist = hand_landmarks[mp_hands.HandLandmark.WRIST]
            current_position = np.array([wrist.x, wrist.y, wrist.z], dtype=np.float32)
            smoothed_position = smooth_position(current_position, position_buffer)
            
            # HandDataを作成し送信
            # HandRotation / FingerOpenness / HandCenter（送信用）
            last_hand_rotation = calculate_hand_rotation(hand_landmarks, use_left_handed=True)
            last_finger_open = finger_openness_all(hand_landmarks)
            center = hand_center(hand_landmarks)

            hand_data = {
                "HandCenterPos": center.tolist(),
                "HandRotation": last_hand_rotation.tolist(),  # 左手座標系
                "FingerOpenness": last_finger_open.tolist(),
                "Joints": [[lm.x, lm.y, lm.z] for lm in hand_landmarks],
                "HandRL": int(last_hand_rl),
            }

            server.update_hand_data(hand_data)

            # 状態判定用
            is_open = is_hand_open(hand_landmarks)
            tnow = now()

            # クールダウン処理
            if state == State.COOLDOWN:
                if tnow >= cooldown_until:
                    state = State.IDLE
                    last_state_change = tnow
                # 可視化は継続
            else:
                if state == State.IDLE:
                    if not is_open and tnow >= cooldown_until:
                        # 記録開始
                        positions = []
                        timestamps = []
                        rec_start_time = tnow
                        state = State.PREPARING
                        last_state_change = tnow
                        print("記録開始")

                elif state == State.PREPARING:
                    # タイムアウト
                    if (tnow - rec_start_time) > MAX_RECORDING_TIME:
                        print("タイムアウト: データ破棄")
                        state = State.IDLE
                        positions.clear()
                        timestamps.clear()
                    else:
                        # 記録中
                        positions.append(smoothed_position)
                        timestamps.append(tnow)

                        # 開放（手が開いたら）→ リリースチェックへ
                        if is_open and len(positions) >= 3:
                            state = State.RELEASE_CHECK
                            last_state_change = tnow

                elif state == State.RELEASE_CHECK:
                    # 直前の軌跡から速度・加速度を解析
                    if len(positions) >= 3:
                        vel, acc = calc_velocity_accel_sg(positions, timestamps)
                        if vel is not None and acc is not None:
                            vel_mag = np.linalg.norm(vel, axis=1)
                            acc_mag = np.linalg.norm(acc, axis=1)

                            # 外れ値除去
                            vel_mag = remove_outliers(vel_mag)
                            acc_mag = remove_outliers(acc_mag)

                            last_max_velocity = float(np.max(vel_mag)) if len(vel_mag) else 0.0
                            last_max_acceleration = float(np.max(acc_mag)) if len(acc_mag) else 0.0

                            # 記録区間の移動距離
                            total_dist = float(np.linalg.norm(np.array(positions[-1]) - np.array(positions[0])))

                            # HandRotation / FingerOpenness / HandCenter（送信用）
                            last_hand_rotation = calculate_hand_rotation(hand_landmarks, use_left_handed=True)
                            last_finger_open = finger_openness_all(hand_landmarks)
                            center = hand_center(hand_landmarks)

                            # 投擲方向（速度の最終値の方向）
                            direction = vel[-1]
                            nd = np.linalg.norm(direction)
                            direction = (direction / nd) if nd > 0 else np.array([0.0, 0.0, 0.0])

                            # ---- 送信レコードを作る----
                            hand_data = {
                                "HandCenterPos": center.tolist(),
                                "HandRotation": last_hand_rotation.tolist(),  # 左手座標系
                                "FingerOpenness": last_finger_open.tolist(),
                                "Joints": [[lm.x, lm.y, lm.z] for lm in hand_landmarks],
                                "HandRL": int(last_hand_rl),
                            }

                            # 投擲判定
                            if (last_max_acceleration > ACC_THRESHOLD_FOR_THROW and
                                last_max_velocity > VEL_THRESHOLD_FOR_THROW and
                                total_dist > DIST_THRESHOLD_FOR_THROW):

                                # 2Dの角度類（UI）用
                                pos2d = [p[:2] for p in positions]
                                last_traj_angle = calculate_trajectory_angle(pos2d)
                                last_angle_simple = calculate_hand_angle_simple(hand_landmarks)

                                throw_event = {
                                    "Speed": vel[-1].tolist(),
                                    "Accel": acc[-1].tolist(),
                                    "Direction": direction.tolist(),
                                    "Duration": float(tnow - rec_start_time),
                                }
                                
                                server.send_throw_event(throw_event)

                                print("有効な投げ動作を検出")
                                print(f"最大加速度: {last_max_acceleration:.3f}")
                                print(f"最大速度: {last_max_velocity:.3f}")
                                print(f"HandRotation(LH): P{last_hand_rotation[0]:.1f} Y{last_hand_rotation[1]:.1f} R{last_hand_rotation[2]:.1f}")
                                print(f"HandRL: {last_hand_rl}, FingerOpenness: {[round(x,3) for x in last_finger_open.tolist()]}")
                                print(f"Direction(3D): {np.round(direction,3).tolist()}")
                                print(f"計測時間: {throw_event['Duration']:.4f}")
                                print("-" * 40)

                                # 次の検出までクールダウン
                                state = State.COOLDOWN
                                cooldown_until = tnow + COOLDOWN_TIME
                                positions.clear()
                                timestamps.clear()
                            else:
                                print("ノイズ動作 - 無効")
                                state = State.IDLE
                                positions.clear()
                                timestamps.clear()
                    else:
                        # データが少なすぎた
                        state = State.IDLE
                        positions.clear()
                        timestamps.clear()

            # 可視化用（常に更新）
            # 2D補助角度
            if len(positions) >= 2:
                pos2d_live = [p[:2] for p in positions]
                last_traj_angle = calculate_trajectory_angle(pos2d_live)
            last_angle_simple = calculate_hand_angle_simple(hand_landmarks)

            # HandRotationは常時計算（UI表示用）
            last_hand_rotation = calculate_hand_rotation(hand_landmarks, use_left_handed=True)
            last_finger_open = finger_openness_all(hand_landmarks)

        # 描画
        draw_recording_status(image, state == State.PREPARING)
        draw_analysis_info(image, state)
        draw_connection_status(image, server)
        cv2.putText(image, 'Close hand to start, open to analyze',
                    (10, image.shape[0] - 20), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1)

        cv2.imshow("Dart Throw Analysis (Reconnection Support)", image)
        if cv2.waitKey(1) & 0xFF == 27:
            break

    cap.release()
    cv2.destroyAllWindows()
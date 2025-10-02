import socket
import struct
import json
import threading
import time
import random
from collections import deque

from PyQt5.QtWidgets import (
    QApplication, QWidget, QVBoxLayout, QTextEdit, QLabel,
    QHBoxLayout, QFrame, QPushButton
)
from PyQt5.QtCore import QObject, pyqtSignal, Qt, QTimer
from PyQt5.QtChart import QChart, QChartView, QLineSeries, QValueAxis
from PyQt5.QtGui import QPainter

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
CLIENT_PORT_RANGE = (31000, 31100)

# ===== Utility =====
def pack_header(msg_type, payload=b"", seq=0):
    ts = int(time.time() * 1000) & 0xFFFFFFFF
    length = (13 + len(payload)) & 0xFFFF
    seq = seq & 0xFFFFFFFF
    return struct.pack("!H B H I I", MAGIC, msg_type & 0xFF, length, ts, seq) + payload

def pack_json_message(msg_type, obj, seq=0):
    payload = json.dumps(obj).encode("utf-8")
    return pack_header(msg_type, payload, seq)

def parse_message(data):
    if len(data) < 13:
        return None, None
    magic, msg_type, length, ts, seq = struct.unpack("!H B H I I", data[:13])
    if magic != MAGIC:
        return None, None
    payload = data[13:]
    try:
        obj = json.loads(payload.decode("utf-8")) if payload else {}
    except:
        obj = {}
    return (msg_type, seq), obj

# ===== UI =====
class LogSignal(QObject):
    log_received = pyqtSignal(str)
    server_discovered = pyqtSignal(str, int)
    status_changed = pyqtSignal(str)

class Viewer(QWidget):
    def __init__(self, host, log_port, perf_port):
        super().__init__()
        self.host = host
        self.log_port = log_port
        self.perf_port = perf_port
        self.init_ui()

    def init_ui(self):
        self.setWindowTitle("HoIP Viewer Client")
        self.setGeometry(100, 100, 1600, 1000)

        layout = QVBoxLayout(self)

        # ===== ステータスバー =====
        client_frame = QFrame()
        client_layout = QHBoxLayout(client_frame)
        self.client_name_label = QLabel("Project: HoIP v1")
        self.server_address_label = QLabel("Server Address: --")
        self.server_port_label = QLabel("Server Port: --")
        for lbl in (self.client_name_label, self.server_address_label, self.server_port_label):
            lbl.setStyleSheet("color:white; background:#333; padding:6px; font-size:26px;")
            client_layout.addWidget(lbl)
        layout.addWidget(client_frame)

        # ===== 接続ステータス =====
        status_frame = QFrame()
        status_layout = QHBoxLayout(status_frame)
        self.status_label = QLabel("Status: UI Init")
        self.last_data_sent_label = QLabel("Last data: --")
        for lbl in (self.status_label, self.last_data_sent_label):
            lbl.setStyleSheet("color:white; background:#333; padding:6px; font-size:26px;")
            status_layout.addWidget(lbl)
        layout.addWidget(status_frame, stretch=0)

        # ===== 受信データラベル =====
        data_frame = QFrame()
        data_layout = QVBoxLayout(data_frame)
        self.hand_center_label = QLabel("HandCenterPos: --")
        self.hand_rotation_label = QLabel("HandRotation: --")
        self.finger_open_label = QLabel("FingerOpenness: --")
        self.throw_dur_label = QLabel("Throw Duration: --")
        for lbl in (
            self.hand_center_label, self.hand_rotation_label, self.finger_open_label,
            self.throw_dur_label
        ):
            lbl.setStyleSheet("color:cyan; background:#222; padding:6px; font-size:22px;")
            data_layout.addWidget(lbl)
        layout.addWidget(data_frame, stretch=0)

        # ThrowEvent 各成分
        throw_speed_frame = QFrame()
        throw_speed_layout = QHBoxLayout(throw_speed_frame)
        self.throw_speed_x = QLabel("Throw Speed X: --")
        self.throw_speed_y = QLabel("Throw Speed Y: --")
        self.throw_speed_z = QLabel("Throw Speed Z: --")

        for lbl in (self.throw_speed_x, self.throw_speed_y, self.throw_speed_z):
            lbl.setStyleSheet("color:cyan; background:#222; padding:6px; font-size:30px;")
            throw_speed_layout.addWidget(lbl)
        layout.addWidget(throw_speed_frame, stretch=0)
        
        throw_accel_frame = QFrame()
        throw_accel_layout = QHBoxLayout(throw_accel_frame)
        self.throw_accel_x = QLabel("Throw Accel X: --")
        self.throw_accel_y = QLabel("Throw Accel Y: --")
        self.throw_accel_z = QLabel("Throw Accel Z: --")
        
        for lbl in (self.throw_accel_x, self.throw_accel_y, self.throw_accel_z):
            lbl.setStyleSheet("color:cyan; background:#222; padding:6px; font-size:30px;")
            throw_accel_layout.addWidget(lbl)
        layout.addWidget(throw_accel_frame, stretch=0)

        throw_dir_frame = QFrame()
        throw_dir_layout = QHBoxLayout(throw_dir_frame)
        self.throw_dir_x = QLabel("Throw Dir X: --")
        self.throw_dir_y = QLabel("Throw Dir Y: --")
        self.throw_dir_z = QLabel("Throw Dir Z: --")
        for lbl in (self.throw_dir_x, self.throw_dir_y, self.throw_dir_z):
            lbl.setStyleSheet("color:cyan; background:#222; padding:6px; font-size:30px;")
            throw_dir_layout.addWidget(lbl)
        layout.addWidget(throw_dir_frame, stretch=0)



        # ===== 投擲履歴グラフ =====
        self.chart = QChart()
        self.chart.setTitle("Throw History (Speed/Accel/Direction per Throw)")
        self.series_speed_x = QLineSeries(name="Speed X")
        self.series_speed_y = QLineSeries(name="Speed Y")
        self.series_speed_z = QLineSeries(name="Speed Z")
        self.series_accel_x = QLineSeries(name="Accel X")
        self.series_accel_y = QLineSeries(name="Accel Y")
        self.series_accel_z = QLineSeries(name="Accel Z")
        self.series_dir_x = QLineSeries(name="Dir X")
        self.series_dir_y = QLineSeries(name="Dir Y")
        self.series_dir_z = QLineSeries(name="Dir Z")

        for s in (
            self.series_speed_x, self.series_speed_y, self.series_speed_z,
            self.series_accel_x, self.series_accel_y, self.series_accel_z,
            self.series_dir_x, self.series_dir_y, self.series_dir_z
        ):
            self.chart.addSeries(s)

        self.axis_x = QValueAxis()
        self.axis_x.setRange(0, 30)
        self.axis_x.setTitleText("Throw Index")
        self.axis_y = QValueAxis()
        self.axis_y.setRange(-1, 1)
        self.axis_y.setTitleText("Value")
        self.chart.addAxis(self.axis_x, Qt.AlignBottom)
        self.chart.addAxis(self.axis_y, Qt.AlignLeft)
        for s in (
            self.series_speed_x, self.series_speed_y, self.series_speed_z,
            self.series_accel_x, self.series_accel_y, self.series_accel_z,
            self.series_dir_x, self.series_dir_y, self.series_dir_z
        ):
            s.attachAxis(self.axis_x)
            s.attachAxis(self.axis_y)

        self.chart_view = QChartView(self.chart)
        self.chart_view.setRenderHint(QPainter.Antialiasing)
        layout.addWidget(self.chart_view, stretch=3)

        # 投擲履歴バッファ
        self.max_throws = 30
        self.throw_index = 0
        self.history = {
            "speed": deque(maxlen=self.max_throws),
            "accel": deque(maxlen=self.max_throws),
            "dir": deque(maxlen=self.max_throws)
        }

        # ===== ログビュー =====
        self.log_area = QTextEdit()
        self.log_area.setReadOnly(True)
        self.log_area.setStyleSheet("background:#1e1e1e; color:white; font-family:Consolas;")
        layout.addWidget(self.log_area, stretch=2)

        # ===== プリセット送信ボタン =====
        button_frame = QFrame()
        button_layout = QHBoxLayout(button_frame)
        self.btn_discover = QPushButton("Discover")
        self.btn_start = QPushButton("StartTracking")
        self.btn_complete = QPushButton("Complete")
        self.btn_heartbeat = QPushButton("Heartbeat")
        self.btn_fake_throw = QPushButton("Fake Throw")
        for btn in (self.btn_discover, self.btn_start, self.btn_complete,
                    self.btn_heartbeat, self.btn_fake_throw):
            btn.setStyleSheet("font-size:26px; padding:10px;")
            button_layout.addWidget(btn)
        layout.addWidget(button_frame, stretch=0)

        # ===== シグナル =====
        self.log_signal = LogSignal()
        self.log_signal.log_received.connect(self.add_log_message)
        self.log_signal.server_discovered.connect(self.server_discover)
        self.log_signal.status_changed.connect(self.status_change)

    def add_log_message(self, log):
        cursor = self.log_area.textCursor()
        cursor.movePosition(cursor.End)
        self.log_area.insertHtml(f'<span style="color:lightgray;">{log}</span><br>')
        self.log_area.verticalScrollBar().setValue(self.log_area.verticalScrollBar().maximum())

    def server_discover(self, host, port):
        self.server_address_label.setText(f"Server Address: {host}")
        self.server_port_label.setText(f"Server Port: {port}")
        self.add_log_message(f"Server discovered at {host}:{port}")

    def status_change(self, status):
        self.status_label.setText(f"Status: {status}")
        self.add_log_message(f"Status -> {status}")

    def update_throw_history(self, speed, accel, direction):
        self.throw_index += 1
        idx = self.throw_index
        self.history["speed"].append((idx, speed))
        self.history["accel"].append((idx, accel))
        self.history["dir"].append((idx, direction))

        # シリーズ更新
        for s in (
            self.series_speed_x, self.series_speed_y, self.series_speed_z,
            self.series_accel_x, self.series_accel_y, self.series_accel_z,
            self.series_dir_x, self.series_dir_y, self.series_dir_z
        ):
            s.clear()

        for (idx, val) in self.history["speed"]:
            self.series_speed_x.append(idx, val[0])
            self.series_speed_y.append(idx, val[1])
            self.series_speed_z.append(idx, val[2])
        for (idx, val) in self.history["accel"]:
            self.series_accel_x.append(idx, val[0])
            self.series_accel_y.append(idx, val[1])
            self.series_accel_z.append(idx, val[2])
        for (idx, val) in self.history["dir"]:
            self.series_dir_x.append(idx, val[0])
            self.series_dir_y.append(idx, val[1])
            self.series_dir_z.append(idx, val[2])

        # 自動スクロール
        start = max(0, self.throw_index - self.max_throws)
        self.axis_x.setRange(start, start + self.max_throws)

        # Y軸スケーリング
        vals = []
        for buf in self.history.values():
            for _, v in buf:
                vals.extend(v)
        if vals:
            ymin, ymax = min(vals), max(vals)
            margin = (ymax - ymin) * 0.1 if ymax > ymin else 1.0
            self.axis_y.setRange(ymin - margin, ymax + margin)

# ===== Client =====
class HoIPClient:
    def __init__(self, viewer: Viewer, broadcast_ip="255.255.255.255"):
        self.viewer = viewer
        self.server_addr = None
        self.broadcast_ip = broadcast_ip
        self.seq_received = set()
        self.running = True

        self.client_port = random.randint(*CLIENT_PORT_RANGE)
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        self.socket.bind(("", self.client_port))
        self.viewer.log_signal.log_received.emit(f"[Client] Bound to local port {self.client_port}")

        # UIボタン
        viewer.btn_discover.clicked.connect(self.discover)
        viewer.btn_start.clicked.connect(self.start_tracking)
        viewer.btn_complete.clicked.connect(lambda: self._send_simple(HOIPCOMPLETE))
        viewer.btn_heartbeat.clicked.connect(lambda: self._send_simple(HOIPDECORATED))
        viewer.btn_fake_throw.clicked.connect(self._send_fake_throw)

    def discover(self):
        msg = pack_json_message(HOIPDISCOVER, {"client_port": self.client_port})
        self.socket.sendto(msg, (self.broadcast_ip, DISCOVER_PORT))
        self.viewer.log_signal.status_changed.emit("Discovering...")

        self.socket.settimeout(5)
        try:
            data, addr = self.socket.recvfrom(4096)
            (msg_type, _), obj = parse_message(data)
            if msg_type == IMHERE:
                port = obj.get("port")
                self.server_addr = (addr[0], port)
                self.viewer.log_signal.server_discovered.emit(addr[0], port)
                self.viewer.log_signal.status_changed.emit("Connected")
        except socket.timeout:
            self.viewer.log_signal.status_changed.emit("No server response")
        finally:
            self.socket.settimeout(None)

    def _recv_loop(self):
        while self.running:
            try:
                data, addr = self.socket.recvfrom(4096)
            except:
                continue
            (msg_type, seq), obj = parse_message(data)

            if msg_type == HANDDATA:
                center = obj.get("HandCenterPos")
                self.viewer.hand_center_label.setText(f"HandCenterPos: {center}")
                self.viewer.hand_rotation_label.setText(f"HandRotation: {obj.get('HandRotation')}")
                self.viewer.finger_open_label.setText(f"FingerOpenness: {obj.get('FingerOpenness')}")
            elif msg_type == HOIPSHAKED:
                speed = obj.get("Speed", [0,0,0])
                accel = obj.get("Accel", [0,0,0])
                direction = obj.get("Direction", [0,0,0])
                duration = obj.get("Duration", 0.0)

                # ラベル更新
                self.viewer.throw_speed_x.setText(f"Throw Speed X: {speed[0]:.3f}")
                self.viewer.throw_speed_y.setText(f"Throw Speed Y: {speed[1]:.3f}")
                self.viewer.throw_speed_z.setText(f"Throw Speed Z: {speed[2]:.3f}")

                self.viewer.throw_accel_x.setText(f"Throw Accel X: {accel[0]:.3f}")
                self.viewer.throw_accel_y.setText(f"Throw Accel Y: {accel[1]:.3f}")
                self.viewer.throw_accel_z.setText(f"Throw Accel Z: {accel[2]:.3f}")

                self.viewer.throw_dir_x.setText(f"Throw Dir X: {direction[0]:.3f}")
                self.viewer.throw_dir_y.setText(f"Throw Dir Y: {direction[1]:.3f}")
                self.viewer.throw_dir_z.setText(f"Throw Dir Z: {direction[2]:.3f}")

                self.viewer.throw_dur_label.setText(f"Throw Duration: {duration:.3f}s")

                # 投擲履歴更新
                self.viewer.update_throw_history(speed, accel, direction)

                # ログ
                self.viewer.log_signal.log_received.emit(f"[ThrowEvent] {obj}")

                # ACK
                if seq not in self.seq_received:
                    self.seq_received.add(seq)
                    ack = pack_header(HOIPDRUNK, seq=seq)
                    self.socket.sendto(ack, self.server_addr)

    def start_tracking(self):
        if not self.server_addr:
            self.viewer.log_signal.log_received.emit("[Error] No server")
            return
        msg = pack_header(STARTTRACKING)
        self.socket.sendto(msg, self.server_addr)
        self.viewer.log_signal.log_received.emit("[Send] StartTracking")
        threading.Thread(target=self._recv_loop, daemon=True).start()
        threading.Thread(target=self._heartbeat_loop, daemon=True).start()

    def _heartbeat_loop(self):
        while self.running:
            if self.server_addr:
                hb = pack_header(HOIPDECORATED)
                self.socket.sendto(hb, self.server_addr)
            time.sleep(2)

    def _send_simple(self, msg_type):
        if not self.server_addr:
            self.viewer.log_signal.log_received.emit("[Error] No server connected")
            return
        pkt = pack_header(msg_type)
        self.socket.sendto(pkt, self.server_addr)
        self.viewer.log_signal.log_received.emit(f"[Send] type={msg_type}")

    def _send_fake_throw(self):
        if not self.server_addr:
            return
        fake = {
            "Speed":[round(random.uniform(-0.5,0.5),3) for _ in range(3)],
            "Accel":[round(random.uniform(-0.5,0.5),3) for _ in range(3)],
            "Direction":[0,0,1],
            "Duration": round(random.uniform(0.2,1.2),3)
        }
        pkt = pack_json_message(HOIPSHAKED, fake, seq=random.randint(1,10000))
        self.socket.sendto(pkt, self.server_addr)
        self.viewer.log_signal.log_received.emit("[Send] Fake ThrowEvent")

    def stop(self):
        self.running = False
        if self.server_addr:
            msg = pack_header(HOIPCOMPLETE)
            self.socket.sendto(msg, self.server_addr)
        self.socket.close()
        self.viewer.log_signal.log_received.emit("[Client] Session closed")

# ===== 実行 =====
if __name__ == "__main__":
    import sys
    app = QApplication(sys.argv)
    viewer = Viewer("localhost", 0, 0)
    viewer.show()

    client = HoIPClient(viewer)

    sys.exit(app.exec_())

import sys, time, socket, struct, threading
from PyQt5.QtWidgets import (
    QApplication, QWidget, QVBoxLayout, QHBoxLayout,
    QPushButton, QTextEdit, QLabel, QLineEdit, QGroupBox, QFormLayout
)
from PyQt5.QtGui import QFont, QPalette, QColor
from PyQt5.QtCore import Qt

# ===== HoIP 定数 =====
MAGIC = 0x484F
HOIPDISCOVER   = 0x01
IMHERE         = 0x02
STARTTRACKING  = 0x03
HANDDATA       = 0x04
HOIPSHAKED     = 0x12
HOIPDRUNK      = 0x13  # ACK

DISCOVER_PORT = 20000
DATA_PORT     = 30000

def pack_header(msg_type, payload=b"", seq=0):
    ts = int(time.time() * 1000) & 0xFFFFFFFF
    length = (13 + len(payload)) & 0xFFFF
    seq = seq & 0xFFFFFFFF
    return struct.pack("!H B H I I", MAGIC, msg_type, length, ts, seq) + payload

def pack_handdata_payload():
    floats = [0.0]*74
    handrl = 1
    return struct.pack("<" + "f"*74 + "i", *floats, handrl)

def pack_throw_payload(speed, accel, direction):
    vals = speed + accel + direction
    return struct.pack("<" + "f"*len(vals), *vals)


class HoIPDebugServer(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("HoIP Debug Server (Modern UI)")
        self.resize(700, 550)

        # ===== ダークテーマ =====
        palette = QPalette()
        palette.setColor(QPalette.Window, QColor(30, 30, 36))
        palette.setColor(QPalette.Base, QColor(40, 40, 46))
        palette.setColor(QPalette.Text, QColor(220, 220, 220))
        palette.setColor(QPalette.Button, QColor(50, 50, 60))
        palette.setColor(QPalette.ButtonText, QColor(230, 230, 230))
        self.setPalette(palette)
        self.setFont(QFont("Segoe UI", 10))

        main_layout = QVBoxLayout()

        # === カード作成 ===
        def card(title):
            group = QGroupBox(title)
            group.setStyleSheet("""
                QGroupBox {
                    border: 2px solid #3A3A44;
                    border-radius: 8px;
                    margin-top: 10px;
                    font-weight: bold;
                    font-size: 12pt;
                    color: #00E5FF;
                }
                QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; padding: 0 5px; }
                QLabel { color: #CCCCCC; }
                QLineEdit {
                    background: #2B2B35; border: 1px solid #555;
                    border-radius: 5px; padding: 3px; color: #EEE;
                }
                QPushButton {
                    background-color: #0066CC; border-radius: 6px;
                    padding: 6px 12px; color: white; font-weight: bold;
                }
                QPushButton:hover { background-color: #0099FF; }
            """)
            return group

        # === 接続情報 ===
        conn_group = card("Connection Info")
        conn_layout = QFormLayout()
        self.status_label = QLabel("Disconnected")
        self.client_label = QLabel("N/A")
        conn_layout.addRow("Status:", self.status_label)
        conn_layout.addRow("Client:", self.client_label)
        conn_group.setLayout(conn_layout)
        main_layout.addWidget(conn_group)

        # === 投擲イベント入力 ===
        throw_group = card("Throw Event Input")
        throw_layout = QFormLayout()

        def triple_row(name, defaults):
            edits = [QLineEdit(str(v)) for v in defaults]
            h = QHBoxLayout()
            for e in edits:
                e.setFixedWidth(60)
                h.addWidget(e)
            w = QWidget(); w.setLayout(h)
            throw_layout.addRow(name, w)
            return edits

        self.speed = triple_row("Speed (x,y,z):", [0.0,0.0,1.0])
        self.accel = triple_row("Accel (x,y,z):", [0.0,0.0,0.0])
        self.dir   = triple_row("Direction (x,y,z):", [0.0,0.0,1.0])

        btns = QHBoxLayout()
        self.btn_hand = QPushButton("Send HandData")
        self.btn_throw = QPushButton("Send ThrowEvent")
        btns.addWidget(self.btn_hand)
        btns.addWidget(self.btn_throw)
        wrap = QWidget(); wrap.setLayout(btns)
        throw_layout.addRow(wrap)

        throw_group.setLayout(throw_layout)
        main_layout.addWidget(throw_group)

        # === ログ ===
        log_group = card("Server Log")
        log_layout = QVBoxLayout()
        self.log = QTextEdit()
        self.log.setReadOnly(True)
        log_layout.addWidget(self.log)
        log_group.setLayout(log_layout)
        main_layout.addWidget(log_group)

        self.setLayout(main_layout)

        # ===== ソケット初期化 =====
        self.discover_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.discover_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.discover_sock.bind(("", DISCOVER_PORT))

        self.data_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.data_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.data_sock.bind(("", DATA_PORT))

        self.client_addr = None
        self.seq = 0

        # スレッド開始
        threading.Thread(target=self.listen_discover, daemon=True).start()
        threading.Thread(target=self.listen_data, daemon=True).start()

        # ボタン接続
        self.btn_hand.clicked.connect(self.send_handdata)
        self.btn_throw.clicked.connect(self.send_throw)

    # === ユーティリティ ===
    def log_print(self, msg):
        self.log.append(msg)
        self.log.ensureCursorVisible()

    # === ネットワーク受信 ===
    def listen_discover(self):
        self.log_print(f"[Server] Listening DISCOVER on {DISCOVER_PORT}")
        while True:
            data, addr = self.discover_sock.recvfrom(1024)
            try:
                magic, msg_type, _, _, seq = struct.unpack("!H B H I I", data[:13])
            except: continue
            if magic != MAGIC: continue
            if msg_type == HOIPDISCOVER:
                self.log_print(f"[DISCOVER] from {addr}")
                body = struct.pack("!H", DATA_PORT)
                pkt = pack_header(IMHERE, body, seq)
                self.discover_sock.sendto(pkt, addr)
                self.log_print("[Server] -> Sent IMHERE")

    def listen_data(self):
        self.log_print(f"[Server] Listening DATA on {DATA_PORT}")
        while True:
            data, addr = self.data_sock.recvfrom(4096)
            try:
                magic, msg_type, _, _, seq = struct.unpack("!H B H I I", data[:13])
            except: continue
            if magic != MAGIC: continue
            if msg_type == STARTTRACKING:
                self.client_addr = (addr[0], addr[1])
                self.status_label.setText("Connected")
                self.client_label.setText(f"{addr[0]}:{addr[1]}")
                self.log_print(f"[STARTTRACKING] from {addr}")
            elif msg_type == HOIPDRUNK:
                self.log_print(f"[ACK] for seq={seq}")

    # === 送信 ===
    def send_handdata(self):
        if not self.client_addr:
            self.log_print("No client connected")
            return
        self.seq += 1
        pkt = pack_header(HANDDATA, pack_handdata_payload(), self.seq)
        self.data_sock.sendto(pkt, self.client_addr)
        self.log_print(f"[Send] HANDDATA seq={self.seq}")

    def send_throw(self):
        if not self.client_addr:
            self.log_print("No client connected")
            return
        try:
            speed = [float(x.text()) for x in self.speed]
            accel = [float(x.text()) for x in self.accel]
            direc = [float(x.text()) for x in self.dir]
        except:
            self.log_print("Invalid input values")
            return
        self.seq += 1
        pkt = pack_header(HOIPSHAKED, pack_throw_payload(speed, accel, direc), self.seq)
        self.data_sock.sendto(pkt, self.client_addr)
        self.log_print(f"[Send] ThrowEvent seq={self.seq}, dir={direc}")


if __name__ == "__main__":
    app = QApplication(sys.argv)
    win = HoIPDebugServer()
    win.show()
    sys.exit(app.exec_())

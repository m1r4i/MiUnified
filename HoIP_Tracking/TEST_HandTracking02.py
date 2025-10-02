import cv2
import mediapipe as mp
import numpy as np
import time
from collections import deque

CONFIG_AVE_DISTANCE_DETERMINE_OPENED = 0.1
MAX_RECORDING_TIME = 3.0  # 記録のタイムアウト秒数
ACC_THRESHOLD_FOR_THROW = 0.02  # 投げとみなす加速度の最低しきい値

mp_hands = mp.solutions.hands
hands = mp_hands.Hands(
    static_image_mode=False,
    max_num_hands=1,
    min_detection_confidence=0.7,
    min_tracking_confidence=0.5
)
mp_draw = mp.solutions.drawing_utils

positions = []
timestamps = []
recording = False
position_buffer = deque(maxlen=5)

last_max_acceleration = 0
last_angle = 0
last_max_velocity = 0

rec_start_time = 0
rec_end_time = 0
rec_time_diff = 0


def remove_outliers(values, m=2.0):
    """
    外れ値を除去する関数
    中央値からm倍以上外れた値を除く
    """
    if len(values) < 3:
        return values
    median = np.median(values)
    diff = np.abs(values - median)
    med_abs_deviation = np.median(diff)
    if med_abs_deviation == 0:
        return values
    modified_z_score = 0.6745 * diff / med_abs_deviation
    return values[modified_z_score < m]


def smooth_position(current_pos, buffer):
    buffer.append(current_pos)
    if len(buffer) > 1:
        return np.mean(buffer, axis=0)
    return current_pos


def is_hand_open(landmarks):
    thumb_tip = landmarks[mp_hands.HandLandmark.THUMB_TIP]
    index_tip = landmarks[mp_hands.HandLandmark.INDEX_FINGER_TIP]
    middle_tip = landmarks[mp_hands.HandLandmark.MIDDLE_FINGER_TIP]

    index_dist = np.linalg.norm(
        np.array([index_tip.x, index_tip.y]) - np.array([thumb_tip.x, thumb_tip.y])
    )
    middle_dist = np.linalg.norm(
        np.array([middle_tip.x, middle_tip.y]) - np.array([thumb_tip.x, thumb_tip.y])
    )
    avg_distance = (index_dist + middle_dist) / 2.0
    return avg_distance > CONFIG_AVE_DISTANCE_DETERMINE_OPENED


def calculate_velocity(positions, timestamps):
    if len(positions) < 2:
        return []
    velocities = []
    for i in range(1, len(positions)):
        dx = np.array(positions[i]) - np.array(positions[i - 1])
        dt = timestamps[i] - timestamps[i - 1]
        if dt > 0:
            velocities.append(dx / dt)
    return velocities


def calculate_acceleration(velocities, timestamps):
    if len(velocities) < 2:
        return []
    accelerations = []
    for i in range(1, len(velocities)):
        dv = velocities[i] - velocities[i - 1]
        dt = timestamps[i + 1] - timestamps[i]
        if dt > 0:
            accelerations.append(dv / dt)
    return accelerations


def calculate_projection_angle(positions):
    if len(positions) < 2:
        return 0
    start_pos = np.array(positions[0])
    second_pos = np.array(positions[1])
    initial_vector = second_pos - start_pos
    if np.linalg.norm(initial_vector) > 0:
        return np.degrees(np.arctan2(initial_vector[1], initial_vector[0]))
    return 0


def calculate_trajectory_angle(positions):
    if len(positions) < 2:
        return 0
    start_pos = np.array(positions[0])
    end_pos = np.array(positions[-1])
    trajectory_vector = end_pos - start_pos
    if np.linalg.norm(trajectory_vector) > 0:
        return np.degrees(np.arctan2(trajectory_vector[1], trajectory_vector[0]))
    return 0


def calculate_hand_angle(hand_landmarks):
    try:
        wrist = hand_landmarks[mp_hands.HandLandmark.WRIST]
        index_tip = hand_landmarks[mp_hands.HandLandmark.INDEX_FINGER_TIP]
        thumb_tip = hand_landmarks[mp_hands.HandLandmark.THUMB_TIP]

        v1 = np.array([index_tip.x - wrist.x, index_tip.y - wrist.y])
        v2 = np.array([thumb_tip.x - wrist.x, thumb_tip.y - wrist.y])
        norm_v1, norm_v2 = np.linalg.norm(v1), np.linalg.norm(v2)

        if norm_v1 > 0 and norm_v2 > 0:
            cos_angle = np.dot(v1, v2) / (norm_v1 * norm_v2)
            cos_angle = np.clip(cos_angle, -1.0, 1.0)
            return np.degrees(np.arccos(cos_angle))
        return 0
    except:
        return 0


def draw_analysis_info(image, max_acc, max_vel, angle, trajectory_angle):
    cv2.rectangle(image, (10, 10), (400, 160), (0, 0, 0), -1)
    cv2.rectangle(image, (10, 10), (400, 160), (255, 255, 255), 2)
    cv2.putText(image, f'Max Acceleration: {max_acc:.3f}',
                (20, 40), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)
    cv2.putText(image, f'Max Velocity: {max_vel:.3f}',
                (20, 70), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 0), 2)
    cv2.putText(image, f'Hand Angle: {angle:.1f} deg',
                (20, 100), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 100, 100), 2)
    cv2.putText(image, f'Trajectory Angle: {trajectory_angle:.1f} deg',
                (20, 130), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (100, 255, 255), 2)


def draw_recording_status(image, recording):
    if recording:
        cv2.circle(image, (image.shape[1] - 30, 30), 15, (0, 0, 255), -1)
        cv2.putText(image, 'REC', (image.shape[1] - 60, 80),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 0, 255), 2)


cap = cv2.VideoCapture(0)
if not cap.isOpened():
    print("カメラを開けませんでした")
    exit()

print("ダーツ投げ動作検出開始")
print("ESCキーで終了")

while True:
    ret, frame = cap.read()
    if not ret:
        break

    frame = cv2.flip(frame, 1)
    image_rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    results = hands.process(image_rgb)
    image = cv2.cvtColor(image_rgb, cv2.COLOR_RGB2BGR)

    if results.multi_hand_landmarks:
        for hand_landmarks in results.multi_hand_landmarks:
            mp_draw.draw_landmarks(image, hand_landmarks, mp_hands.HAND_CONNECTIONS)
            wrist = hand_landmarks.landmark[mp_hands.HandLandmark.WRIST]
            current_position = [wrist.x, wrist.y]
            smoothed_position = smooth_position(current_position, position_buffer)

            is_open = is_hand_open(hand_landmarks.landmark)
            current_time = time.time()

            # タイムアウトチェック
            if recording and (current_time - rec_start_time > MAX_RECORDING_TIME):
                print("タイムアウト: データ破棄")
                recording = False
                positions.clear()
                timestamps.clear()

            if not is_open:
                if not recording:
                    positions = []
                    timestamps = []
                    recording = True
                    rec_start_time = time.time()
                    print("記録開始")

                positions.append(smoothed_position)
                timestamps.append(current_time)

            elif is_open and recording:
                rec_end_time = time.time()
                rec_time_diff = rec_end_time - rec_start_time

                velocities = calculate_velocity(positions, timestamps)
                accelerations = calculate_acceleration(velocities, timestamps)

                # 外れ値除去
                vel_magnitudes = np.array([np.linalg.norm(v) for v in velocities])
                acc_magnitudes = np.array([np.linalg.norm(a) for a in accelerations])

                vel_magnitudes = remove_outliers(vel_magnitudes)
                acc_magnitudes = remove_outliers(acc_magnitudes)

                last_max_velocity = max(vel_magnitudes) if len(vel_magnitudes) > 0 else 0
                last_max_acceleration = max(acc_magnitudes) if len(acc_magnitudes) > 0 else 0
                last_angle = calculate_hand_angle(hand_landmarks.landmark)
                trajectory_angle = calculate_trajectory_angle(positions)
                projection_angle = calculate_projection_angle(positions)

                # 明確な投げ動作かチェック
                if last_max_acceleration > ACC_THRESHOLD_FOR_THROW:
                    print("有効な投げ動作を検出")
                    print(f"最大加速度: {last_max_acceleration:.3f}")
                    print(f"最大速度: {last_max_velocity:.3f}")
                    print(f"手の角度(Y): {last_angle:.1f}度")
                    print(f"軌道角度(XZ): {trajectory_angle:.1f}度")
                    print(f"投射角度(XZ): {projection_angle:.1f}度")
                    print(f"計測時間: {rec_time_diff:.4f}")
                    print("-" * 40)
                else:
                    print("ノイズ動作 - 無効")

                recording = False

    draw_recording_status(image, recording)
    draw_analysis_info(image, last_max_acceleration, last_max_velocity,
                       last_angle, calculate_trajectory_angle(positions) if positions else 0)

    cv2.putText(image, 'Close hand to start, open to analyze',
                (10, image.shape[0] - 20), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1)

    cv2.imshow("Dart Throw Analysis", image)
    if cv2.waitKey(1) & 0xFF == 27:
        break

cap.release()
cv2.destroyAllWindows()
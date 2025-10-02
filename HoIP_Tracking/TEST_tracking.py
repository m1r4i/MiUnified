import cv2
import mediapipe as mp
import numpy as np
import time

mp_hands = mp.solutions.hands
hands = mp_hands.Hands(static_image_mode=False, max_num_hands=1)
mp_draw = mp.solutions.drawing_utils

# 記録用変数
positions = []
timestamps = []
recording = False
prev_open = False

def is_hand_open(landmarks):
    # 親指と人差し指が開いていれば開いてるとする
    thumb_tip = landmarks[mp_hands.HandLandmark.THUMB_TIP]
    index_tip = landmarks[mp_hands.HandLandmark.INDEX_FINGER_TIP]
    dist = np.linalg.norm(np.array([thumb_tip.x, thumb_tip.y]) - np.array([index_tip.x, index_tip.y]))
    return dist > 0.1

def calculate_velocity(positions, timestamps):
    velocities = []
    for i in range(1, len(positions)):
        dx = np.array(positions[i]) - np.array(positions[i-1])
        dt = timestamps[i] - timestamps[i-1]
        velocities.append(dx / dt)
    return velocities

def calculate_acceleration(velocities, timestamps):
    accelerations = []
    for i in range(1, len(velocities)):
        dv = velocities[i] - velocities[i-1]
        dt = timestamps[i+1] - timestamps[i]
        accelerations.append(dv / dt)
    return accelerations

cap = cv2.VideoCapture(0)

while True:
    ret, frame = cap.read()
    if not ret:
        break
    image = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    results = hands.process(image)
    image = cv2.cvtColor(image, cv2.COLOR_RGB2BGR)

    if results.multi_hand_landmarks:
        for hand_landmarks in results.multi_hand_landmarks:
            mp_draw.draw_landmarks(image, hand_landmarks, mp_hands.HAND_CONNECTIONS)

            wrist = hand_landmarks.landmark[mp_hands.HandLandmark.WRIST]
            is_open = is_hand_open(hand_landmarks.landmark)

            now = time.time()
            if not is_open:
                if not recording:
                    positions = []
                    timestamps = []
                    recording = True
                positions.append([wrist.x, wrist.y])
                timestamps.append(now)
            elif is_open and recording:
                # 手が開いたタイミングで加速度と角度計算
                velocities = calculate_velocity(positions, timestamps)
                accelerations = calculate_acceleration(velocities, timestamps)

                if accelerations:
                    acc_magnitudes = [np.linalg.norm(a) for a in accelerations]
                    max_acc = max(acc_magnitudes)
                    cv2.putText(image, f'Max Accel: {max_acc:.3f}', (10, 50), cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)
                
                # 角度例: 手首->人差し指->親指 の角度
                index_tip = hand_landmarks.landmark[mp_hands.HandLandmark.INDEX_FINGER_TIP]
                thumb_tip = hand_landmarks.landmark[mp_hands.HandLandmark.THUMB_TIP]
                v1 = np.array([index_tip.x - wrist.x, index_tip.y - wrist.y])
                v2 = np.array([thumb_tip.x - wrist.x, thumb_tip.y - wrist.y])
                angle = np.degrees(np.arccos(np.dot(v1, v2) / (np.linalg.norm(v1) * np.linalg.norm(v2))))
                cv2.putText(image, f'Angle: {angle:.1f} deg', (10, 90), cv2.FONT_HERSHEY_SIMPLEX, 1, (255, 100, 100), 2)
                print(f'Angle: {angle:.1f}')
                print(f'Max Accel: {max_acc:.3f}')

                recording = False

    cv2.imshow("Hand Tracking", image)
    if cv2.waitKey(1) & 0xFF == 27:  # ESCで終了
        break

cap.release()
cv2.destroyAllWindows()

import cv2
import numpy as np
import json
import os
import socket
import urllib.request
import threading # ДОБАВЛЕНО: для параллельного авто-режима
import time      # ДОБАВЛЕНО: для задержек

CONFIG_FILE = 'hsv_config.json'
STREAM_URL = 'http://192.168.4.1/stream'

# --- ДОБАВЛЕНЫ ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ ---
auto_mode = False
current_cubes = 0

def load_hsv_config():
    default_config = {
        "h_min": 53, "h_max": 115,
        "s_min": 101, "s_max": 224,
        "v_min": 0, "v_max": 133
    }
    if os.path.exists(CONFIG_FILE):
        try:
            with open(CONFIG_FILE, 'r') as f:
                config = json.load(f)
                default_config.update(config)
        except Exception as e:
            print(f"Ошибка чтения файла настроек: {e}")
    return default_config

def save_hsv_config(config):
    try:
        with open(CONFIG_FILE, 'w') as f:
            json.dump(config, f)
    except Exception as e:
        print(f"Ошибка сохранения настроек: {e}")

def empty_callback(value):
    pass

def build_mask(hsv: np.ndarray, lower: np.ndarray, upper: np.ndarray) -> np.ndarray:
    mask = cv2.inRange(hsv, lower, upper)
    kernel = np.ones((5, 5), dtype=np.uint8)
    mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, kernel)
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, kernel)
    return mask

def get_cubes_count(area: float) -> int:
    if area < 1500:
        return 0
    elif area < 25000:
        return 1
    elif area < 35000:
        return 2
    else:
        return 3

def send_command(cmd: str) -> None:
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
            s.settimeout(0.5)
            s.connect(('192.168.4.1', 81))
            s.sendall((cmd + '\n').encode('utf-8'))
        print(f"Отправлена команда: {cmd}")
    except Exception as e:
        print(f"Ошибка отправки {cmd}: {e}")

# --- ДОБАВЛЕНА ФУНКЦИЯ АВТОМАТИЧЕСКОГО РЕЖИМА ---
def auto_routine():
    global auto_mode, current_cubes
    
    # 1. Едем до первого перекрестка
    send_command("INT")
    time.sleep(5.0) # ВРЕМЯ НАСТРАИВАЕТСЯ: ждем, пока робот физически доедет
    
    if not auto_mode: return
    
    # 2. Поворот вправо
    send_command("FWD")
    time.sleep(0.4)
    send_command("STOP")

    send_command("TR")
    time.sleep(2.0) # ВРЕМЯ НАСТРАИВАЕТСЯ: ждем завершения поворота
    
    if not auto_mode: return
    
    # 3. Отъезд назад на 300 мс
    send_command("BWD")
    time.sleep(0.3)
    send_command("STOP")
    
    # Основной цикл проверки кубиков
    while auto_mode:
        # 4. Ждем стабилизации камеры и полной остановки
        time.sleep(1.5) 
        if not auto_mode: break
        
        # 5. Считываем количество кубиков (из переменной, которую обновляет OpenCV)
        cubes = current_cubes
        print(f"[АВТО] Вижу кубиков: {cubes}")
        
        if cubes == 1 or cubes == 3:
            # Выбиваем кубик (1 сек вперед, 1 сек назад)
            send_command("FWD")
            time.sleep(2.0)
            send_command("BWD")
            time.sleep(2.0)
            send_command("STOP")
            
            # Едем к следующему перекрестку
            send_command("NXT")
            time.sleep(4.0) # ВРЕМЯ НАСТРАИВАЕТСЯ: время езды до след. перекрестка
            
        elif cubes == 0 or cubes == 2:
            # Пропускаем, едем к следующему
            send_command("NXT")
            time.sleep(4.0) # ВРЕМЯ НАСТРАИВАЕТСЯ

def main() -> None:
    global current_cubes, auto_mode

    print("Подключение к камере ESP32...")
    try:
        stream = urllib.request.urlopen(STREAM_URL, timeout=5)
        bytes_buffer = b''
    except Exception as e:
        print(f"Не удалось подключиться к ESP32-CAM. Проверь Wi-Fi! Ошибка: {e}")
        return

    config = load_hsv_config()

    cv2.namedWindow("HSV Controls")
    cv2.createTrackbar("H min", "HSV Controls", config["h_min"], 179, empty_callback)
    cv2.createTrackbar("H max", "HSV Controls", config["h_max"], 179, empty_callback)
    cv2.createTrackbar("S min", "HSV Controls", config["s_min"], 255, empty_callback)
    cv2.createTrackbar("S max", "HSV Controls", config["s_max"], 255, empty_callback)
    cv2.createTrackbar("V min", "HSV Controls", config["v_min"], 255, empty_callback)
    cv2.createTrackbar("V max", "HSV Controls", config["v_max"], 255, empty_callback)

    try:
        while True:
            bytes_buffer += stream.read(1024)
            a = bytes_buffer.find(b'\xff\xd8')
            b = bytes_buffer.find(b'\xff\xd9')
            
            if a != -1 and b != -1:
                jpg = bytes_buffer[a:b+2]
                bytes_buffer = bytes_buffer[b+2:]
                
                frame = cv2.imdecode(np.frombuffer(jpg, dtype=np.uint8), cv2.IMREAD_COLOR)
                if frame is None: continue

                h_min = cv2.getTrackbarPos("H min", "HSV Controls")
                h_max = cv2.getTrackbarPos("H max", "HSV Controls")
                s_min = cv2.getTrackbarPos("S min", "HSV Controls")
                s_max = cv2.getTrackbarPos("S max", "HSV Controls")
                v_min = cv2.getTrackbarPos("V min", "HSV Controls")
                v_max = cv2.getTrackbarPos("V max", "HSV Controls")

                lower = np.array([h_min, s_min, v_min], dtype=np.uint8)
                upper = np.array([h_max, s_max, v_max], dtype=np.uint8)

                hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)
                mask = build_mask(hsv, lower, upper)
                
                contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)

                if contours:
                    largest_contour = max(contours, key=cv2.contourArea)
                    area = cv2.contourArea(largest_contour)
                    current_cubes = get_cubes_count(area) # ОБНОВЛЯЕМ ГЛОБАЛЬНУЮ ПЕРЕМЕННУЮ

                    if current_cubes > 0:
                        x, y, width, height = cv2.boundingRect(largest_contour)
                        cv2.rectangle(frame, (x, y), (x + width, y + height), (0, 255, 255), 2)
                        cv2.putText(frame, f"CUBES: {current_cubes} (Area: {area:.0f})", (x, max(y - 10, 25)), cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 255, 0), 2)
                else:
                    current_cubes = 0 # Если нет зеленого цвета

                # Выводим статус режима на экран
                mode_text = "MODE: AUTO" if auto_mode else "MODE: MANUAL"
                color = (0, 0, 255) if auto_mode else (255, 0, 0)
                cv2.putText(frame, mode_text, (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.8, color, 2)

                cv2.imshow("ESP32-CAM View", frame)
                cv2.imshow("Mask", mask)
                
                # --- УПРАВЛЕНИЕ РЕЖИМАМИ ---
                key = cv2.waitKey(1) & 0xFF
                
                if key == 27: # ESC
                    new_config = {"h_min": h_min, "h_max": h_max, "s_min": s_min, "s_max": s_max, "v_min": v_min, "v_max": v_max}
                    save_hsv_config(new_config)
                    print("Настройки HSV сохранены в hsv_config.json!")
                    break
                
                # Переключение режимов по кнопке 'M'
                elif key == ord('m'):
                    auto_mode = not auto_mode
                    if auto_mode:
                        print("\n--- АВТОМАТИЧЕСКИЙ РЕЖИМ ВКЛЮЧЕН ---")
                        # Запускаем авто-алгоритм в фоновом потоке
                        threading.Thread(target=auto_routine, daemon=True).start()
                    else:
                        print("\n--- РУЧНОЙ РЕЖИМ ВКЛЮЧЕН ---")
                        send_command("STOP")
                
                # Ручные команды работают ТОЛЬКО если авто-режим ВЫКЛЮЧЕН
                elif not auto_mode:
                    if key == ord('w'):
                        send_command("FWD")
                    elif key == ord('s'):
                        send_command("BWD")
                    elif key == ord(' '):
                        send_command("STOP")
                    elif key == ord('i'):
                        send_command("INT")
                    elif key == ord('n'):
                        send_command("NXT")
                    elif key == ord('d'):
                        send_command("TR")
                    elif key == ord('a'):
                        send_command("TL")
                    
    finally:
        cv2.destroyAllWindows()

if __name__ == "__main__":
    main()

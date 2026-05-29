from ultralytics import YOLO
import cv2
import json
import socket
import threading
import time

# =========================
# LOAD YOLO MODEL
# =========================
model = YOLO("yolov8n.pt")

# =========================
# INPUT PIPELINE (READ FROM SHM)
# =========================
in_pipeline = (
    "shmsrc socket-path=/tmp/qgc_shm is-live=true do-timestamp=true ! "
    "video/x-raw,format=I420,width=1280,height=720,framerate=30/1 ! "
    "videoconvert ! "
    "video/x-raw,format=BGR ! "
    "appsink drop=true sync=false max-buffers=1"
)

# =========================
# VIDEO CAPTURE
# =========================
cap = cv2.VideoCapture(
    in_pipeline,
    cv2.CAP_GSTREAMER
)

if not cap.isOpened():
    print("ERROR: Cannot open SHM stream")
    exit()

print("SHM STREAM CONNECTED")

# =========================
# OUTPUT PIPELINE
# SEND TO QGC UDP 5600
# =========================
out_pipeline = (
    "appsrc ! "
    "videoconvert ! "
    "video/x-raw,format=I420 ! "
    "x264enc "
    "tune=zerolatency "
    "speed-preset=veryfast "
    "bitrate=8000 "
    "key-int-max=30 "
    "! h264parse ! "
    "rtph264pay config-interval=1 pt=96 ! "
    "udpsink host=127.0.0.1 port=5600 sync=false"
)

out = cv2.VideoWriter(
    out_pipeline,
    cv2.CAP_GSTREAMER,
    0,
    30,
    (1280, 720),
    True
)

# =========================
# COLORS  (BGR)
# =========================
COLOR_DEFAULT  = (235, 206, 135)   # Sky Blue  — all detections
COLOR_LOCKED   = (0,   0,   255)   # Red       — locked target
COLOR_CENTER   = (235, 206, 135)   # Sky Blue  — center dot
COLOR_CLICK    = (0,   255, 255)   # Yellow    — click indicator

# Top-right counter colors  (BGR)
COLOR_PERSON   = (0,   200, 255)   # Orange
COLOR_PHONE    = (255, 100, 200)   # Violet / Pink
COLOR_AIRPLANE = (50,  255, 150)   # Mint Green
COLOR_CLOCK    = (255, 230,  50)   # Electric Cyan

# =========================
# GLOBAL VARIABLES
# =========================
click_x = None
click_y = None

selected_target = None
target_locked   = False

# =========================
# UDP LISTENER
# =========================
def udp_listener():

    global click_x
    global click_y

    sock = socket.socket(
        socket.AF_INET,
        socket.SOCK_DGRAM
    )

    sock.bind(("0.0.0.0", 5005))

    print("UDP CLICK LISTENER STARTED")

    while True:

        data, addr = sock.recvfrom(1024)

        try:

            msg  = data.decode()
            x, y = msg.split(",")

            click_x = int(float(x))
            click_y = int(float(y))

            print(
                f"CLICK RECEIVED: "
                f"{click_x}, {click_y}"
            )

        except Exception as e:

            print("UDP ERROR:", e)

# =========================
# START UDP THREAD
# =========================
threading.Thread(
    target=udp_listener,
    daemon=True
).start()

# =========================
# MAIN LOOP
# =========================
while True:

    ret, frame = cap.read()

    if not ret:

        time.sleep(1)

        continue

    # =========================
    # YOLO DETECTION
    # =========================
    results = model(frame)

    detections = []

    # =========================
    # COUNTERS  (reset every frame — real-time live count)
    # =========================
    person_count   = 0
    phone_count    = 0
    airplane_count = 0
    clock_count    = 0

    # COPY CLICK
    current_click_x = click_x
    current_click_y = click_y

    # RESET CLICK
    click_x = None
    click_y = None

    # =========================
    # PROCESS DETECTIONS
    # =========================
    for box in results[0].boxes:

        is_this_locked = False

        x1, y1, x2, y2 = box.xyxy[0].tolist()

        x1 = int(x1)
        y1 = int(y1)
        x2 = int(x2)
        y2 = int(y2)

        cx = int((x1 + x2) / 2)
        cy = int((y1 + y2) / 2)

        cls  = int(box.cls[0])
        conf = float(box.conf[0])
        name = model.names[cls]

        # =========================
        # REAL-TIME OBJECT COUNTS
        # (each frame me fresh count — increase/decrease automatically)
        # =========================
        if name == "person":
            person_count += 1

        elif name == "cell phone":
            phone_count += 1

        elif name == "airplane":
            airplane_count += 1

        elif name == "clock":
            clock_count += 1

        # =========================
        # DEFAULT COLOR — SKY BLUE
        # =========================
        color = COLOR_DEFAULT

        # =========================
        # CLICK LOCK CHECK
        # =========================
        if (
            current_click_x is not None
            and
            current_click_y is not None
        ):

            dist_to_click = (
                (
                    (cx - current_click_x) ** 2
                    +
                    (cy - current_click_y) ** 2
                ) ** 0.5
            )

            if dist_to_click < 150:

                selected_target = {
                    "cx":    cx,
                    "cy":    cy,
                    "label": name
                }

                target_locked = True

                print(
                    f"TARGET LOCKED: "
                    f"{name}"
                )

                current_click_x = None
                current_click_y = None

        # =========================
        # TRACK LOCKED TARGET
        # =========================
        if (
            target_locked
            and
            selected_target is not None
        ):

            locked_cx = selected_target["cx"]
            locked_cy = selected_target["cy"]

            distance = (
                (
                    (cx - locked_cx) ** 2
                    +
                    (cy - locked_cy) ** 2
                ) ** 0.5
            )

            if (
                distance < 100
                and
                name == selected_target["label"]
            ):

                is_this_locked = True

                selected_target["cx"] = cx
                selected_target["cy"] = cy

                color = COLOR_LOCKED   # RED when locked

                cv2.putText(
                    frame,
                    "LOCKED",
                    (x1, y1 - 15),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.8,
                    COLOR_LOCKED,
                    2
                )

        # =========================
        # DRAW RECTANGLE
        # =========================
        cv2.rectangle(
            frame,
            (x1, y1),
            (x2, y2),
            color,
            2
        )

        # =========================
        # CENTER POINT
        # =========================
        cv2.circle(
            frame,
            (cx, cy),
            5,
            COLOR_CENTER,
            -1
        )

        # =========================
        # CLICK POINT
        # =========================
        if (
            current_click_x is not None
            and
            current_click_y is not None
        ):

            cv2.circle(
                frame,
                (current_click_x, current_click_y),
                15,
                COLOR_CLICK,
                3
            )

        # =========================
        # LABEL
        # =========================
        label = f"{name} {conf:.2f}"

        cv2.putText(
            frame,
            label,
            (x1, y1 - 5),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.5,
            color,
            2
        )

        # =========================
        # SAVE DETECTIONS
        # =========================
        detections.append({

            "x":  x1 / frame.shape[1],
            "y":  y1 / frame.shape[0],

            "w":  (x2 - x1) / frame.shape[1],
            "h":  (y2 - y1) / frame.shape[0],

            "cx": cx / frame.shape[1],
            "cy": cy / frame.shape[0],

            "label":  name,
            "conf":   round(conf, 2),

            "locked": is_this_locked
        })

    # =========================
    # DISPLAY COUNTS — TOP RIGHT
    # (live values — auto increase / decrease every frame)
    # =========================
    start_x = frame.shape[1] - 260

    cv2.putText(
        frame,
        f"Person   : {person_count}",
        (start_x, 40),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.8,
        COLOR_PERSON,      # Orange
        2
    )

    cv2.putText(
        frame,
        f"Cell Phone: {phone_count}",
        (start_x, 80),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.8,
        COLOR_PHONE,       # Violet/Pink
        2
    )

    cv2.putText(
        frame,
        f"Airplane : {airplane_count}",
        (start_x, 120),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.8,
        COLOR_AIRPLANE,    # Mint Green
        2
    )

    cv2.putText(
        frame,
        f"Clock    : {clock_count}",
        (start_x, 160),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.8,
        COLOR_CLOCK,       # Electric Cyan
        2
    )

    # =========================
    # SAVE JSON
    # =========================
    with open(
        "/home/vinit/detections.json",
        "w"
    ) as f:

        json.dump(
            detections,
            f
        )

    # =========================
    # SEND FRAME TO QGC
    # =========================
    out.write(frame)

# =========================
# CLEANUP
# =========================
cap.release()
out.release()
cv2.destroyAllWindows()

#!/usr/bin/env python3
import subprocess, time

DEV_SER = "/dev/ttyACM0"
W, H = 1280, 720
X0, X1 = 375, 425
Y0, Y1 = 265, 385

def send_cmd(cmd):
    with open(DEV_SER, "wb", buffering=0) as f:
        f.write((cmd + "\n").encode())

def read_profs(proc, n):
    frame_bytes = W * H
    profs = []
    for _ in range(n):
        buf = proc.stdout.read(frame_bytes)
        if len(buf) < frame_bytes:
            break
        profs.append([sum(buf[y*W+X0:y*W+X1])/(X1-X0) for y in range(Y0, Y1)])
    return profs

def tear_velocity(proc, t_us):
    send_cmd(f"T={t_us}")
    read_profs(proc, 6)
    # Grab 30 frames (1.0s at 30fps)
    profs = read_profs(proc, 30)
    # Find strongest horizontal edge y in each frame (skipping top/bottom 6px)
    ys = []
    for p in profs:
        best_y, best_g = 0, 0.0
        for y in range(6, len(p) - 6):
            g = abs((p[y+2] + p[y+3]) - (p[y-2] + p[y-3]))
            if g > best_g:
                best_g, best_y = g, y
        if best_g > 25.0:
            ys.append((len(ys), best_y, best_g))
    # Compute wrapped median frame-to-frame step dy (in pixels/frame)
    steps = []
    span = len(profs[0])
    for i in range(1, len(ys)):
        if ys[i][0] == ys[i-1][0] + 1:
            dy = ys[i][1] - ys[i-1][1]
            if dy > span // 2: dy -= span
            if dy < -span // 2: dy += span
            if abs(dy) < 25:
                steps.append(dy)
    if not steps:
        return 0.0, len(ys)
    steps.sort()
    med = steps[len(steps)//2]
    mean = sum(steps)/len(steps)
    return mean, len(steps)

proc = subprocess.Popen(
    ["ffmpeg", "-loglevel", "error", "-f", "v4l2", "-input_format", "mjpeg",
     "-video_size", f"{W}x{H}", "-framerate", "30", "-i", "/dev/video0",
     "-f", "rawvideo", "-pix_fmt", "gray", "-"],
    stdout=subprocess.PIPE
)

try:
    read_profs(proc, 12)
    for t in [7000, 7020, 7040, 7050, 7060, 7070, 7080, 7100]:
        vel, cnt = tear_velocity(proc, t)
        print(f"T={t} us | tear_vel={vel:+6.2f} px/frame (n={cnt})")
    send_cmd("T=6963")
finally:
    proc.terminate()
    proc.wait()

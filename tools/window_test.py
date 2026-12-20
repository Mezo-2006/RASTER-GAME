# Drives the REAL window with Windows messages: resize, click, keys, drag, screenshot.
# Needs pywin32 and pillow.  Usage: python tools/window_test.py <full path to RASTER.exe> <output folder>
# The output folder must be new or empty.
import ctypes, os, subprocess, sys, time
import win32con, win32gui
from PIL import Image
ctypes.windll.user32.SetProcessDPIAware()
exe, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
assert not os.listdir(out), 'output folder must be empty'
p = subprocess.Popen([exe, "--fps-log", os.path.join(out, "fps.txt")], cwd=out)
hwnd = 0
for _ in range(100):
    time.sleep(0.1); hwnd = win32gui.FindWindow(None, "RASTER: Draw to Survive")
    if hwnd: break
assert hwnd, "window not found"
time.sleep(1.0)
post = lambda m, w, l: (win32gui.PostMessage(hwnd, m, w, l), time.sleep(0.06))
def client(): r = win32gui.GetClientRect(hwnd); return r[2], r[3]
def at(wx, wy):  # world -> client pixels (same letterbox rule as the game)
    w, h = client(); s = min(w/1280, h/720); ox = (w-1280*s)/2; oy = (h-720*s)/2
    return (int(oy + (720-wy)*s) << 16) | int(ox + wx*s)
def move(x, y, held=0): post(win32con.WM_MOUSEMOVE, held, at(x, y))
def down(x, y): move(x, y); post(win32con.WM_LBUTTONDOWN, 1, at(x, y))
def up(x, y): post(win32con.WM_LBUTTONUP, 0, at(x, y))
def click(x, y): down(x, y); up(x, y)
def key(vk): post(win32con.WM_KEYDOWN, vk, 1); time.sleep(0.08); post(win32con.WM_KEYUP, vk, 0xC0000001)
def shot(): key(win32con.VK_F12); time.sleep(0.4)
def resize(w, h):
    win32gui.SetWindowPos(hwnd, 0, 40, 20, w, h, win32con.SWP_NOZORDER); time.sleep(0.8); print("client", client())

resize(900, 900)                 # tall window -> bars above and below
click(640, 326)                  # START GAME
time.sleep(0.5)
click(214, 396)                  # CAMPAIGN
time.sleep(3.0)
shot()                           # screenshot_1
key(ord('2'))
down(640, 100); move(640, 250, 1); up(640, 250)  # shield around the core
key(ord('1'))
down(150, 500); move(1100, 500, 1)
time.sleep(0.2); shot()          # screenshot_2: laser preview
up(1100, 500); time.sleep(0.05)
resize(1400, 600)                # wide window -> bars left and right
key(ord('3'))
click(200, 200); click(300, 500); move(800, 450)
time.sleep(0.3); shot()          # screenshot_3: two points placed + preview
click(800, 450); click(1000, 600)
time.sleep(0.4); shot()          # screenshot_4: missile in flight
key(ord('P')); time.sleep(0.6); shot()   # screenshot_5: paused
resize(1296, 759); time.sleep(0.3)
key(ord('P')); time.sleep(6.0)
win32gui.PostMessage(hwnd, win32con.WM_CLOSE, 0, 0)
print("exit code", p.wait(timeout=20))
for f in sorted(os.listdir(out)):
    if f.endswith(".bmp"):
        im = Image.open(os.path.join(out, f)); im.save(os.path.join(out, f[:-4] + ".png")); print(f, im.size)
print(open(os.path.join(out, "fps.txt")).read())

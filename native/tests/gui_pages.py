# gui_pages.py - clicks the editor's page tabs in the X display it runs in and checks that the lit tab follows
# (gui_test.sh pages). The editor fills the root window's top left corner at `zoom`; tab centres in layout pixels.
#   gui_pages.py ZOOM
# Exit 0: every click switched the page; 1: a click did not; 77: no Pillow (skipped).
import ctypes, sys, time
from ctypes import c_int, c_long, c_uint, c_ulong, c_void_p, byref, POINTER, Structure, Union

try:
    from PIL import ImageGrab
except ImportError:
    print("Pillow not installed: skipped")
    sys.exit(77)

X = ctypes.CDLL("libX11.so.6")
X.XOpenDisplay.restype = c_void_p
X.XDefaultRootWindow.restype = c_ulong
X.XDefaultRootWindow.argtypes = [c_void_p]


class XButtonEvent(Structure):
    _fields_ = [("type", c_int), ("serial", c_ulong), ("send_event", c_int), ("display", c_void_p),
                ("window", c_ulong), ("root", c_ulong), ("subwindow", c_ulong), ("time", c_ulong), ("x", c_int),
                ("y", c_int), ("x_root", c_int), ("y_root", c_int), ("state", c_uint), ("button", c_uint),
                ("same_screen", c_int)]


class XEvent(Union):
    _fields_ = [("xbutton", XButtonEvent), ("pad", c_long * 24)]


X.XTranslateCoordinates.argtypes = [c_void_p, c_ulong, c_ulong, c_int, c_int, POINTER(c_int), POINTER(c_int),
                                    POINTER(c_ulong)]
X.XSendEvent.argtypes = [c_void_p, c_ulong, c_int, c_long, POINTER(XEvent)]
dpy = X.XOpenDisplay(None)
root = X.XDefaultRootWindow(dpy)


def click(x, y):
    """A left click on the deepest window at the root position."""
    w = root
    while True:
        child, nx, ny = c_ulong(0), c_int(), c_int()
        X.XTranslateCoordinates(dpy, root, w, x, y, byref(nx), byref(ny), byref(child))
        if not child.value:
            break
        w = child.value
    for typ, state, mask in ((4, 0, 0x4), (5, 0x100, 0x8)):  # ButtonPress, ButtonRelease
        e = XEvent()
        b = e.xbutton
        b.type, b.display, b.window, b.root, b.x, b.y = typ, dpy, w, root, nx.value, ny.value
        b.x_root, b.y_root, b.state, b.button, b.same_screen = x, y, state, 1, 1
        X.XSendEvent(dpy, w, 1, mask, byref(e))
        X.XFlush(dpy)
        time.sleep(0.05)


def lit_tab(zoom):
    """The layout x of the accent-coloured tab's middle, or None."""
    im = ImageGrab.grab(xdisplay=None).convert("RGB")
    y = int(24 * zoom)
    xs = [x for x in range(int(200 * zoom), min(im.width, int(900 * zoom)))
          if im.getpixel((x, y))[0] > 200 and im.getpixel((x, y))[2] < 120]
    return (xs[0] + xs[-1]) / 2 / zoom if xs else None


zoom = float(sys.argv[1])
tabs = [370, 432, 495, 558, 620, 245, 370, 432]  # Osc, Filter, LFO, Matrix, Arp, Easy, Osc, Filter
bad = []
for i, t in enumerate(tabs):
    click(int(t * zoom), int(24 * zoom))
    time.sleep(0.7)
    got = lit_tab(zoom)
    print("click", i + 1, "tab at", t, "-> lit tab at", got)
    if got is None or abs(got - t) > 8:
        bad.append(i + 1)
if bad:
    print("FAIL: the page did not follow click(s)", bad)
    sys.exit(1)

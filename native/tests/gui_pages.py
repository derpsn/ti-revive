# gui_pages.py - clicks the editor's page tabs in the X display it runs in and checks that the lit tab follows
# (gui_test.sh pages). The editor fills the root window's top left corner at `zoom`; tab centres in layout pixels.
#   gui_pages.py ZOOM
#   gui_pages.py skin   the skin switched live in the Options window and back (gui_test.sh skin; editor at 100 %)
#   gui_pages.py look original|modern   the look the editor shows now
#   gui_pages.py grip   the resize grip dragged from the corner of the editor at 100 % to 1359/769 (gui_test.sh grip)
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


def deepest(x, y):
    """The deepest window at the root position and the position in it."""
    w = root
    while True:
        child, nx, ny = c_ulong(0), c_int(), c_int()
        X.XTranslateCoordinates(dpy, root, w, x, y, byref(nx), byref(ny), byref(child))
        if not child.value:
            return w, nx, ny
        w = child.value


def click(x, y, steps=((4, 0, 0x4), (5, 0x100, 0x8)), w=None):
    """A left click on the deepest window at the root position (`steps`: the events, type, state, mask; `w`: this
    window instead, as the one holding the pointer grab gets a drag's events outside it)."""
    if w is None:
        w, nx, ny = deepest(x, y)
    else:
        nx, ny, child = c_int(), c_int(), c_ulong(0)
        X.XTranslateCoordinates(dpy, root, w, x, y, byref(nx), byref(ny), byref(child))
    for typ, state, mask in steps:  # ButtonPress, ButtonRelease; MotionNotify with button 1 held (grip)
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
    # a fill, not the coloured edge of a letter (subpixel smoothing gives light text single reddish pixels)
    xs = [x for x in xs if {x + 1, x + 2, x + 3} <= set(xs) or {x - 1, x - 2, x - 3} <= set(xs)]
    return (xs[0] + xs[-1]) / 2 / zoom if xs else None


def skin_switch():
    """? > TI Revive Options... > Skin: Modern, then Original again. Each choice replaces the editor's view from its
    own timers (VirusEditor::rebuild_view) and opens the Options window again in the new look: its title bar is
    grey in the original look and near black in the Modern one. Places in the 907 x 513 layout."""
    steps = [((870, 488), None, "the ? key"), ((957, 610), "original", "TI Revive Options..."),
             ((389, 159), None, "the Skin list"), ((397, 206), "modern", "Modern"),
             ((389, 159), None, "the Skin list"), ((397, 184), "original", "Original")]
    for (x, y), want, what in steps:
        click(x, y)
        time.sleep(1.0)
        bar = ImageGrab.grab(xdisplay=None).convert("RGB").getpixel((400, 99))
        print("click", what, "-> title bar", bar)
        if want and not (max(bar) < 50 if want == "modern" else 70 < bar[0] < 110):
            print("FAIL: after", what, "the Options window is not there in the", want, "look")
            sys.exit(1)


def grip():
    """Press in the grip, move in steps with the button held, release: the window grows with the mouse."""
    w = deepest(905, 511)[0]
    click(905, 511, ((4, 0, 0x4),), w)
    for i in range(1, 11):
        click(int(905 + 45.4 * i), int(511 + 25.8 * i), ((6, 0x100, 0x40 | 0x100 | 0x2000),), w)
        time.sleep(0.1)
    click(1359, 769, ((5, 0x100, 0x8),), w)


if sys.argv[1] == "grip":
    grip()
    sys.exit(0)
if sys.argv[1] == "skin":
    skin_switch()
    sys.exit(0)
if sys.argv[1] == "look":  # look original|modern: which skin the editor shows (the bottom bar's left end)
    bar = ImageGrab.grab(xdisplay=None).convert("RGB").getpixel((50, 480))
    print("look: bottom bar", bar, "wanted", sys.argv[2])
    sys.exit(0 if (max(bar) < 70) == (sys.argv[2] == "modern") else 1)
zoom = float(sys.argv[1])
tabs = [376, 438, 500, 562, 624, 252, 376, 438]  # Osc, Filter, LFO, Matrix, Arp, Easy, Osc, Filter (62 px apart)
# ... and a tab answers in its whole column of the tab bar, not only on its face (user 2026-12-11 round 4: a click
# between the bar's edge and the lit face did nothing): the bar is y 10..40, the faces y 14..35, Easy's from x 221
# (346.5: beside the divider between Browser and Osc, which takes no click itself)
edge = [(500, 11.5, 500), (562, 38, 562), (218, 24, 252), (438, 38, 438), (346.5, 24, 376)]  # x, y, the lit tab
bad = []
for i, (x, y, t) in enumerate([(t, 24, t) for t in tabs] + edge):
    click(int(x * zoom), int(y * zoom))
    time.sleep(0.7)
    got = lit_tab(zoom)
    print("click", i + 1, "at", (x, y), "tab at", t, "-> lit tab at", got)
    if got is None or abs(got - t) > 8:
        bad.append(i + 1)
if bad:
    print("FAIL: the page did not follow click(s)", bad)
    sys.exit(1)

/* focus <окно> — вывести окно вперёд, как это делает панель задач */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdlib.h>
int main(int c, char **v) { Display *d = XOpenDisplay(0); if (!d || c < 2) return 1; Window w = strtoul(v[1], 0, 0), q = XCreateSimpleWindow(d, DefaultRootWindow(d), 0, 0, 1, 1, 0, 0, 0); XEvent e = {0}, t;
  XSelectInput(d, q, PropertyChangeMask); XChangeProperty(d, q, XInternAtom(d, "T", 0), XA_STRING, 8, PropModeReplace, (void *)"", 0); XWindowEvent(d, q, PropertyChangeMask, &t);   /* время сервера: без него оболочка только мигает «окно готово» */
  e.xclient.type = ClientMessage; e.xclient.window = w; e.xclient.message_type = XInternAtom(d, "_NET_ACTIVE_WINDOW", 0); e.xclient.format = 32; e.xclient.data.l[0] = 2; e.xclient.data.l[1] = t.xproperty.time;
  XSendEvent(d, DefaultRootWindow(d), 0, SubstructureRedirectMask | SubstructureNotifyMask, &e); XSync(d, 0); return 0; }

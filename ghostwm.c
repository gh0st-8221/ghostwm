
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/dpms.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <signal.h>
#include <pwd.h>
#include <poll.h>
#include <math.h>
#include <errno.h>

#define MAX_CLIENTS 1024
#define MAX_MONITORS 32
#define MAX_WS 9
#define MAX_KEYS 256
#define MAX_AUTOSTART 64

typedef struct Monitor Monitor;
typedef struct Client Client;

struct Client {
    Window win;
    Monitor *mon;
    int ws;
    int x, y, w, h;
    int fullscreen;
    int minimized;
    int mapped;
    int ignore_unmap;
    unsigned long focus_time;
};

struct Monitor {
    char name[64];
    int x, y, w, h;
    int ws;
    Client *selected[MAX_WS];
};

struct KeyBinding {
    unsigned int mod;
    KeySym key;
    char *cmd;
};

static Display *dpy;
static Window root;
static int screen;

static Atom wm_delete;
static Atom wm_protocols;
static Atom net_wm_name;
static Atom utf8_string;
static Atom net_wm_state;
static Atom net_wm_fullscreen;

static Monitor *mons[MAX_MONITORS];
static Client *clients[MAX_CLIENTS];
static int nmons;
static int nclients;

static Client *focused;

static struct KeyBinding keys[MAX_KEYS];
static int keys_count;

static char *autostart[MAX_AUTOSTART];
static int autostart_count;

static int border_width = 1;
static unsigned long color_bg = 0x000000;
static unsigned long color_fg = 0xffffff;
static unsigned long color_border = 0x303030;
static unsigned long color_focus = 0x0000ff;

static int default_width = 1920;
static int default_height = 1080;
static int nws = 4;
static int sleep_timeout;

static char setup_cmd[1024];
static char default_mon[64];
static char order_cfg[256];

static unsigned long focus_counter;
static int rr_event_base;
static volatile sig_atomic_t reload_requested;

static void layout(Monitor *m);
static void set_focus(Client *c);
static void switch_ws(Monitor *m, int ws);

static int clampi(int v, int lo, int hi) {
    if (hi < lo) hi = lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) e--;
    *e = '\0';
    return s;
}

static void parse_key(const char *str, const char *cmd) {
    if (keys_count >= MAX_KEYS) return;

    char buf[128];
    snprintf(buf, sizeof(buf), "%s", str);

    char *tokens[8];
    int count = 0;
    char *save = NULL;

    for (char *t = strtok_r(buf, "+", &save);
         t && count < 8;
         t = strtok_r(NULL, "+", &save)) {
        tokens[count++] = trim(t);
    }

    if (!count) return;

    unsigned int mod = 0;

    for (int i = 0; i < count - 1; i++) {
        if (!strcmp(tokens[i], "Mod4") || !strcmp(tokens[i], "Super"))
            mod |= Mod4Mask;
        else if (!strcmp(tokens[i], "Mod1") || !strcmp(tokens[i], "Alt"))
            mod |= Mod1Mask;
        else if (!strcmp(tokens[i], "Shift"))
            mod |= ShiftMask;
        else if (!strcmp(tokens[i], "Control") || !strcmp(tokens[i], "Ctrl"))
            mod |= ControlMask;
    }

    char key[64];
    snprintf(key, sizeof(key), "%s", tokens[count - 1]);

    if (strlen(key) == 1)
        key[0] = (char)tolower((unsigned char)key[0]);

    KeySym sym = XStringToKeysym(key);

    if (sym == NoSymbol && strlen(key) == 1)
        sym = (KeySym)key[0];

    if (sym == NoSymbol) return;

    keys[keys_count].mod = mod;
    keys[keys_count].key = sym;
    keys[keys_count].cmd = strdup(cmd);
    keys_count++;
}

static void load_config(void) {
    for (int i = 0; i < keys_count; i++)
        free(keys[i].cmd);

    keys_count = 0;

    for (int i = 0; i < autostart_count; i++)
        free(autostart[i]);

    autostart_count = 0;

    setup_cmd[0] = '\0';
    default_mon[0] = '\0';
    order_cfg[0] = '\0';
    sleep_timeout = 0;

    const char *home = getenv("HOME");

    if (!home) {
        struct passwd *pw = getpwuid(getuid());
        if (pw) home = pw->pw_dir;
    }

    if (!home) return;

    char path[1024];
    snprintf(path, sizeof(path),
             "%s/.config/ghostwm/config.toml", home);

    FILE *fp = fopen(path, "r");

    if (!fp) {
        parse_key("Mod4+f", "fullscreen");
        parse_key("Mod4+j", "focus-next");
        parse_key("Mod4+k", "focus-prev");
        return;
    }

    char line[2048];
    char section[64] = "";

    while (fgets(line, sizeof(line), fp)) {
        char *s = trim(line);

        if (!*s || *s == '#') continue;

        if (*s == '[') {
            char *end = strchr(s, ']');
            if (end) {
                *end = '\0';
                snprintf(section, sizeof(section), "%s", trim(s + 1));
            }
            continue;
        }

        char *eq = strchr(s, '=');
        if (!eq) continue;

        *eq = '\0';

        char *key = trim(s);
        char *val = trim(eq + 1);

        size_t len = strlen(val);
        int quoted = len >= 2 &&
            ((val[0] == '"' && val[len - 1] == '"') ||
             (val[0] == '\'' && val[len - 1] == '\''));

        if (quoted) {
            val[len - 1] = '\0';
            val++;
        }

        if (!strcmp(section, "general")) {
            if (!strcmp(key, "border_width"))
                border_width = clampi(atoi(val), 0, 20);
            else if (!strcmp(key, "default_width"))
                default_width = clampi(atoi(val), 100, 16000);
            else if (!strcmp(key, "default_height"))
                default_height = clampi(atoi(val), 100, 16000);
            else if (!strcmp(key, "workspaces"))
                nws = clampi(atoi(val), 1, MAX_WS);
            else if (!strcmp(key, "sleep_timeout"))
                sleep_timeout = clampi(atoi(val), 0, 86400);
        }

        if (!strcmp(section, "colors") && quoted) {
            if (!strcmp(key, "bg"))
                color_bg = strtoul(val, NULL, 0);
            else if (!strcmp(key, "fg"))
                color_fg = strtoul(val, NULL, 0);
            else if (!strcmp(key, "border"))
                color_border = strtoul(val, NULL, 0);
            else if (!strcmp(key, "focus"))
                color_focus = strtoul(val, NULL, 0);
        }

        if (!strcmp(section, "monitors") && quoted) {
            if (!strcmp(key, "setup"))
                snprintf(setup_cmd, sizeof(setup_cmd), "%s", val);
            else if (!strcmp(key, "default"))
                snprintf(default_mon, sizeof(default_mon), "%.63s", val);
            else if (!strcmp(key, "order"))
                snprintf(order_cfg, sizeof(order_cfg), "%.255s", val);
        }

        if (!strcmp(section, "autostart") && quoted &&
            !strcmp(key, "cmd") &&
            autostart_count < MAX_AUTOSTART) {
            autostart[autostart_count++] = strdup(val);
        }

        if (!strcmp(section, "keys") && quoted)
            parse_key(key, val);
    }

    fclose(fp);

    parse_key("Mod4+f", "fullscreen");
}

static void spawn(const char *cmd) {
    if (fork() == 0) {
        setsid();
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(1);
    }
}

static void run_autostart(void) {
    for (int i = 0; i < autostart_count; i++)
        spawn(autostart[i]);
}

static Monitor *mon_at(int x, int y) {
    Monitor *best = mons[0];
    long best_distance = -1;

    for (int i = 0; i < nmons; i++) {
        Monitor *m = mons[i];

        int dx = x < m->x ? m->x - x :
            (x >= m->x + m->w ? x - m->x - m->w + 1 : 0);

        int dy = y < m->y ? m->y - y :
            (y >= m->y + m->h ? y - m->y - m->h + 1 : 0);

        long distance = (long)dx * dx + (long)dy * dy;

        if (!distance) return m;

        if (best_distance < 0 || distance < best_distance) {
            best_distance = distance;
            best = m;
        }
    }

    return best;
}

static Monitor *cur_mon(void) {
    Window a, b;
    int x, y, wx, wy;
    unsigned int mask;

    if (!XQueryPointer(dpy, root, &a, &b, &x, &y,
                       &wx, &wy, &mask))
        return mons[0];

    return mon_at(x, y);
}

static int mon_index(Monitor *m) {
    for (int i = 0; i < nmons; i++)
        if (mons[i] == m) return i;

    return 0;
}

static Monitor *neighbor(Monitor *m, int dir) {
    double mx = m->x + m->w / 2.0;
    double my = m->y + m->h / 2.0;

    Monitor *best = NULL;
    double best_score = 0;

    for (int i = 0; i < nmons; i++) {
        Monitor *o = mons[i];
        if (o == m) continue;

        double dx = o->x + o->w / 2.0 - mx;
        double dy = o->y + o->h / 2.0 - my;

        double primary, secondary;

        if (dir == 0) {
            primary = -dx;
            secondary = fabs(dy);
        } else if (dir == 1) {
            primary = dx;
            secondary = fabs(dy);
        } else if (dir == 2) {
            primary = -dy;
            secondary = fabs(dx);
        } else {
            primary = dy;
            secondary = fabs(dx);
        }

        if (primary <= 0.5) continue;

        double score = primary + 2.0 * secondary;

        if (!best || score < best_score) {
            best = o;
            best_score = score;
        }
    }

    return best;
}

static Monitor *mon_target(Monitor *m, const char *arg) {
    int idx = mon_index(m);

    if (!strcmp(arg, "left")) return neighbor(m, 0);
    if (!strcmp(arg, "right")) return neighbor(m, 1);
    if (!strcmp(arg, "up")) return neighbor(m, 2);
    if (!strcmp(arg, "down")) return neighbor(m, 3);

    if (!strcmp(arg, "next"))
        return mons[(idx + 1) % nmons];

    if (!strcmp(arg, "prev"))
        return mons[(idx + nmons - 1) % nmons];

    int w, h;

    if (sscanf(arg, "%dx%d", &w, &h) == 2) {
        for (int i = 0; i < nmons; i++)
            if (mons[i]->w == w && mons[i]->h == h)
                return mons[i];

        return NULL;
    }

    for (int i = 0; i < nmons; i++)
        if (!strcmp(mons[i]->name, arg))
            return mons[i];

    int n = atoi(arg);

    return n >= 1 && n <= nmons ? mons[n - 1] : NULL;
}

static Client *find_client(Window w) {
    for (int i = 0; i < nclients; i++)
        if (clients[i]->win == w)
            return clients[i];

    return NULL;
}

static int visible(Client *c) {
    return c->mon->ws == c->ws && !c->minimized;
}

static Client *fallback_client(Monitor *m) {
    Client *selected = m->selected[m->ws];

    if (selected && selected->mon == m && visible(selected))
        return selected;

    Client *best = NULL;

    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        if (c->mon == m && visible(c) &&
            (!best || c->focus_time > best->focus_time))
            best = c;
    }

    return best;
}

static int client_count(Monitor *m) {
    int n = 0;

    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        if (c->mon == m && visible(c) && !c->fullscreen)
            n++;
    }

    return n;
}

static void place(Client *c) {
    XMoveResizeWindow(dpy, c->win,
                      c->x, c->y,
                      (unsigned int)c->w,
                      (unsigned int)c->h);

    XSetWindowBorderWidth(dpy, c->win,
                          c->fullscreen ? 0 : border_width);
}

static void tile(Monitor *m) {
    Client *list[MAX_CLIENTS];
    int n = 0;

    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        if (c->mon == m && visible(c) && !c->fullscreen)
            list[n++] = c;
    }

    if (!n) return;

    int bw = border_width * 2;
    int master_w = n > 1 ? m->w / 2 : m->w;

    for (int i = 0; i < n; i++) {
        Client *c = list[i];

        if (n == 1) {
            c->x = m->x;
            c->y = m->y;
            c->w = m->w - bw;
            c->h = m->h - bw;
        } else if (i == 0) {
            c->x = m->x;
            c->y = m->y;
            c->w = master_w - bw;
            c->h = m->h - bw;
        } else {
            int stack_count = n - 1;
            int stack_h = m->h / stack_count;

            c->x = m->x + master_w;
            c->y = m->y + (i - 1) * stack_h;
            c->w = m->w - master_w - bw;
            c->h = stack_h - bw;

            if (i == n - 1)
                c->h = m->h - (i - 1) * stack_h - bw;
        }

        c->w = c->w > 1 ? c->w : 1;
        c->h = c->h > 1 ? c->h : 1;

        place(c);
    }
}

static void layout(Monitor *m) {
    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        if (c->mon != m) continue;

        if (!visible(c)) {
            if (c->mapped) {
                c->ignore_unmap++;
                XUnmapWindow(dpy, c->win);
                c->mapped = 0;
            }
        } else if (!c->mapped) {
            XMapWindow(dpy, c->win);
            c->mapped = 1;
        }
    }

    tile(m);

    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        if (c->mon != m || !visible(c) || !c->fullscreen)
            continue;

        c->x = m->x;
        c->y = m->y;
        c->w = m->w;
        c->h = m->h;

        place(c);
        XRaiseWindow(dpy, c->win);
    }
}

static void set_focus(Client *c) {
    if (focused && focused != c)
        XSetWindowBorder(dpy, focused->win, color_border);

    focused = c;

    if (!c) {
        XSetInputFocus(dpy, PointerRoot,
                       RevertToPointerRoot, CurrentTime);
        return;
    }

    XSetInputFocus(dpy, c->win,
                   RevertToPointerRoot, CurrentTime);

    XSetWindowBorder(dpy, c->win, color_focus);

    c->focus_time = ++focus_counter;
    c->mon->selected[c->ws] = c;
}

static void activate(Client *c) {
    if (!c) return;

    Monitor *m = c->mon;

    if (c->ws != m->ws)
        switch_ws(m, c->ws);

    c->minimized = 0;

    layout(m);
    set_focus(c);
    XRaiseWindow(dpy, c->win);

    XWarpPointer(dpy, None, root, 0, 0, 0, 0,
                 c->x + c->w / 2,
                 c->y + c->h / 2);
}

static void switch_ws(Monitor *m, int ws) {
    if (ws < 0 || ws >= nws || m->ws == ws)
        return;

    m->ws = ws;
    layout(m);

    Client *c = fallback_client(m);
    set_focus(c);

    if (c) {
        XWarpPointer(dpy, None, root, 0, 0, 0, 0,
                     c->x + c->w / 2,
                     c->y + c->h / 2);
    }
}

static Client *current_client(Monitor *m) {
    if (focused && focused->mon == m && visible(focused))
        return focused;

    return fallback_client(m);
}

static void focus_cycle(int direction) {
    Monitor *m = cur_mon();
    Client *list[MAX_CLIENTS];
    int n = 0;
    int current = -1;

    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        if (c->mon != m || !visible(c))
            continue;

        list[n] = c;

        if (c == focused)
            current = n;

        n++;
    }

    if (!n) return;

    int next = current < 0 ? 0 :
        (current + direction + n) % n;

    activate(list[next]);
}

static void focus_dir(int dir) {
    Monitor *m = cur_mon();
    Client *c = current_client(m);

    if (!c) return;

    double cx = c->x + c->w / 2.0;
    double cy = c->y + c->h / 2.0;

    Client *best = NULL;
    double best_score = 0;

    for (int i = 0; i < nclients; i++) {
        Client *o = clients[i];

        if (o == c || o->mon != m || !visible(o))
            continue;

        double dx = o->x + o->w / 2.0 - cx;
        double dy = o->y + o->h / 2.0 - cy;

        double primary, secondary;

        if (dir == 0) {
            primary = -dx;
            secondary = fabs(dy);
        } else if (dir == 1) {
            primary = dx;
            secondary = fabs(dy);
        } else if (dir == 2) {
            primary = -dy;
            secondary = fabs(dx);
        } else {
            primary = dy;
            secondary = fabs(dx);
        }

        if (primary <= 0.5) continue;

        double score = primary + 2.0 * secondary;

        if (!best || score < best_score) {
            best = o;
            best_score = score;
        }
    }

    if (best) {
        activate(best);
        return;
    }

    Monitor *next = neighbor(m, dir);

    if (next) {
        XWarpPointer(dpy, None, root, 0, 0, 0, 0,
                     next->x + next->w / 2,
                     next->y + next->h / 2);

        set_focus(fallback_client(next));
    }
}

static void move_client(Client *c, int direction) {
    if (!c || !c->mon) return;

    Monitor *m = c->mon;
    int idx = -1;
    int target = -1;

    for (int i = 0; i < nclients; i++) {
        if (clients[i] == c) idx = i;
    }

    if (idx < 0) return;

    double cx = c->x + c->w / 2.0;
    double cy = c->y + c->h / 2.0;
    double best_score = 0;

    for (int i = 0; i < nclients; i++) {
        Client *o = clients[i];

        if (o == c || o->mon != m || !visible(o))
            continue;

        double dx = o->x + o->w / 2.0 - cx;
        double dy = o->y + o->h / 2.0 - cy;

        double primary, secondary;

        if (direction == 0) {
            primary = -dx;
            secondary = fabs(dy);
        } else if (direction == 1) {
            primary = dx;
            secondary = fabs(dy);
        } else if (direction == 2) {
            primary = -dy;
            secondary = fabs(dx);
        } else {
            primary = dy;
            secondary = fabs(dx);
        }

        if (primary <= 0.5) continue;

        double score = primary + 2.0 * secondary;

        if (target < 0 || score < best_score) {
            target = i;
            best_score = score;
        }
    }

    if (target >= 0) {
        Client *tmp = clients[idx];
        clients[idx] = clients[target];
        clients[target] = tmp;

        layout(m);
        set_focus(c);
        return;
    }

    Monitor *next = neighbor(m, direction);

    if (!next) return;

    c->mon = next;
    c->ws = next->ws;

    layout(m);
    layout(next);
    set_focus(c);
}

static void toggle_minimize(Client *c) {
    if (!c) return;

    Monitor *m = c->mon;
    c->minimized = !c->minimized;

    layout(m);

    if (c->minimized) {
        if (focused == c)
            set_focus(fallback_client(m));
    } else {
        activate(c);
    }
}

static void set_fullscreen(Client *c, int on) {
    if (!c || c->fullscreen == on)
        return;

    c->fullscreen = on;

    if (on) {
        XChangeProperty(dpy, c->win,
                        net_wm_state, XA_ATOM, 32,
                        PropModeReplace,
                        (unsigned char *)&net_wm_fullscreen, 1);
    } else {
        XDeleteProperty(dpy, c->win, net_wm_state);
    }

    layout(c->mon);
}

static void send_event(Window w, Atom protocol) {
    Atom *protocols = NULL;
    int count = 0;
    int found = 0;

    if (XGetWMProtocols(dpy, w, &protocols, &count)) {
        for (int i = 0; i < count; i++) {
            if (protocols[i] == protocol) {
                found = 1;
                break;
            }
        }

        XFree(protocols);
    }

    if (found) {
        XEvent ev;
        memset(&ev, 0, sizeof(ev));

        ev.xclient.type = ClientMessage;
        ev.xclient.window = w;
        ev.xclient.message_type = wm_protocols;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = wm_delete;
        ev.xclient.data.l[1] = CurrentTime;

        XSendEvent(dpy, w, False, NoEventMask, &ev);
    } else {
        XKillClient(dpy, w);
    }
}

static void unmanage(Client *c, int destroyed) {
    Monitor *m = c->mon;
    int was_focused = focused == c;

    if (!destroyed) {
        XSelectInput(dpy, c->win, NoEventMask);
        XSetWindowBorderWidth(dpy, c->win, 0);
        XReparentWindow(dpy, c->win, root, c->x, c->y);
    }

    int idx = -1;

    for (int i = 0; i < nclients; i++) {
        if (clients[i] == c) {
            idx = i;
            break;
        }
    }

    if (idx >= 0) {
        for (int i = idx; i < nclients - 1; i++)
            clients[i] = clients[i + 1];

        nclients--;
    }

    for (int i = 0; i < MAX_WS; i++) {
        if (m->selected[i] == c)
            m->selected[i] = NULL;
    }

    if (focused == c)
        focused = NULL;

    free(c);

    layout(m);

    if (was_focused)
        set_focus(fallback_client(m));
}

static void manage(Window w) {
    XWindowAttributes wa;

    if (!XGetWindowAttributes(dpy, w, &wa) ||
        wa.override_redirect)
        return;

    if (nclients >= MAX_CLIENTS) {
        XMapWindow(dpy, w);
        return;
    }

    int px, py;
    Window a, b;
    int wx, wy;
    unsigned int mask;

    if (!XQueryPointer(dpy, root, &a, &b,
                       &px, &py, &wx, &wy, &mask)) {
        px = 0;
        py = 0;
    }

    Monitor *m = mon_at(px, py);

    Client *c = calloc(1, sizeof(Client));
    if (!c) return;

    c->win = w;
    c->mon = m;
    c->ws = m->ws;

    c->w = clampi(default_width, 100, m->w);
    c->h = clampi(default_height, 100, m->h);

    c->x = m->x + (m->w - c->w) / 2;
    c->y = m->y + (m->h - c->h) / 2;

    c->focus_time = ++focus_counter;

    clients[nclients++] = c;

    XSelectInput(dpy, w,
                 EnterWindowMask |
                 FocusChangeMask |
                 StructureNotifyMask);

    XSetWindowBorderWidth(dpy, w, border_width);
    XSetWindowBorder(dpy, w, color_border);

    if (wa.map_state != IsUnmapped)
        c->ignore_unmap++;

    XMapWindow(dpy, w);
    c->mapped = 1;

    layout(m);
    set_focus(c);
    XRaiseWindow(dpy, w);
}

static void client_to_monitor(Client *c, Monitor *target) {
    if (!c || !target || c->mon == target)
        return;

    Monitor *source = c->mon;

    for (int i = 0; i < MAX_WS; i++) {
        if (source->selected[i] == c)
            source->selected[i] = NULL;
    }

    c->mon = target;
    c->ws = target->ws;
    c->minimized = 0;
    c->fullscreen = 0;

    XDeleteProperty(dpy, c->win, net_wm_state);

    layout(source);
    layout(target);
    set_focus(c);
}

static void exec_command(const char *cmd) {
    Monitor *m = cur_mon();
    Client *c = current_client(m);

    if (!strcmp(cmd, "fullscreen")) {
        if (c) set_fullscreen(c, !c->fullscreen);
    } else if (!strcmp(cmd, "minimize")) {
        toggle_minimize(c);
    } else if (!strcmp(cmd, "close-window")) {
        if (c) send_event(c->win, wm_delete);
    } else if (!strcmp(cmd, "focus-next")) {
        focus_cycle(1);
    } else if (!strcmp(cmd, "focus-prev")) {
        focus_cycle(-1);
    } else if (!strcmp(cmd, "focus-left")) {
        focus_dir(0);
    } else if (!strcmp(cmd, "focus-right")) {
        focus_dir(1);
    } else if (!strcmp(cmd, "focus-up")) {
        focus_dir(2);
    } else if (!strcmp(cmd, "focus-down")) {
        focus_dir(3);
    } else if (!strcmp(cmd, "move-left")) {
        move_client(c, 0);
    } else if (!strcmp(cmd, "move-right")) {
        move_client(c, 1);
    } else if (!strcmp(cmd, "move-up")) {
        move_client(c, 2);
    } else if (!strcmp(cmd, "move-down")) {
        move_client(c, 3);
    } else if (!strncmp(cmd, "workspace ", 10)) {
        switch_ws(m, atoi(cmd + 10) - 1);
    } else if (!strncmp(cmd, "move-to-workspace ", 18)) {
        if (c) {
            int ws = atoi(cmd + 18) - 1;

            if (ws >= 0 && ws < nws) {
                c->ws = ws;
                layout(m);

                if (focused == c)
                    set_focus(fallback_client(m));
            }
        }
    } else if (!strncmp(cmd, "focus-monitor ", 14)) {
        Monitor *t = mon_target(m, cmd + 14);

        if (t) {
            XWarpPointer(dpy, None, root, 0, 0, 0, 0,
                         t->x + t->w / 2,
                         t->y + t->h / 2);

            set_focus(fallback_client(t));
        }
    } else if (!strncmp(cmd, "send-to-monitor ", 16)) {
        Monitor *t = mon_target(m, cmd + 16);

        if (c && t)
            client_to_monitor(c, t);
    } else {
        spawn(cmd);
    }
}

static void grab_keys(void) {
    XUngrabKey(dpy, AnyKey, AnyModifier, root);

    unsigned int ignored[] = {
        0,
        LockMask,
        Mod2Mask,
        LockMask | Mod2Mask
    };

    for (int i = 0; i < keys_count; i++) {
        KeyCode code = XKeysymToKeycode(dpy, keys[i].key);
        if (!code) continue;

        for (int j = 0; j < 4; j++) {
            XGrabKey(dpy, code,
                     keys[i].mod | ignored[j],
                     root, True,
                     GrabModeAsync,
                     GrabModeAsync);
        }
    }
}

static void apply_power(void) {
    int ev, er;

    XSetScreenSaver(dpy, 0, 0,
                    DontPreferBlanking,
                    DefaultExposures);

    if (!DPMSQueryExtension(dpy, &ev, &er) ||
        !DPMSCapable(dpy))
        return;

    if (sleep_timeout <= 0) {
        DPMSDisable(dpy);
        return;
    }

    DPMSSetTimeouts(dpy, 0, 0, (CARD16)sleep_timeout);
    DPMSEnable(dpy);
}

static void setup_monitors(void) {
    if (setup_cmd[0])
        spawn(setup_cmd);

    XSync(dpy, False);
}

static void refresh_monitors(void) {
    int count = 0;

    XRRMonitorInfo *info =
        XRRGetMonitors(dpy, root, True, &count);

    Monitor *old[MAX_MONITORS];
    int old_count = nmons;

    memcpy(old, mons, sizeof(Monitor *) * (size_t)old_count);

    int used[MAX_MONITORS] = {0};
    Monitor *fresh[MAX_MONITORS];

    int total = 0;

    for (int i = 0; info && i < count &&
         total < MAX_MONITORS; i++) {

        if (info[i].width <= 0 || info[i].height <= 0)
            continue;

        char *name = XGetAtomName(dpy, info[i].name);

        const char *monitor_name = name ? name : "monitor";

        Monitor *m = NULL;

        for (int j = 0; j < old_count; j++) {
            if (!used[j] &&
                !strcmp(old[j]->name, monitor_name)) {
                m = old[j];
                used[j] = 1;
                break;
            }
        }

        if (!m) {
            m = calloc(1, sizeof(Monitor));
            if (!m) continue;

            snprintf(m->name, sizeof(m->name),
                     "%.63s", monitor_name);
        }

        m->x = info[i].x;
        m->y = info[i].y;
        m->w = info[i].width;
        m->h = info[i].height;

        fresh[total++] = m;

        if (name) XFree(name);
    }

    if (info)
        XRRFreeMonitors(info);

    if (!total) {
        Monitor *m = old_count ? old[0] : calloc(1, sizeof(Monitor));

        if (!m) return;

        snprintf(m->name, sizeof(m->name), "screen");
        m->x = 0;
        m->y = 0;
        m->w = DisplayWidth(dpy, screen);
        m->h = DisplayHeight(dpy, screen);

        fresh[total++] = m;

        if (old_count)
            used[0] = 1;
    }

    memcpy(mons, fresh, sizeof(Monitor *) * (size_t)total);
    nmons = total;

    for (int j = 0; j < old_count; j++) {
        if (used[j]) continue;

        for (int i = 0; i < nclients; i++) {
            if (clients[i]->mon == old[j])
                clients[i]->mon = mons[0];
        }

        free(old[j]);
    }

    for (int i = 0; i < nmons; i++) {
        if (mons[i]->ws >= nws)
            mons[i]->ws = nws - 1;

        layout(mons[i]);
    }
}

static void apply_config(void) {
    XSetWindowBackground(dpy, root, color_bg);
    XClearWindow(dpy, root);

    for (int i = 0; i < nclients; i++) {
        Client *c = clients[i];

        XSetWindowBorderWidth(dpy, c->win,
                              c->fullscreen ? 0 : border_width);

        XSetWindowBorder(dpy, c->win,
                         c == focused ? color_focus : color_border);
    }

    for (int i = 0; i < nmons; i++)
        layout(mons[i]);

    grab_keys();
    apply_power();
}

static void set_ewmh(void) {
    Atom check = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
    Atom supported = XInternAtom(dpy, "_NET_SUPPORTED", False);

    Window wm = XCreateSimpleWindow(dpy, root,
                                    0, 0, 1, 1, 0, 0, 0);

    XChangeProperty(dpy, root, check, XA_WINDOW, 32,
                    PropModeReplace,
                    (unsigned char *)&wm, 1);

    XChangeProperty(dpy, wm, check, XA_WINDOW, 32,
                    PropModeReplace,
                    (unsigned char *)&wm, 1);

    XChangeProperty(dpy, wm, net_wm_name, utf8_string, 8,
                    PropModeReplace,
                    (unsigned char *)"ghostwm", 7);

    XChangeProperty(dpy, root, net_wm_name, utf8_string, 8,
                    PropModeReplace,
                    (unsigned char *)"ghostwm", 7);

    Atom supported_atoms[] = {
        check,
        supported,
        net_wm_name,
        net_wm_state,
        net_wm_fullscreen
    };

    XChangeProperty(dpy, root, supported, XA_ATOM, 32,
                    PropModeReplace,
                    (unsigned char *)supported_atoms, 5);
}

static void process_event(XEvent *ev) {
    if (ev->type == rr_event_base + RRScreenChangeNotify) {
        XRRUpdateConfiguration(ev);
        refresh_monitors();
        return;
    }

    switch (ev->type) {
        case MapRequest: {
            Window w = ev->xmaprequest.window;
            Client *c = find_client(w);

            if (c) {
                c->minimized = 0;
                layout(c->mon);
                activate(c);
            } else {
                manage(w);
            }

            break;
        }

        case ConfigureRequest: {
            XConfigureRequestEvent *e = &ev->xconfigurerequest;
            Client *c = find_client(e->window);

            if (c) {
                XWindowChanges wc;

                wc.x = c->x;
                wc.y = c->y;
                wc.width = c->w;
                wc.height = c->h;
                wc.border_width = c->fullscreen ? 0 : border_width;
                wc.sibling = None;
                wc.stack_mode = Above;

                XConfigureWindow(dpy, c->win,
                                 CWX | CWY | CWWidth | CWHeight |
                                 CWBorderWidth, &wc);
            } else {
                XWindowChanges wc;

                wc.x = e->x;
                wc.y = e->y;
                wc.width = e->width;
                wc.height = e->height;
                wc.border_width = e->border_width;
                wc.sibling = e->above;
                wc.stack_mode = e->detail;

                XConfigureWindow(dpy, e->window,
                                 e->value_mask, &wc);
            }

            break;
        }

        case UnmapNotify: {
            XUnmapEvent *e = &ev->xunmap;

            if (e->event != e->window)
                break;

            Client *c = find_client(e->window);
            if (!c) break;

            if (c->ignore_unmap > 0) {
                c->ignore_unmap--;
                break;
            }

            c->mapped = 0;
            unmanage(c, 0);
            break;
        }

        case DestroyNotify: {
            Client *c = find_client(ev->xdestroywindow.window);

            if (c)
                unmanage(c, 1);

            break;
        }

        case EnterNotify: {
            XCrossingEvent *e = &ev->xcrossing;

            if (e->mode != NotifyNormal ||
                e->detail == NotifyInferior)
                break;

            Client *c = find_client(e->window);

            if (c && c != focused && visible(c))
                set_focus(c);

            break;
        }

        case ClientMessage: {
            XClientMessageEvent *e = &ev->xclient;

            if (e->message_type != net_wm_state)
                break;

            Client *c = find_client(e->window);
            if (!c) break;

            if ((Atom)e->data.l[1] == net_wm_fullscreen ||
                (Atom)e->data.l[2] == net_wm_fullscreen) {

                long action = e->data.l[0];

                int on = action == 1 ? 1 :
                         action == 0 ? 0 : !c->fullscreen;

                set_fullscreen(c, on);
            }

            break;
        }

        case KeyPress: {
            KeySym sym = XLookupKeysym(&ev->xkey, 0);

            unsigned int mod =
                ev->xkey.state &
                (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);

            for (int i = 0; i < keys_count; i++) {
                if (sym == keys[i].key && mod == keys[i].mod)
                    exec_command(keys[i].cmd);
            }

            break;
        }
    }
}

static int x_error_handler(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    return 0;
}

static int x_error_detect(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    return 1;
}

static void handle_signal(int sig) {
    (void)sig;
    reload_requested = 1;
}

int main(void) {
    signal(SIGUSR1, handle_signal);
    signal(SIGPIPE, SIG_IGN);

    load_config();

    dpy = XOpenDisplay(NULL);

    if (!dpy) {
        fprintf(stderr, "ghostwm: cannot open display\n");
        return 1;
    }

    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);

    XSetErrorHandler(x_error_detect);

    XSelectInput(dpy, root,
                 SubstructureRedirectMask |
                 SubstructureNotifyMask);

    XSync(dpy, False);

    XSetErrorHandler(x_error_handler);

    wm_protocols = XInternAtom(dpy, "WM_PROTOCOLS", False);
    wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    net_wm_name = XInternAtom(dpy, "_NET_WM_NAME", False);
    utf8_string = XInternAtom(dpy, "UTF8_STRING", False);
    net_wm_state = XInternAtom(dpy, "_NET_WM_STATE", False);
    net_wm_fullscreen =
        XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);

    int error_base;

    if (!XRRQueryExtension(dpy, &rr_event_base, &error_base)) {
        fprintf(stderr, "ghostwm: RandR is required\n");
        XCloseDisplay(dpy);
        return 1;
    }

    setup_monitors();

    XRRSelectInput(dpy, root, RRScreenChangeNotifyMask);

    XSetWindowBackground(dpy, root, color_bg);
    XClearWindow(dpy, root);

    XDefineCursor(dpy, root, XCreateFontCursor(dpy, XC_left_ptr));

    set_ewmh();
    apply_power();
    refresh_monitors();
    grab_keys();
    run_autostart();

    Monitor *start = default_mon[0] ?
        mon_target(mons[0], default_mon) : NULL;

    if (!start)
        start = mons[0];

    XWarpPointer(dpy, None, root, 0, 0, 0, 0,
                 start->x + start->w / 2,
                 start->y + start->h / 2);

    XSync(dpy, False);

    for (;;) {
        if (reload_requested) {
            reload_requested = 0;

            load_config();
            setup_monitors();
            refresh_monitors();
            apply_config();
            run_autostart();
        }

        while (XPending(dpy)) {
            XEvent ev;
            XNextEvent(dpy, &ev);
            process_event(&ev);
        }

        XFlush(dpy);

        if (XPending(dpy))
            continue;

        struct pollfd pfd;

        pfd.fd = ConnectionNumber(dpy);
        pfd.events = POLLIN;
        pfd.revents = 0;

        poll(&pfd, 1, -1);
    }

    XCloseDisplay(dpy);
    return 0;
}

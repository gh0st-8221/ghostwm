#define _POSIX_C_SOURCE 200809L
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_data_control_v1.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_power_management_v1.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_output_management_v1.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_session_lock_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_foreign_toplevel_management_v1.h>
#include <wlr/types/wlr_fractional_scale_v1.h>
#include <wlr/types/wlr_presentation_time.h>
#include <wlr/types/wlr_single_pixel_buffer_v1.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xdg_activation_v1.h>
#include <wlr/types/wlr_idle_inhibit_v1.h>
#include <wlr/types/wlr_idle_notify_v1.h>
#include <wlr/types/wlr_keyboard_shortcuts_inhibit_v1.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/util/log.h>
#include <wlr/util/edges.h>
#include <wlr/xwayland.h>
#include <xkbcommon/xkbcommon.h>
#include <linux/input-event-codes.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_CLIENTS 1024
#define MAX_OUTPUTS 32
#define MAX_KEYS 256
#define MAX_AUTOSTART 64
#define MAX_WS 9

typedef struct Client Client;
typedef struct Output Output;
typedef struct Keyboard Keyboard;
typedef struct XClient XClient;
typedef struct LayerSurface LayerSurface;
typedef struct Decoration Decoration;
typedef struct IdleInhibitor IdleInhibitor;
typedef struct LockSurface LockSurface;

struct Client {
    struct wl_list link;
    struct wlr_xdg_toplevel *xdg;
    struct wlr_scene_tree *tree;
    struct wlr_scene_tree *decoration_tree;
    struct wlr_scene_rect *borders[4];
    struct wlr_foreign_toplevel_handle_v1 *foreign;
    Output *foreign_output;
    struct wl_listener foreign_activate;
    struct wl_listener foreign_close;
    struct wl_listener foreign_fullscreen;
    struct wl_listener foreign_maximize;
    struct wl_listener foreign_minimize;
    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener destroy;
    struct wl_listener request_fullscreen;
    struct wl_listener request_move;
    struct wl_listener request_resize;
    struct wl_listener request_minimize;
    struct wl_listener request_maximize;
    struct wl_listener commit;
    Output *output;
    int workspace;
    int floating;
    int fullscreen;
    int minimized;
    int maximized;
    int old_floating;
    int old_x;
    int old_y;
    int old_width;
    int old_height;
    int max_x;
    int max_y;
    int max_width;
    int max_height;
    int max_floating;
    int mapped;
    int x;
    int y;
    int width;
    int height;
    int fx;
    int fy;
    int fw;
    int fh;
    uint64_t focus_order;
    uint64_t creation_order;
};

struct XClient {
    struct wl_list link;
    struct wlr_xwayland_surface *surface;
    struct wlr_scene_tree *tree;
    struct wlr_scene_tree *decoration_tree;
    struct wlr_scene_rect *borders[4];
    struct wlr_foreign_toplevel_handle_v1 *foreign;
    Output *foreign_output;
    struct wl_listener foreign_activate;
    struct wl_listener foreign_close;
    struct wl_listener foreign_fullscreen;
    struct wl_listener foreign_maximize;
    struct wl_listener foreign_minimize;
    Output *output;
    int x;
    int y;
    int width;
    int height;
    int fx;
    int fy;
    int fw;
    int fh;
    int old_x;
    int old_y;
    int old_width;
    int old_height;
    int fullscreen;
    int minimized;
    int maximized;
    int mapped;
    int associated;
    int old_floating;
    int max_x;
    int max_y;
    int max_width;
    int max_height;
    int max_floating;
    int workspace;
    int floating;
    uint64_t focus_order;
    uint64_t creation_order;
    struct wl_listener associate;
    struct wl_listener dissociate;
    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener destroy;
    struct wl_listener request_configure;
    struct wl_listener request_move;
    struct wl_listener request_resize;
    struct wl_listener request_fullscreen;
    struct wl_listener request_activate;
    struct wl_listener request_minimize;
    struct wl_listener request_maximize;
    struct wl_listener set_title;
    struct wl_listener set_class;
    struct wl_listener set_geometry;
};

struct LayerSurface {
    struct wl_list link;
    struct wlr_layer_surface_v1 *surface;
    struct wlr_scene_layer_surface_v1 *scene;
    Output *output;
    int layer_index;
    struct wl_listener commit;
    struct wl_listener new_popup;
    struct wl_listener destroy;
};

struct LockSurface {
    struct wl_list link;
    struct wlr_session_lock_surface_v1 *surface;
    struct wlr_scene_tree *tree;
    Output *output;
    struct wl_listener commit;
    struct wl_listener destroy;
};

struct IdleInhibitor {
    struct wl_listener destroy;
};

struct Decoration {
    struct wlr_xdg_toplevel_decoration_v1 *decoration;
    struct wl_listener request_mode;
    struct wl_listener destroy;
};

struct Keyboard {
    struct wl_list link;
    struct wlr_keyboard *wlr;
    struct wl_listener key;
    struct wl_listener modifiers;
    struct wl_listener destroy;
};

struct Output {
    struct wl_list link;
    struct wlr_output *wlr;
    struct wl_listener frame;
    struct wl_listener request_state;
    struct wl_listener destroy;
    struct wlr_scene_rect *background;
    struct wlr_scene_tree *layer_trees[4];
    struct wlr_scene_rect *lock_background;
    int work_x;
    int work_y;
    int work_width;
    int work_height;
    int workspace;
    int tiling;
    char name[64];
};

typedef struct {
    uint32_t modifiers;
    xkb_keysym_t symbol;
    char command[128];
} KeyBinding;

static struct wl_display *display;
static struct wl_event_loop *event_loop;
static struct wlr_backend *backend;
static struct wlr_renderer *renderer;
static struct wlr_compositor *compositor;
static struct wlr_allocator *allocator;
static struct wlr_output_layout *output_layout;
static struct wlr_output_manager_v1 *output_manager;
static struct wlr_output_power_manager_v1 *power_manager;
static struct wlr_xdg_output_manager_v1 *xdg_output_manager;
static struct wl_listener output_manager_apply;
static struct wl_listener power_manager_set_mode;
static struct wl_listener output_manager_test;
static struct wlr_scene *scene;
static struct wlr_scene_tree *background_tree;
static struct wlr_scene_tree *layer_groups[4];
static struct wlr_scene_tree *windows_tree;
static struct wlr_layer_shell_v1 *layer_shell;
static struct wl_listener new_layer_surface;
static struct wlr_xdg_shell *xdg_shell;
static struct wlr_xdg_decoration_manager_v1 *decoration_manager;
static struct wl_listener new_decoration;
static struct wlr_seat *seat;
static struct wlr_idle_inhibit_manager_v1 *idle_inhibit_manager;
static struct wlr_idle_notifier_v1 *idle_notifier;
static struct wlr_keyboard_shortcuts_inhibit_manager_v1 *shortcuts_inhibit_manager;
static struct wlr_foreign_toplevel_manager_v1 *foreign_manager;
static struct wlr_xdg_activation_v1 *activation_manager;
static struct wlr_session_lock_manager_v1 *lock_manager;
static struct wlr_session_lock_v1 *session_lock;
static struct wlr_scene_tree *lock_tree;
static struct wl_listener new_lock;
static struct wl_listener lock_new_surface;
static struct wl_listener lock_unlock;
static struct wl_listener lock_destroy;
static int locked;
static struct wl_listener activation_request;
static struct wl_listener new_idle_inhibitor;
static struct wl_listener new_shortcuts_inhibitor;
static struct wlr_cursor *cursor;
static struct wlr_xcursor_manager *cursor_manager;
static struct wlr_xwayland *xwayland;
static int xwayland_ready;
static struct wl_listener new_output;
static struct wl_listener new_input;
static struct wl_listener new_xdg_toplevel;
static struct wl_listener new_xwayland_surface;
static struct wl_listener cursor_motion;
static struct wl_listener cursor_motion_absolute;
static struct wl_listener cursor_button;
static struct wl_listener cursor_axis;
static struct wl_listener cursor_frame;
static struct wl_listener request_cursor;
static struct wl_list outputs;
static struct wl_list clients;
static struct wl_list keyboards;
static struct wl_list xclients;
static struct wl_list layer_surfaces;
static struct wl_list lock_surfaces;
static Client *focused;
static XClient *focused_xclient;
static struct wlr_surface *pointer_surface;
static int drag_mode;
static uint32_t drag_edges;
static uint32_t drag_button;
static double drag_start_x;
static double drag_start_y;
static int drag_origin_x;
static int drag_origin_y;
static int drag_origin_width;
static int drag_origin_height;
static Client *drag_client;
static XClient *drag_xclient;
static uint64_t focus_counter;
static uint64_t creation_counter;
static int workspace_count = 4;
static int autostart_started;
static int border_width = 1;
static uint32_t color_bg = 0x000000;
static uint32_t color_fg = 0xffffff;
static uint32_t color_border = 0x303030;
static uint32_t color_focus = 0x0000ff;
static int sleep_timeout;
static char monitor_order[256];
static int default_width = 1920;
static int default_height = 1080;
static KeyBinding keybindings[MAX_KEYS];
static size_t keybinding_count;
static char *autostart[MAX_AUTOSTART];
static size_t autostart_count;
static char setup_command[1024];
static char default_monitor[64];
typedef struct {
    void *client;
    int xwayland;
    uint64_t focus_order;
    char title[160];
} MenuItem;

static MenuItem menu_items[256];
static size_t menu_item_count;
static struct wl_event_source *menu_source;
static struct wl_event_source *idle_timer;
static int outputs_powered_off;
static int menu_fd = -1;
static char menu_result[32];
static size_t menu_result_length;

static void arrange(Output *output);
static void focus_client(Client *client);
static void switch_workspace(Output *output, int workspace);
static void execute_command(const char *command);
static void focus_xclient(XClient *client);
static void set_client_minimized(Client *client, int minimized);
static void set_xclient_minimized(XClient *client, int minimized);
static void set_xclient_fullscreen(XClient *client, int fullscreen);
static int output_geometry(Output *output, int *width, int *height, int *x, int *y);
static void rgba(uint32_t color, float out[4]);
static void update_lock_backgrounds(void);
static struct wlr_scene_surface *scene_surface_from_node_018(struct wlr_scene_node *node);
static void reload_config(void);
static void update_client_decorations(Client *client);
static void reset_idle_timer(void);
static void open_menu(void);
static void reorder_outputs(void);
static void publish_output_configuration(void);
static void update_xwayland_workareas(void);
static void update_shortcuts_inhibitors(struct wlr_surface *surface);
static void sync_foreign_output(struct wlr_foreign_toplevel_handle_v1 *handle, Output **current, Output *next);
static void configure_layer_surfaces(Output *output);
static void handle_new_layer_surface(struct wl_listener *listener, void *data);
static void handle_new_decoration(struct wl_listener *listener, void *data);
static void handle_activation_request(struct wl_listener *listener, void *data);
static void handle_new_lock(struct wl_listener *listener, void *data);
static void handle_lock_new_surface(struct wl_listener *listener, void *data);
static int set_output_power(Output *output, int enabled);
static Output *output_target(Output *from, const char *argument);
static void focus_xclient(XClient *client);

static char *trim(char *value) {
    while (*value == ' ' || *value == '\t') value++;
    size_t length = strlen(value);
    while (length && (value[length - 1] == ' ' || value[length - 1] == '\t' || value[length - 1] == '\r' || value[length - 1] == '\n')) value[--length] = 0;
    return value;
}

static int clamp_int(int value, int minimum, int maximum) {
    if (maximum < minimum) maximum = minimum;
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static Output *output_by_wlr(struct wlr_output *wlr) {
    Output *output;
    wl_list_for_each(output, &outputs, link) if (output->wlr == wlr) return output;
    return NULL;
}

static Output *first_output(void) {
    Output *output;
    wl_list_for_each(output, &outputs, link) return output;
    return NULL;
}

static Output *output_at(double lx, double ly) {
    struct wlr_output *wlr = wlr_output_layout_output_at(output_layout, lx, ly);
    Output *output;
    if (!wlr) return first_output();
    wl_list_for_each(output, &outputs, link) if (output->wlr == wlr) return output;
    return first_output();
}

static Client *client_from_surface(struct wlr_surface *surface) {
    Client *client;
    if (!surface) return NULL;
    struct wlr_surface *root = wlr_surface_get_root_surface(surface);
    wl_list_for_each(client, &clients, link) {
        if (client->xdg->base->surface == root) return client;
    }
    return NULL;
}

static int client_visible(Client *client) {
    return client->mapped && !client->minimized && client->output && client->workspace == client->output->workspace;
}

static int xclient_visible(XClient *client) {
    return client->mapped && !client->minimized && client->output && client->workspace == client->output->workspace;
}

static int xclient_focusable(XClient *client) {
    return client && !client->surface->override_redirect;
}

static void update_xclient_decorations(XClient *client) {
    if (!client || !client->decoration_tree) return;
    int bw = client->fullscreen ? 0 : border_width;
    wlr_scene_node_set_position(&client->decoration_tree->node, client->x - bw, client->y - bw);
    wlr_scene_node_set_enabled(&client->decoration_tree->node, client->mapped && !client->minimized && bw > 0);
    float color[4];
    rgba(client == focused_xclient ? color_focus : color_border, color);
    for (int i = 0; i < 4; i++) wlr_scene_rect_set_color(client->borders[i], color);
    wlr_scene_rect_set_size(client->borders[0], client->width + 2 * bw, bw);
    wlr_scene_rect_set_size(client->borders[1], client->width + 2 * bw, bw);
    wlr_scene_rect_set_size(client->borders[2], bw, client->height);
    wlr_scene_rect_set_size(client->borders[3], bw, client->height);
    wlr_scene_node_set_position(&client->borders[0]->node, 0, 0);
    wlr_scene_node_set_position(&client->borders[1]->node, 0, client->height + bw);
    wlr_scene_node_set_position(&client->borders[2]->node, 0, bw);
    wlr_scene_node_set_position(&client->borders[3]->node, client->width + bw, bw);
    wlr_scene_node_raise_to_top(&client->decoration_tree->node);
}

static void place_xclient(XClient *client, int x, int y, int width, int height) {
    int ox = 0, oy = 0, ow, oh;
    if (client->output) output_geometry(client->output, &ow, &oh, &ox, &oy);
    client->x = ox + x;
    client->y = oy + y;
    client->width = clamp_int(width, 100, 16000);
    client->height = clamp_int(height, 80, 16000);
    wlr_xwayland_surface_configure(client->surface, client->x, client->y, client->width, client->height);
    if (client->tree) wlr_scene_node_set_position(&client->tree->node, client->x, client->y);
    sync_foreign_output(client->foreign, &client->foreign_output, client->output);
    update_xclient_decorations(client);
}

static int output_geometry(Output *output, int *width, int *height, int *x, int *y) {
    struct wlr_box box;
    wlr_output_layout_get_box(output_layout, output->wlr, &box);
    *width = box.width;
    *height = box.height;
    *x = box.x;
    *y = box.y;
    return box.width > 0 && box.height > 0;
}

static struct wlr_scene_surface *scene_surface_from_node_018(struct wlr_scene_node *node) {
    if (!node || node->type != WLR_SCENE_NODE_BUFFER) return NULL;
    return wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
}

static void rgba(uint32_t color, float out[4]) {
    out[0] = ((color >> 16) & 255) / 255.0f;
    out[1] = ((color >> 8) & 255) / 255.0f;
    out[2] = (color & 255) / 255.0f;
    out[3] = 1.0f;
}

static void update_client_decorations(Client *client) {
    if (!client || !client->decoration_tree) return;
    int width = client->width;
    int height = client->height;
    int bw = client->fullscreen ? 0 : border_width;
    int ox = 0;
    int oy = 0;
    int ow, oh;
    if (client->output) output_geometry(client->output, &ow, &oh, &ox, &oy);
    wlr_scene_node_set_position(&client->decoration_tree->node, ox + client->x - bw, oy + client->y - bw);
    wlr_scene_node_set_enabled(&client->decoration_tree->node, client_visible(client) && bw > 0);
    float color[4];
    rgba(client == focused ? color_focus : color_border, color);
    for (int i = 0; i < 4; i++) wlr_scene_rect_set_color(client->borders[i], color);
    wlr_scene_rect_set_size(client->borders[0], width + 2 * bw, bw);
    wlr_scene_rect_set_size(client->borders[1], width + 2 * bw, bw);
    wlr_scene_rect_set_size(client->borders[2], bw, height);
    wlr_scene_rect_set_size(client->borders[3], bw, height);
    wlr_scene_node_set_position(&client->borders[0]->node, 0, 0);
    wlr_scene_node_set_position(&client->borders[1]->node, 0, height + bw);
    wlr_scene_node_set_position(&client->borders[2]->node, 0, bw);
    wlr_scene_node_set_position(&client->borders[3]->node, width + bw, bw);
    wlr_scene_node_raise_to_top(&client->decoration_tree->node);
}

static void sync_foreign_output(struct wlr_foreign_toplevel_handle_v1 *handle, Output **current, Output *next) {
    if (!handle || !current || *current == next) return;
    if (*current) wlr_foreign_toplevel_handle_v1_output_leave(handle, (*current)->wlr);
    *current = next;
    if (next) wlr_foreign_toplevel_handle_v1_output_enter(handle, next->wlr);
}

static void place_client(Client *client, int x, int y, int width, int height) {
    client->x = x;
    client->y = y;
    client->width = width > 1 ? width : 1;
    client->height = height > 1 ? height : 1;
    int ox = 0, oy = 0, ow, oh;
    if (client->output) output_geometry(client->output, &ow, &oh, &ox, &oy);
    wlr_scene_node_set_position(&client->tree->node, ox + x, oy + y);
    wlr_xdg_toplevel_set_size(client->xdg, client->width, client->height);
    update_client_decorations(client);
}

static void set_client_enabled(Client *client, int enabled) {
    wlr_scene_node_set_enabled(&client->tree->node, enabled);
    update_client_decorations(client);
}

static void warp_client(Client *client) {
    if (!client || !client->output) return;
    int width, height, ox, oy;
    if (output_geometry(client->output, &width, &height, &ox, &oy)) wlr_cursor_warp(cursor, NULL, ox + client->x + client->width / 2.0, oy + client->y + client->height / 2.0);
}

static void warp_xclient(XClient *client) {
    if (!client || !client->output) return;
    wlr_cursor_warp(cursor, NULL, client->x + client->width / 2.0, client->y + client->height / 2.0);
}

static void arrange(Output *output) {
    if (!output) return;
    int width, height, ox, oy;
    if (!output_geometry(output, &width, &height, &ox, &oy)) return;
    int area_x = output->work_x;
    int area_y = output->work_y;
    int area_width = output->work_width > 0 ? output->work_width : width;
    int area_height = output->work_height > 0 ? output->work_height : height;
    typedef struct {
        Client *client;
        XClient *xclient;
        uint64_t order;
    } TiledWindow;
    TiledWindow tiled[MAX_CLIENTS * 2];
    size_t count = 0;
    Client *client;
    wl_list_for_each(client, &clients, link) {
        int show = client_visible(client);
        set_client_enabled(client, show);
        if (!show) continue;
        if (output->tiling && !client->fullscreen && !client->floating && count < MAX_CLIENTS * 2) {
            tiled[count++] = (TiledWindow){ .client = client, .xclient = NULL, .order = client->creation_order };
        } else if (client->fullscreen) {
            place_client(client, 0, 0, width, height);
        } else if (client->maximized) {
            place_client(client, area_x, area_y, area_width, area_height);
        } else if (client->floating || !output->tiling) {
            if (client->fw < 100 || client->fh < 80) {
                client->fw = clamp_int(default_width, 100, area_width - 40);
                client->fh = clamp_int(default_height, 80, area_height - 40);
                client->fx = area_x + (area_width - client->fw) / 2;
                client->fy = area_y + (area_height - client->fh) / 2;
            }
            client->fx = clamp_int(client->fx, area_x, area_x + area_width - 80);
            client->fy = clamp_int(client->fy, area_y, area_y + area_height - 60);
            client->fw = clamp_int(client->fw, 100, area_x + area_width - client->fx);
            client->fh = clamp_int(client->fh, 80, area_y + area_height - client->fy);
            place_client(client, client->fx, client->fy, client->fw, client->fh);
        }
    }
    XClient *xclient;
    wl_list_for_each(xclient, &xclients, link) {
        int show = xclient_visible(xclient);
        if (xclient->tree) wlr_scene_node_set_enabled(&xclient->tree->node, show);
        update_xclient_decorations(xclient);
        if (!show) continue;
        if (output->tiling && !xclient->fullscreen && !xclient->floating && count < MAX_CLIENTS * 2) {
            tiled[count++] = (TiledWindow){ .client = NULL, .xclient = xclient, .order = xclient->creation_order };
        } else if (xclient->fullscreen) {
            place_xclient(xclient, 0, 0, width, height);
        } else if (xclient->maximized) {
            place_xclient(xclient, area_x, area_y, area_width, area_height);
        } else if (xclient->floating || !output->tiling) {
            if (xclient->fw < 100 || xclient->fh < 80) {
                xclient->fw = clamp_int(default_width, 100, area_width - 40);
                xclient->fh = clamp_int(default_height, 80, area_height - 40);
                xclient->fx = area_x + (area_width - xclient->fw) / 2;
                xclient->fy = area_y + (area_height - xclient->fh) / 2;
            }
            xclient->fx = clamp_int(xclient->fx, area_x, area_x + area_width - 80);
            xclient->fy = clamp_int(xclient->fy, area_y, area_y + area_height - 60);
            xclient->fw = clamp_int(xclient->fw, 100, area_x + area_width - xclient->fx);
            xclient->fh = clamp_int(xclient->fh, 80, area_y + area_height - xclient->fy);
            place_xclient(xclient, ox + xclient->fx, oy + xclient->fy, xclient->fw, xclient->fh);
        }
    }
    for (size_t i = 1; i < count; i++) {
        TiledWindow item = tiled[i];
        size_t j = i;
        while (j > 0 && tiled[j - 1].order > item.order) {
            tiled[j] = tiled[j - 1];
            j--;
        }
        tiled[j] = item;
    }
    int gap = border_width * 2;
    int half = area_width / 2;
    for (size_t i = 0; i < count; i++) {
        int x = area_x;
        int y = area_y;
        int w = area_width;
        int h = area_height;
        if (count == 1) {
            w = area_width - gap;
            h = area_height - gap;
        } else if (count > 1) {
            if (i == 0) {
                w = half - gap;
                h = area_height - gap;
            } else {
                int rows = (int)count - 1;
                int row_height = area_height / rows;
                x = area_x + half;
                y = area_y + (int)(i - 1) * row_height;
                w = area_width - half - gap;
                h = row_height - gap;
            }
        }
        if (tiled[i].client) place_client(tiled[i].client, x, y, w, h);
        else place_xclient(tiled[i].xclient, x, y, w, h);
    }
}

static void update_shortcuts_inhibitors(struct wlr_surface *surface) {
    if (!shortcuts_inhibit_manager) return;
    struct wlr_keyboard_shortcuts_inhibitor_v1 *inhibitor;
    wl_list_for_each(inhibitor, &shortcuts_inhibit_manager->inhibitors, link) {
        if (inhibitor->seat == seat && inhibitor->surface == surface) wlr_keyboard_shortcuts_inhibitor_v1_activate(inhibitor);
        else wlr_keyboard_shortcuts_inhibitor_v1_deactivate(inhibitor);
    }
}

static int shortcuts_inhibited(void) {
    if (!shortcuts_inhibit_manager) return 0;
    struct wlr_keyboard_shortcuts_inhibitor_v1 *inhibitor;
    wl_list_for_each(inhibitor, &shortcuts_inhibit_manager->inhibitors, link) if (inhibitor->seat == seat && inhibitor->active) return 1;
    return 0;
}

static void focus_client(Client *client) {
    if (!client) {
        if (focused) {
            wlr_xdg_toplevel_set_activated(focused->xdg, false);
            if (focused->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused->foreign, false);
            focused = NULL;
        }
        if (focused_xclient) {
            wlr_xwayland_surface_activate(focused_xclient->surface, false);
            if (focused_xclient->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused_xclient->foreign, false);
            focused_xclient = NULL;
        }
        wlr_seat_keyboard_notify_clear_focus(seat);
        update_shortcuts_inhibitors(NULL);
        return;
    }
    if (locked) return;
    if (client->workspace != client->output->workspace) {
        client->output->workspace = client->workspace;
        arrange(client->output);
    }
    if (focused == client && !focused_xclient) return;
    if (focused_xclient) {
        wlr_xwayland_surface_activate(focused_xclient->surface, false);
        if (focused_xclient->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused_xclient->foreign, false);
        focused_xclient = NULL;
    }
    if (focused) {
        wlr_xdg_toplevel_set_activated(focused->xdg, false);
        if (focused->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused->foreign, false);
        update_client_decorations(focused);
    }
    focused = client;
    client->minimized = 0;
    client->focus_order = ++focus_counter;
    wlr_scene_node_set_enabled(&client->tree->node, true);
    wlr_scene_node_raise_to_top(&client->tree->node);
    update_client_decorations(client);
    wlr_xdg_toplevel_set_activated(client->xdg, true);
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_activated(client->foreign, true);
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
    if (keyboard) wlr_seat_keyboard_notify_enter(seat, client->xdg->base->surface, keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
    else wlr_seat_keyboard_notify_enter(seat, client->xdg->base->surface, NULL, 0, NULL);
    update_shortcuts_inhibitors(client->xdg->base->surface);
}

static XClient *current_xclient(Output *output) {
    if (focused_xclient && focused_xclient->output == output && xclient_visible(focused_xclient)) return focused_xclient;
    XClient *client;
    XClient *best = NULL;
    wl_list_for_each(client, &xclients, link) {
        if (client->output == output && xclient_visible(client) && (!best || client->focus_order > best->focus_order)) best = client;
    }
    return best;
}

static Client *current_client(Output *output) {
    if (focused && focused->output == output && client_visible(focused)) return focused;
    Client *client;
    Client *best = NULL;
    wl_list_for_each(client, &clients, link) {
        if (client->output == output && client_visible(client) && (!best || client->focus_order > best->focus_order)) best = client;
    }
    return best;
}

static void switch_workspace(Output *output, int workspace) {
    if (!output || workspace < 0 || workspace >= workspace_count || output->workspace == workspace) return;
    output->workspace = workspace;
    arrange(output);
    Client *native = current_client(output);
    XClient *xbest = NULL;
    XClient *xclient;
    wl_list_for_each(xclient, &xclients, link) {
        if (xclient->output == output && xclient_visible(xclient) && (!xbest || xclient->focus_order > xbest->focus_order)) xbest = xclient;
    }
    if (xbest && (!native || xbest->focus_order > native->focus_order)) {
        focus_xclient(xbest);
        warp_xclient(xbest);
    } else {
        focus_client(native);
        warp_client(native);
    }
}

static void toggle_minimize(Client *client) {
    if (!client) return;
    int was_focused = focused == client;
    client->minimized = !client->minimized;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, client->minimized);
    arrange(client->output);
    if (client->minimized && was_focused) {
        Client *next = current_client(client->output);
        XClient *next_x = current_xclient(client->output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) {
            focus_xclient(next_x);
            warp_xclient(next_x);
        } else {
            focus_client(next);
            warp_client(next);
        }
    } else if (!client->minimized) {
        focus_client(client);
        warp_client(client);
    }
    update_client_decorations(client);
}

static void set_client_maximized(Client *client, int maximized) {
    if (!client) return;
    if (client->fullscreen) {
        wlr_xdg_toplevel_set_maximized(client->xdg, false);
        return;
    }
    if (client->maximized == maximized) {
        wlr_xdg_toplevel_set_maximized(client->xdg, maximized);
        return;
    }
    if (maximized) {
        client->max_x = client->x;
        client->max_y = client->y;
        client->max_width = client->width;
        client->max_height = client->height;
        client->max_floating = client->floating;
        client->floating = 1;
    } else {
        client->x = client->max_x;
        client->y = client->max_y;
        client->width = client->max_width;
        client->height = client->max_height;
        client->floating = client->max_floating;
    }
    client->maximized = maximized;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_maximized(client->foreign, maximized);
    wlr_xdg_toplevel_set_maximized(client->xdg, maximized);
    arrange(client->output);
}

static void set_xclient_maximized(XClient *client, int maximized) {
    if (!client) return;
    if (client->fullscreen || client->maximized == maximized) {
        if (client->foreign) wlr_foreign_toplevel_handle_v1_set_maximized(client->foreign, client->maximized);
        wlr_xwayland_surface_set_maximized(client->surface, client->maximized);
        return;
    }
    if (maximized) {
        client->max_x = client->x;
        client->max_y = client->y;
        client->max_width = client->width;
        client->max_height = client->height;
        client->max_floating = client->floating;
        client->floating = 1;
    } else {
        client->x = client->max_x;
        client->y = client->max_y;
        client->width = client->max_width;
        client->height = client->max_height;
        client->floating = client->max_floating;
    }
    client->maximized = maximized;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_maximized(client->foreign, maximized);
    wlr_xwayland_surface_set_maximized(client->surface, maximized);
    arrange(client->output);
}

static void set_client_fullscreen(Client *client, int fullscreen) {
    if (!client) return;
    if (client->fullscreen == fullscreen) {
        wlr_xdg_toplevel_set_fullscreen(client->xdg, fullscreen);
        return;
    }
    if (fullscreen) {
        client->old_x = client->x;
        client->old_y = client->y;
        client->old_width = client->width;
        client->old_height = client->height;
    } else if (client->floating || !client->output->tiling) {
        client->x = client->old_x;
        client->y = client->old_y;
        client->width = client->old_width;
        client->height = client->old_height;
    }
    client->fullscreen = fullscreen;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_fullscreen(client->foreign, fullscreen);
    wlr_xdg_toplevel_set_fullscreen(client->xdg, fullscreen);
    arrange(client->output);
    update_client_decorations(client);
    if (fullscreen) focus_client(client);
}

static void toggle_fullscreen(Client *client) {
    if (client) set_client_fullscreen(client, !client->fullscreen);
}

static void toggle_tiling(Output *output) {
    if (!output) return;
    output->tiling = !output->tiling;
    arrange(output);
    Client *client = current_client(output);
    XClient *xclient = NULL;
    XClient *candidate;
    wl_list_for_each(candidate, &xclients, link) if (candidate->output == output && xclient_visible(candidate) && (!xclient || candidate->focus_order > xclient->focus_order)) xclient = candidate;
    if (xclient && (!client || xclient->focus_order > client->focus_order)) {
        focus_xclient(xclient);
        warp_xclient(xclient);
    } else if (client) {
        focus_client(client);
        warp_client(client);
    }
}

static void toggle_floating(Client *client) {
    if (!client) return;
    client->floating = !client->floating;
    arrange(client->output);
}

static void move_to_workspace(Client *client, int workspace) {
    if (!client || workspace < 0 || workspace >= workspace_count) return;
    Output *output = client->output;
    int was_focused = focused == client;
    client->workspace = workspace;
    arrange(output);
    if (was_focused) {
        Client *next = current_client(output);
        XClient *next_x = current_xclient(output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) {
            focus_xclient(next_x);
            warp_xclient(next_x);
        } else {
            focus_client(next);
            warp_client(next);
        }
    }
}

static void move_to_output(Client *client, Output *target) {
    if (!client || !target || client->output == target) return;
    Output *old = client->output;
    if (client->fullscreen) set_client_fullscreen(client, 0);
    if (client->maximized) set_client_maximized(client, 0);
    if (client->minimized) set_client_minimized(client, 0);
    client->output = target;
    client->workspace = target->workspace;
    int width, height, ox, oy;
    if (output_geometry(target, &width, &height, &ox, &oy)) {
        int work_width = target->work_width > 0 ? target->work_width : width;
        int work_height = target->work_height > 0 ? target->work_height : height;
        client->x = target->work_x + (work_width - client->width) / 2;
        client->y = target->work_y + (work_height - client->height) / 2;
    }
    arrange(old);
    arrange(target);
    focus_client(client);
    warp_client(client);
}

static void move_xclient_to_output(XClient *client, Output *target) {
    if (!client || !target || client->output == target) return;
    Output *old = client->output;
    if (client->fullscreen) set_xclient_fullscreen(client, 0);
    if (client->maximized) set_xclient_maximized(client, 0);
    if (client->minimized) set_xclient_minimized(client, 0);
    client->output = target;
    client->workspace = target->workspace;
    int width, height, ox, oy;
    if (output_geometry(target, &width, &height, &ox, &oy)) {
        int work_width = target->work_width > 0 ? target->work_width : width;
        int work_height = target->work_height > 0 ? target->work_height : height;
        place_xclient(client, target->work_x + (work_width - client->width) / 2, target->work_y + (work_height - client->height) / 2, client->width, client->height);
    }
    arrange(old);
    arrange(target);
    focus_xclient(client);
    warp_xclient(client);
}

static void spawn_command(const char *command) {
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        execl("/bin/sh", "sh", "-c", command, (char *)NULL);
        _exit(127);
    }
}

static void run_autostart(void) {
    for (size_t i = 0; i < autostart_count; i++) spawn_command(autostart[i]);
}

static uint32_t parse_modifiers(char *value) {
    uint32_t modifiers = 0;
    char *save = NULL;
    for (char *part = strtok_r(value, "+", &save); part; part = strtok_r(NULL, "+", &save)) {
        if (!strcmp(part, "Mod4") || !strcmp(part, "Super")) modifiers |= WLR_MODIFIER_LOGO;
        else if (!strcmp(part, "Mod1") || !strcmp(part, "Alt")) modifiers |= WLR_MODIFIER_ALT;
        else if (!strcmp(part, "Shift")) modifiers |= WLR_MODIFIER_SHIFT;
        else if (!strcmp(part, "Control") || !strcmp(part, "Ctrl")) modifiers |= WLR_MODIFIER_CTRL;
    }
    return modifiers;
}

static void add_keybinding(const char *key, const char *command) {
    if (keybinding_count >= MAX_KEYS) return;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "%s", key);
    char *last = strrchr(buffer, '+');
    char *symbol_name = buffer;
    uint32_t modifiers = 0;
    if (last) {
        *last = 0;
        modifiers = parse_modifiers(buffer);
        symbol_name = last + 1;
    }
    xkb_keysym_t symbol = xkb_keysym_from_name(symbol_name, XKB_KEYSYM_CASE_INSENSITIVE);
    if (symbol == XKB_KEY_NoSymbol && strlen(symbol_name) == 1) symbol = (xkb_keysym_t)symbol_name[0];
    if (symbol == XKB_KEY_NoSymbol) return;
    KeyBinding *binding = &keybindings[keybinding_count++];
    binding->modifiers = modifiers;
    binding->symbol = symbol;
    snprintf(binding->command, sizeof(binding->command), "%s", command);
}

static void load_config(void) {
    for (size_t i = 0; i < autostart_count; i++) free(autostart[i]);
    autostart_count = 0;
    keybinding_count = 0;
    setup_command[0] = 0;
    default_monitor[0] = 0;
    monitor_order[0] = 0;
    sleep_timeout = 0;
    const char *home = getenv("HOME");
    if (!home) return;
    char path[1024];
    snprintf(path, sizeof(path), "%s/.config/ghostwm/config.toml", home);
    FILE *file = fopen(path, "r");
    if (!file) {
        add_keybinding("Mod4+f", "fullscreen");
        return;
    }
    char line[2048];
    char section[64] = "";
    while (fgets(line, sizeof(line), file)) {
        char *text = trim(line);
        if (!*text || *text == '#') continue;
        if (*text == '[') {
            char *end = strchr(text, ']');
            if (end) {
                *end = 0;
                snprintf(section, sizeof(section), "%s", trim(text + 1));
            }
            continue;
        }
        char *equal = strchr(text, '=');
        if (!equal) continue;
        *equal = 0;
        char *key = trim(text);
        char *value = trim(equal + 1);
        size_t length = strlen(value);
        int quoted = length >= 2 && ((value[0] == '"' && value[length - 1] == '"') || (value[0] == '\'' && value[length - 1] == '\''));
        if (quoted) {
            value[length - 1] = 0;
            value++;
        }
        if (!strcmp(section, "general")) {
            if (!strcmp(key, "border_width")) border_width = clamp_int(atoi(value), 0, 20);
            else if (!strcmp(key, "default_width")) default_width = clamp_int(atoi(value), 100, 16000);
            else if (!strcmp(key, "default_height")) default_height = clamp_int(atoi(value), 100, 16000);
            else if (!strcmp(key, "workspaces")) workspace_count = clamp_int(atoi(value), 1, MAX_WS);
            else if (!strcmp(key, "sleep_timeout")) sleep_timeout = clamp_int(atoi(value), 0, 86400);
        } else if (!strcmp(section, "colors") && quoted) {
            if (!strcmp(key, "bg")) color_bg = (uint32_t)strtoul(value, NULL, 0);
            else if (!strcmp(key, "fg")) color_fg = (uint32_t)strtoul(value, NULL, 0);
            else if (!strcmp(key, "border")) color_border = (uint32_t)strtoul(value, NULL, 0);
            else if (!strcmp(key, "focus")) color_focus = (uint32_t)strtoul(value, NULL, 0);
        } else if (!strcmp(section, "monitors") && quoted) {
            if (!strcmp(key, "setup")) snprintf(setup_command, sizeof(setup_command), "%s", value);
            else if (!strcmp(key, "default")) snprintf(default_monitor, sizeof(default_monitor), "%s", value);
            else if (!strcmp(key, "order")) snprintf(monitor_order, sizeof(monitor_order), "%s", value);
        } else if (!strcmp(section, "autostart") && quoted && !strcmp(key, "cmd") && autostart_count < MAX_AUTOSTART) {
            autostart[autostart_count++] = strdup(value);
        } else if (!strcmp(section, "keys") && quoted) {
            add_keybinding(key, value);
        }
    }
    fclose(file);
    add_keybinding("Mod4+f", "fullscreen");
}

static double directional_score(double dx, double dy, int direction) {
    double primary = direction == 0 ? -dx : direction == 1 ? dx : direction == 2 ? -dy : dy;
    double secondary = direction < 2 ? fabs(dy) : fabs(dx);
    return primary > 0.5 ? primary + secondary * 2.0 : 1e30;
}


static void focus_monitor_output(Output *output) {
    if (!output) return;
    int width, height, x, y;
    if (!output_geometry(output, &width, &height, &x, &y)) return;
    double cx = x + width / 2.0;
    double cy = y + height / 2.0;
    wlr_cursor_warp(cursor, NULL, cx, cy);
    double sx, sy;
    struct wlr_scene_node *node = wlr_scene_node_at(&scene->tree.node, cx, cy, &sx, &sy);
    struct wlr_scene_surface *scene_surface = node ? scene_surface_from_node_018(node) : NULL;
    struct wlr_surface *root = scene_surface ? wlr_surface_get_root_surface(scene_surface->surface) : NULL;
    Client *client = root ? client_from_surface(root) : NULL;
    XClient *xclient = NULL;
    if (root && !client) {
        XClient *candidate;
        wl_list_for_each(candidate, &xclients, link) if (candidate->surface->surface == root) xclient = candidate;
    }
    if (client) focus_client(client);
    else if (xclient) focus_xclient(xclient);
    else {
        client = current_client(output);
        xclient = current_xclient(output);
        if (xclient && (!client || xclient->focus_order > client->focus_order)) focus_xclient(xclient);
        else focus_client(client);
    }
}

static void focus_direction(int direction) {
    Output *output = output_at(cursor->x, cursor->y);
    Client *source = current_client(output);
    XClient *source_x = current_xclient(output);
    if (source && source_x && source_x->focus_order > source->focus_order) source = NULL;
    else source_x = NULL;
    if (!source && !source_x) return;
    int width, height, ox, oy;
    output_geometry(output, &width, &height, &ox, &oy);
    double cx = source ? ox + source->x + source->width / 2.0 : source_x->x + source_x->width / 2.0;
    double cy = source ? oy + source->y + source->height / 2.0 : source_x->y + source_x->height / 2.0;
    double best_score = 1e30;
    Client *best_client = NULL;
    XClient *best_xclient = NULL;
    Client *client;
    wl_list_for_each(client, &clients, link) {
        if (client == source || client->output != output || !client_visible(client)) continue;
        double dx = ox + client->x + client->width / 2.0 - cx;
        double dy = oy + client->y + client->height / 2.0 - cy;
        double score = directional_score(dx, dy, direction);
        if (score < best_score) {
            best_score = score;
            best_client = client;
            best_xclient = NULL;
        }
    }
    XClient *xclient;
    wl_list_for_each(xclient, &xclients, link) {
        if (xclient == source_x || xclient->output != output || !xclient_visible(xclient)) continue;
        double dx = xclient->x + xclient->width / 2.0 - cx;
        double dy = xclient->y + xclient->height / 2.0 - cy;
        double score = directional_score(dx, dy, direction);
        if (score < best_score) {
            best_score = score;
            best_client = NULL;
            best_xclient = xclient;
        }
    }
    if (best_client) {
        focus_client(best_client);
        warp_client(best_client);
    } else if (best_xclient) {
        focus_xclient(best_xclient);
        warp_xclient(best_xclient);
    } else {
        Output *next = output_target(output, direction == 0 ? "left" : direction == 1 ? "right" : direction == 2 ? "up" : "down");
        if (next) focus_monitor_output(next);
    }
}

static void move_direction(int direction) {
    Output *output = output_at(cursor->x, cursor->y);
    Client *moving_client = current_client(output);
    XClient *moving_xclient = current_xclient(output);
    if (moving_client && moving_xclient && moving_xclient->focus_order > moving_client->focus_order) moving_client = NULL;
    else moving_xclient = NULL;
    if (!moving_client && !moving_xclient) return;
    int width, height, ox, oy;
    output_geometry(output, &width, &height, &ox, &oy);
    if (!output->tiling) {
        int x = moving_client ? moving_client->x : moving_xclient->x - ox;
        int y = moving_client ? moving_client->y : moving_xclient->y - oy;
        if (direction == 0) x -= 50;
        else if (direction == 1) x += 50;
        else if (direction == 2) y -= 50;
        else y += 50;
        int window_width = moving_client ? moving_client->width : moving_xclient->width;
        int window_height = moving_client ? moving_client->height : moving_xclient->height;
        x = clamp_int(x, output->work_x, output->work_x + (output->work_width > 0 ? output->work_width : width) - window_width - border_width * 2);
        y = clamp_int(y, output->work_y, output->work_y + (output->work_height > 0 ? output->work_height : height) - window_height - border_width * 2);
        if (moving_client) place_client(moving_client, x, y, window_width, window_height);
        else place_xclient(moving_xclient, x, y, window_width, window_height);
        arrange(output);
        if (moving_client) {
            focus_client(moving_client);
            warp_client(moving_client);
        } else {
            focus_xclient(moving_xclient);
            warp_xclient(moving_xclient);
        }
        return;
    }
    int unused_width, unused_height, unused_x, unused_y;
    (void)unused_width;
    (void)unused_height;
    (void)unused_x;
    (void)unused_y;
    double cx = moving_client ? ox + moving_client->x + moving_client->width / 2.0 : moving_xclient->x + moving_xclient->width / 2.0;
    double cy = moving_client ? oy + moving_client->y + moving_client->height / 2.0 : moving_xclient->y + moving_xclient->height / 2.0;
    double best_score = 1e30;
    Client *target_client = NULL;
    XClient *target_xclient = NULL;
    Client *client;
    wl_list_for_each(client, &clients, link) {
        if (client == moving_client || client->output != output || !client_visible(client)) continue;
        double dx = ox + client->x + client->width / 2.0 - cx;
        double dy = oy + client->y + client->height / 2.0 - cy;
        double score = directional_score(dx, dy, direction);
        if (score < best_score) {
            best_score = score;
            target_client = client;
            target_xclient = NULL;
        }
    }
    XClient *xclient;
    wl_list_for_each(xclient, &xclients, link) {
        if (xclient == moving_xclient || xclient->output != output || !xclient_visible(xclient)) continue;
        double dx = xclient->x + xclient->width / 2.0 - cx;
        double dy = xclient->y + xclient->height / 2.0 - cy;
        double score = directional_score(dx, dy, direction);
        if (score < best_score) {
            best_score = score;
            target_client = NULL;
            target_xclient = xclient;
        }
    }
    if (!target_client && !target_xclient) {
        Output *next = output_target(output, direction == 0 ? "left" : direction == 1 ? "right" : direction == 2 ? "up" : "down");
        if (!next) return;
        int nw, nh, nx, ny;
        if (!output_geometry(next, &nw, &nh, &nx, &ny)) return;
        if (moving_client) move_to_output(moving_client, next);
        else {
            move_xclient_to_output(moving_xclient, next);
        }
        return;
    }
    int source_tiled = moving_client ? !moving_client->floating && !moving_client->fullscreen : !moving_xclient->floating && !moving_xclient->fullscreen;
    int target_tiled = target_client ? !target_client->floating && !target_client->fullscreen : !target_xclient->floating && !target_xclient->fullscreen;
    if (output->tiling && source_tiled && target_tiled) {
        uint64_t order = moving_client ? moving_client->creation_order : moving_xclient->creation_order;
        if (moving_client) moving_client->creation_order = target_client ? target_client->creation_order : target_xclient->creation_order;
        else moving_xclient->creation_order = target_client ? target_client->creation_order : target_xclient->creation_order;
        if (target_client) target_client->creation_order = order;
        else target_xclient->creation_order = order;
        arrange(output);
        if (moving_client) {
            focus_client(moving_client);
            warp_client(moving_client);
        } else {
            focus_xclient(moving_xclient);
            warp_xclient(moving_xclient);
        }
        return;
    }
    int fx = moving_client ? ox + moving_client->x : moving_xclient->x;
    int fy = moving_client ? oy + moving_client->y : moving_xclient->y;
    int fw = moving_client ? moving_client->width : moving_xclient->width;
    int fh = moving_client ? moving_client->height : moving_xclient->height;
    int tx = target_client ? ox + target_client->x : target_xclient->x;
    int ty = target_client ? oy + target_client->y : target_xclient->y;
    int tw = target_client ? target_client->width : target_xclient->width;
    int th = target_client ? target_client->height : target_xclient->height;
    if (moving_client) {
        moving_client->floating = 1;
        place_client(moving_client, tx - ox, ty - oy, fw, fh);
    } else {
        moving_xclient->floating = 1;
        place_xclient(moving_xclient, tx - ox, ty - oy, fw, fh);
    }
    if (target_client) {
        target_client->floating = 1;
        place_client(target_client, fx - ox, fy - oy, tw, th);
    } else {
        target_xclient->floating = 1;
        place_xclient(target_xclient, fx - ox, fy - oy, tw, th);
    }
    arrange(output);
    if (moving_client) {
        focus_client(moving_client);
        warp_client(moving_client);
    } else {
        focus_xclient(moving_xclient);
        warp_xclient(moving_xclient);
    }
}

static Output *output_target(Output *from, const char *argument) {
    if (!from) return NULL;
    Output *list[MAX_OUTPUTS];
    size_t count = 0;
    Output *output;
    wl_list_for_each(output, &outputs, link) {
        if (count < MAX_OUTPUTS) list[count++] = output;
    }
    if (!count) return NULL;
    size_t index = 0;
    for (size_t i = 0; i < count; i++) if (list[i] == from) index = i;
    if (!strcmp(argument, "next")) return list[(index + 1) % count];
    if (!strcmp(argument, "prev")) return list[(index + count - 1) % count];
    if (!strcmp(argument, "left") || !strcmp(argument, "right") || !strcmp(argument, "up") || !strcmp(argument, "down")) {
        int fw, fh, fx, fy;
        output_geometry(from, &fw, &fh, &fx, &fy);
        double cx = fx + fw / 2.0;
        double cy = fy + fh / 2.0;
        int direction = !strcmp(argument, "left") ? 0 : !strcmp(argument, "right") ? 1 : !strcmp(argument, "up") ? 2 : 3;
        Output *best = NULL;
        double best_score = 1e30;
        for (size_t i = 0; i < count; i++) {
            if (list[i] == from) continue;
            int w, h, x, y;
            output_geometry(list[i], &w, &h, &x, &y);
            double dx = x + w / 2.0 - cx;
            double dy = y + h / 2.0 - cy;
            double primary = direction == 0 ? -dx : direction == 1 ? dx : direction == 2 ? -dy : dy;
            double secondary = direction < 2 ? (dy < 0 ? -dy : dy) : (dx < 0 ? -dx : dx);
            if (primary <= 0) continue;
            double score = primary + secondary * 2.0;
            if (score < best_score) {
                best = list[i];
                best_score = score;
            }
        }
        return best;
    }
    int width, height;
    if (sscanf(argument, "%dx%d", &width, &height) == 2) {
        for (size_t i = 0; i < count; i++) {
            int w, h, x, y;
            output_geometry(list[i], &w, &h, &x, &y);
            if (w == width && h == height) return list[i];
        }
    }
    char *end = NULL;
    long number = strtol(argument, &end, 10);
    if (end && *end == 0 && number >= 1 && (size_t)number <= count) return list[number - 1];
    for (size_t i = 0; i < count; i++) if (!strcmp(list[i]->name, argument)) return list[i];
    return NULL;
}

static void menu_activate(size_t index) {
    if (index >= menu_item_count) return;
    if (menu_items[index].xwayland) {
        XClient *wanted = menu_items[index].client;
        XClient *candidate;
        wl_list_for_each(candidate, &xclients, link) if (candidate == wanted) {
            focus_xclient(candidate);
            warp_xclient(candidate);
            return;
        }
    } else {
        Client *wanted = menu_items[index].client;
        Client *candidate;
        wl_list_for_each(candidate, &clients, link) if (candidate == wanted) {
            focus_client(candidate);
            warp_client(candidate);
            return;
        }
    }
}

static int handle_menu_output(int fd, uint32_t mask, void *data) {
    (void)data;
    if (mask & (WL_EVENT_HANGUP | WL_EVENT_ERROR)) {
        if (menu_source) {
            wl_event_source_remove(menu_source);
            menu_source = NULL;
        }
        close(fd);
        menu_fd = -1;
        if (menu_result_length) {
            menu_result[menu_result_length] = 0;
            char *end = NULL;
            long selected = strtol(menu_result, &end, 10);
            if (end != menu_result && selected >= 0) menu_activate((size_t)selected);
        }
        menu_result_length = 0;
        return 0;
    }
    for (;;) {
        char buffer[64];
        ssize_t count = read(fd, buffer, sizeof(buffer));
        if (count > 0) {
            size_t available = sizeof(menu_result) - 1 - menu_result_length;
            size_t copy = (size_t)count < available ? (size_t)count : available;
            memcpy(menu_result + menu_result_length, buffer, copy);
            menu_result_length += copy;
            continue;
        }
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
        if (count == 0) {
            if (menu_source) {
                wl_event_source_remove(menu_source);
                menu_source = NULL;
            }
            close(fd);
            menu_fd = -1;
            if (menu_result_length) {
                menu_result[menu_result_length] = 0;
                char *end = NULL;
                long selected = strtol(menu_result, &end, 10);
                if (end != menu_result && selected >= 0) menu_activate((size_t)selected);
            }
            menu_result_length = 0;
            return 0;
        }
        break;
    }
    return 0;
}

static int output_index(Output *target) {
    int index = 0;
    Output *output;
    wl_list_for_each(output, &outputs, link) {
        if (output == target) return index;
        index++;
    }
    return 0;
}


static void open_menu(void) {
    if (menu_fd >= 0) return;
    menu_item_count = 0;
    Client *client;
    wl_list_for_each(client, &clients, link) {
        if (!client->mapped) continue;
        if (menu_item_count >= 256) break;
        MenuItem *item = &menu_items[menu_item_count++];
        item->client = client;
        item->xwayland = 0;
        item->focus_order = client->focus_order;
        snprintf(item->title, sizeof(item->title), "[%d:%d] %s", output_index(client->output) + 1, client->workspace + 1, client->xdg->title ? client->xdg->title : "Wayland window");
    }
    XClient *xclient;
    wl_list_for_each(xclient, &xclients, link) {
        if (!xclient->mapped || menu_item_count >= 256) continue;
        MenuItem *item = &menu_items[menu_item_count++];
        item->client = xclient;
        item->xwayland = 1;
        item->focus_order = xclient->focus_order;
        snprintf(item->title, sizeof(item->title), "[%d:%d] %s", output_index(xclient->output) + 1, xclient->workspace + 1, xclient->surface->title ? xclient->surface->title : "XWayland window");
    }
    if (!menu_item_count) return;
    for (size_t i = 1; i < menu_item_count; i++) {
        MenuItem item = menu_items[i];
        size_t j = i;
        while (j > 0 && menu_items[j - 1].focus_order < item.focus_order) {
            menu_items[j] = menu_items[j - 1];
            j--;
        }
        menu_items[j] = item;
    }
    int input[2], output[2];
    if (pipe(input) < 0) return;
    if (pipe(output) < 0) {
        close(input[0]);
        close(input[1]);
        return;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(input[0]);
        close(input[1]);
        close(output[0]);
        close(output[1]);
        return;
    }
    if (pid == 0) {
        dup2(input[0], STDIN_FILENO);
        dup2(output[1], STDOUT_FILENO);
        close(input[0]);
        close(input[1]);
        close(output[0]);
        close(output[1]);
        execlp("rofi", "rofi", "-dmenu", "-i", "-p", "Windows", "-format", "i", "-selected-row", menu_item_count > 1 ? "1" : "0", (char *)NULL);
        _exit(127);
    }
    close(input[0]);
    close(output[1]);
    for (size_t i = 0; i < menu_item_count; i++) {
        char line[256];
        int length = snprintf(line, sizeof(line), "[%zu] %s\n", i, menu_items[i].title);
        if (length > 0) {
            size_t offset = 0;
            while (offset < (size_t)length) {
                ssize_t written = write(input[1], line + offset, (size_t)length - offset);
                if (written <= 0) break;
                offset += (size_t)written;
            }
        }
    }
    close(input[1]);
    int flags = fcntl(output[0], F_GETFL, 0);
    if (flags >= 0) fcntl(output[0], F_SETFL, flags | O_NONBLOCK);
    menu_fd = output[0];
    menu_result_length = 0;
    menu_source = wl_event_loop_add_fd(event_loop, menu_fd, WL_EVENT_READABLE | WL_EVENT_HANGUP, handle_menu_output, NULL);
    if (!menu_source) {
        close(menu_fd);
        menu_fd = -1;
    }
}

static void set_client_minimized(Client *client, int minimized) {
    if (!client || client->minimized == minimized) return;
    int was_focused = focused == client;
    client->minimized = minimized;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, minimized);
    arrange(client->output);
    if (minimized && was_focused) {
        Client *next = current_client(client->output);
        XClient *next_x = current_xclient(client->output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) {
            focus_xclient(next_x);
            warp_xclient(next_x);
        } else {
            focus_client(next);
            warp_client(next);
        }
    } else if (!minimized) {
        focus_client(client);
        warp_client(client);
    }
}

static void set_xclient_minimized(XClient *client, int minimized) {
    if (!client || client->minimized == minimized) return;
    client->minimized = minimized;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, minimized);
    wlr_xwayland_surface_set_minimized(client->surface, minimized);
    if (client->tree) wlr_scene_node_set_enabled(&client->tree->node, !minimized);
    update_xclient_decorations(client);
    arrange(client->output);
    if (minimized && focused_xclient == client) focus_xclient(NULL);
    else if (!minimized) {
        focus_xclient(client);
        warp_xclient(client);
    }
}

static void foreign_client_activate(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, foreign_activate);
    struct wlr_foreign_toplevel_handle_v1_activated_event *event = data;
    if (event->seat == seat) {
        focus_client(client);
        warp_client(client);
    }
}

static void foreign_client_close(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, foreign_close);
    wlr_xdg_toplevel_send_close(client->xdg);
}

static void foreign_client_fullscreen(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, foreign_fullscreen);
    struct wlr_foreign_toplevel_handle_v1_fullscreen_event *event = data;
    set_client_fullscreen(client, event->fullscreen);
}

static void foreign_client_maximize(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, foreign_maximize);
    struct wlr_foreign_toplevel_handle_v1_maximized_event *event = data;
    set_client_maximized(client, event->maximized);
}

static void foreign_client_minimize(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, foreign_minimize);
    struct wlr_foreign_toplevel_handle_v1_minimized_event *event = data;
    set_client_minimized(client, event->minimized);
}

static void foreign_xclient_activate(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, foreign_activate);
    struct wlr_foreign_toplevel_handle_v1_activated_event *event = data;
    if (event->seat == seat) {
        focus_xclient(client);
        warp_xclient(client);
    }
}

static void foreign_xclient_close(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, foreign_close);
    wlr_xwayland_surface_close(client->surface);
}

static void foreign_xclient_fullscreen(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, foreign_fullscreen);
    struct wlr_foreign_toplevel_handle_v1_fullscreen_event *event = data;
    set_xclient_fullscreen(client, event->fullscreen);
}

static void foreign_xclient_maximize(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, foreign_maximize);
    struct wlr_foreign_toplevel_handle_v1_maximized_event *event = data;
    set_xclient_maximized(client, event->maximized);
}

static void foreign_xclient_minimize(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, foreign_minimize);
    struct wlr_foreign_toplevel_handle_v1_minimized_event *event = data;
    set_xclient_minimized(client, event->minimized);
}

static void create_client_foreign(Client *client) {
    if (!foreign_manager || !client) return;
    client->foreign = wlr_foreign_toplevel_handle_v1_create(foreign_manager);
    if (!client->foreign) return;
    wlr_foreign_toplevel_handle_v1_set_title(client->foreign, client->xdg->title ? client->xdg->title : "");
    wlr_foreign_toplevel_handle_v1_set_app_id(client->foreign, client->xdg->app_id ? client->xdg->app_id : "");
    client->foreign_activate.notify = foreign_client_activate;
    client->foreign_close.notify = foreign_client_close;
    client->foreign_fullscreen.notify = foreign_client_fullscreen;
    client->foreign_maximize.notify = foreign_client_maximize;
    client->foreign_minimize.notify = foreign_client_minimize;
    wl_signal_add(&client->foreign->events.request_activate, &client->foreign_activate);
    wl_signal_add(&client->foreign->events.request_close, &client->foreign_close);
    wl_signal_add(&client->foreign->events.request_fullscreen, &client->foreign_fullscreen);
    wl_signal_add(&client->foreign->events.request_maximize, &client->foreign_maximize);
    wl_signal_add(&client->foreign->events.request_minimize, &client->foreign_minimize);
    wlr_foreign_toplevel_handle_v1_set_fullscreen(client->foreign, client->fullscreen);
    wlr_foreign_toplevel_handle_v1_set_maximized(client->foreign, client->maximized);
    wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, client->minimized);
    sync_foreign_output(client->foreign, &client->foreign_output, client->output);
}

static void create_xclient_foreign(XClient *client) {
    if (!foreign_manager || !client) return;
    client->foreign = wlr_foreign_toplevel_handle_v1_create(foreign_manager);
    if (!client->foreign) return;
    wlr_foreign_toplevel_handle_v1_set_title(client->foreign, client->surface->title ? client->surface->title : "");
    wlr_foreign_toplevel_handle_v1_set_app_id(client->foreign, client->surface->class ? client->surface->class : "");
    client->foreign_activate.notify = foreign_xclient_activate;
    client->foreign_close.notify = foreign_xclient_close;
    client->foreign_fullscreen.notify = foreign_xclient_fullscreen;
    client->foreign_maximize.notify = foreign_xclient_maximize;
    client->foreign_minimize.notify = foreign_xclient_minimize;
    wl_signal_add(&client->foreign->events.request_activate, &client->foreign_activate);
    wl_signal_add(&client->foreign->events.request_close, &client->foreign_close);
    wl_signal_add(&client->foreign->events.request_fullscreen, &client->foreign_fullscreen);
    wl_signal_add(&client->foreign->events.request_maximize, &client->foreign_maximize);
    wl_signal_add(&client->foreign->events.request_minimize, &client->foreign_minimize);
    wlr_foreign_toplevel_handle_v1_set_fullscreen(client->foreign, client->fullscreen);
    wlr_foreign_toplevel_handle_v1_set_maximized(client->foreign, client->maximized);
    wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, client->minimized);
    sync_foreign_output(client->foreign, &client->foreign_output, client->output);
}

static void destroy_client_foreign(Client *client) {
    if (!client || !client->foreign) return;
    wl_list_remove(&client->foreign_activate.link);
    wl_list_remove(&client->foreign_close.link);
    wl_list_remove(&client->foreign_fullscreen.link);
    wl_list_remove(&client->foreign_maximize.link);
    wl_list_remove(&client->foreign_minimize.link);
    wlr_foreign_toplevel_handle_v1_destroy(client->foreign);
    client->foreign = NULL;
}

static void destroy_xclient_foreign(XClient *client) {
    if (!client || !client->foreign) return;
    wl_list_remove(&client->foreign_activate.link);
    wl_list_remove(&client->foreign_close.link);
    wl_list_remove(&client->foreign_fullscreen.link);
    wl_list_remove(&client->foreign_maximize.link);
    wl_list_remove(&client->foreign_minimize.link);
    wlr_foreign_toplevel_handle_v1_destroy(client->foreign);
    client->foreign = NULL;
}

static void execute_command(const char *command) {
    if (locked) return;
    Output *output = output_at(cursor->x, cursor->y);
    Client *client = current_client(output);
    XClient *xclient = current_xclient(output);
    if (client && xclient && xclient->focus_order > client->focus_order) client = NULL;
    else xclient = NULL;
    if (!strcmp(command, "fullscreen")) {
        if (xclient) set_xclient_fullscreen(xclient, !xclient->fullscreen);
        else toggle_fullscreen(client);
    } else if (!strcmp(command, "minimize")) {
        if (xclient) set_xclient_minimized(xclient, !xclient->minimized);
        else toggle_minimize(client);
    } else if (!strcmp(command, "toggle-tiling")) {
        toggle_tiling(output);
    } else if (!strcmp(command, "toggle-floating")) {
        if (xclient) {
            xclient->floating = !xclient->floating;
            arrange(xclient->output);
        } else toggle_floating(client);
    } else if (!strcmp(command, "close-window")) {
        if (xclient) wlr_xwayland_surface_close(xclient->surface);
        else if (client) wlr_xdg_toplevel_send_close(client->xdg);
    } else if (!strcmp(command, "alt-tab")) {
        open_menu();
    } else if (!strcmp(command, "focus-left")) {
        focus_direction(0);
    } else if (!strcmp(command, "focus-right")) {
        focus_direction(1);
    } else if (!strcmp(command, "focus-up")) {
        focus_direction(2);
    } else if (!strcmp(command, "focus-down")) {
        focus_direction(3);
    } else if (!strcmp(command, "move-left")) {
        move_direction(0);
    } else if (!strcmp(command, "move-right")) {
        move_direction(1);
    } else if (!strcmp(command, "move-up")) {
        move_direction(2);
    } else if (!strcmp(command, "move-down")) {
        move_direction(3);
    } else if (!strncmp(command, "workspace ", 10)) {
        switch_workspace(output, atoi(command + 10) - 1);
    } else if (!strncmp(command, "move-to-workspace ", 18)) {
        int workspace = atoi(command + 18) - 1;
        if (workspace >= 0 && workspace < workspace_count) {
            if (xclient) {
                xclient->workspace = workspace;
                arrange(xclient->output);
                if (focused_xclient == xclient) focus_xclient(NULL);
            } else move_to_workspace(client, workspace);
        }
    } else if (!strncmp(command, "send-to-monitor ", 16)) {
        Output *target = output_target(output, command + 16);
        if (target && xclient && target != output) move_xclient_to_output(xclient, target);
        else if (target && client) move_to_output(client, target);
    } else if (!strncmp(command, "focus-monitor ", 14)) {
        Output *target = output_target(output, command + 14);
        if (target) focus_monitor_output(target);
    } else {
        spawn_command(command);
    }
}

static void handle_key(struct wl_listener *listener, void *data) {
    reset_idle_timer();
    Keyboard *state = wl_container_of(listener, state, key);
    struct wlr_keyboard_key_event *event = data;
    struct wlr_keyboard *keyboard = state->wlr;
    uint32_t modifiers = wlr_keyboard_get_modifiers(keyboard);
    const xkb_keysym_t *symbols;
    int count = xkb_state_key_get_syms(keyboard->xkb_state, event->keycode + 8, &symbols);
    int handled = 0;
    if (idle_notifier) wlr_idle_notifier_v1_notify_activity(idle_notifier, seat);
    if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED && !shortcuts_inhibited() && !locked) {
        for (int i = 0; i < count; i++) {
            for (size_t j = 0; j < keybinding_count; j++) {
                if (symbols[i] == keybindings[j].symbol && modifiers == keybindings[j].modifiers) {
                    execute_command(keybindings[j].command);
                    handled = 1;
                }
            }
        }
    }
    if (!handled) wlr_seat_keyboard_notify_key(seat, event->time_msec, event->keycode, event->state);
}

static void keyboard_modifiers(struct wl_listener *listener, void *data) {
    (void)data;
    Keyboard *keyboard = wl_container_of(listener, keyboard, modifiers);
    wlr_seat_set_keyboard(seat, keyboard->wlr);
    wlr_seat_keyboard_notify_modifiers(seat, &keyboard->wlr->modifiers);
}

static void handle_keyboard_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    Keyboard *state = wl_container_of(listener, state, destroy);
    if (wlr_seat_get_keyboard(seat) == state->wlr) wlr_seat_set_keyboard(seat, NULL);
    wl_list_remove(&state->key.link);
    wl_list_remove(&state->modifiers.link);
    wl_list_remove(&state->destroy.link);
    wl_list_remove(&state->link);
    free(state);
    uint32_t capabilities = WL_SEAT_CAPABILITY_POINTER;
    if (!wl_list_empty(&keyboards)) capabilities |= WL_SEAT_CAPABILITY_KEYBOARD;
    wlr_seat_set_capabilities(seat, capabilities);
}

static void new_keyboard(struct wlr_input_device *device) {
    struct wlr_keyboard *keyboard = wlr_keyboard_from_input_device(device);
    struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!context) return;
    struct xkb_keymap *keymap = xkb_keymap_new_from_names(context, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!keymap) {
        xkb_context_unref(context);
        return;
    }
    wlr_keyboard_set_keymap(keyboard, keymap);
    xkb_keymap_unref(keymap);
    xkb_context_unref(context);
    wlr_keyboard_set_repeat_info(keyboard, 25, 600);
    Keyboard *state = calloc(1, sizeof(*state));
    if (!state) return;
    state->wlr = keyboard;
    state->key.notify = handle_key;
    state->modifiers.notify = keyboard_modifiers;
    state->destroy.notify = handle_keyboard_destroy;
    wl_signal_add(&keyboard->events.key, &state->key);
    wl_signal_add(&keyboard->events.modifiers, &state->modifiers);
    wl_signal_add(&keyboard->base.events.destroy, &state->destroy);
    wl_list_insert(&keyboards, &state->link);
    wlr_seat_set_keyboard(seat, keyboard);
}

static void handle_new_input(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_input_device *device = data;
    if (device->type == WLR_INPUT_DEVICE_KEYBOARD) new_keyboard(device);
    else wlr_cursor_attach_input_device(cursor, device);
    uint32_t capabilities = WL_SEAT_CAPABILITY_POINTER;
    if (!wl_list_empty(&keyboards)) capabilities |= WL_SEAT_CAPABILITY_KEYBOARD;
    wlr_seat_set_capabilities(seat, capabilities);
}

static void update_drag(void) {
    if (!drag_mode) return;
    if (drag_xclient && drag_xclient->output) {
        int width, height, ox, oy;
        if (!output_geometry(drag_xclient->output, &width, &height, &ox, &oy)) return;
        int dx = (int)(cursor->x - drag_start_x);
        int dy = (int)(cursor->y - drag_start_y);
        if (drag_mode == 1 && drag_xclient->output->tiling && !drag_xclient->floating) return;
        int x = drag_origin_x - ox;
        int y = drag_origin_y - oy;
        int w = drag_origin_width;
        int h = drag_origin_height;
        int area_right = drag_xclient->output->work_x + (drag_xclient->output->work_width > 0 ? drag_xclient->output->work_width : width);
        int area_bottom = drag_xclient->output->work_y + (drag_xclient->output->work_height > 0 ? drag_xclient->output->work_height : height);
        drag_xclient->floating = 1;
        if (drag_mode == 1) {
            x = clamp_int(x + dx, drag_xclient->output->work_x, area_right - 80);
            y = clamp_int(y + dy, drag_xclient->output->work_y, area_bottom - 60);
        } else {
            if (drag_edges & WLR_EDGE_LEFT) {
                x = clamp_int(x + dx, drag_xclient->output->work_x, x + w - 100);
                w = drag_origin_width - (x - (drag_origin_x - ox));
            }
            if (drag_edges & WLR_EDGE_RIGHT) w = drag_origin_width + dx;
            if (drag_edges & WLR_EDGE_TOP) {
                y = clamp_int(y + dy, drag_xclient->output->work_y, y + h - 80);
                h = drag_origin_height - (y - (drag_origin_y - oy));
            }
            if (drag_edges & WLR_EDGE_BOTTOM) h = drag_origin_height + dy;
            w = clamp_int(w, 100, area_right - x);
            h = clamp_int(h, 80, area_bottom - y);
        }
        place_xclient(drag_xclient, x, y, w, h);
        arrange(drag_xclient->output);
        return;
    }
    if (!drag_client || !drag_client->output) return;
    int width, height, ox, oy;
    if (!output_geometry(drag_client->output, &width, &height, &ox, &oy)) return;
    int dx = (int)(cursor->x - drag_start_x);
    int dy = (int)(cursor->y - drag_start_y);
    if (drag_mode == 1 && drag_client->output->tiling && !drag_client->floating) return;
    int x = drag_origin_x;
    int y = drag_origin_y;
    int w = drag_origin_width;
    int h = drag_origin_height;
    int area_right = drag_client->output->work_x + (drag_client->output->work_width > 0 ? drag_client->output->work_width : width);
    int area_bottom = drag_client->output->work_y + (drag_client->output->work_height > 0 ? drag_client->output->work_height : height);
    drag_client->floating = 1;
    if (drag_mode == 1) {
        x = clamp_int(x + dx, drag_client->output->work_x, area_right - 80);
        y = clamp_int(y + dy, drag_client->output->work_y, area_bottom - 60);
    } else {
        if (drag_edges & WLR_EDGE_LEFT) {
            x = clamp_int(x + dx, drag_client->output->work_x, x + w - 100);
            w = drag_origin_width - (x - drag_origin_x);
        }
        if (drag_edges & WLR_EDGE_RIGHT) w = drag_origin_width + dx;
        if (drag_edges & WLR_EDGE_TOP) {
            y = clamp_int(y + dy, drag_client->output->work_y, y + h - 80);
            h = drag_origin_height - (y - drag_origin_y);
        }
        if (drag_edges & WLR_EDGE_BOTTOM) h = drag_origin_height + dy;
        w = clamp_int(w, 100, area_right - x);
        h = clamp_int(h, 80, area_bottom - y);
    }
    place_client(drag_client, x, y, w, h);
    arrange(drag_client->output);
}

static void begin_client_drag(Client *client, int mode, uint32_t edges, uint32_t button) {
    if (!client || !client->output) return;
    focus_client(client);
    drag_client = client;
    drag_xclient = NULL;
    drag_mode = mode;
    drag_edges = edges;
    drag_button = button;
    drag_start_x = cursor->x;
    drag_start_y = cursor->y;
    drag_origin_x = client->x;
    drag_origin_y = client->y;
    drag_origin_width = client->width;
    drag_origin_height = client->height;
    if (mode == 2) wlr_xdg_toplevel_set_resizing(client->xdg, true);
}

static void begin_xclient_drag(XClient *client, int mode, uint32_t edges, uint32_t button) {
    if (!client || !client->output) return;
    focus_xclient(client);
    drag_xclient = client;
    drag_client = NULL;
    drag_mode = mode;
    drag_edges = edges;
    drag_button = button;
    drag_start_x = cursor->x;
    drag_start_y = cursor->y;
    drag_origin_x = client->x;
    drag_origin_y = client->y;
    drag_origin_width = client->width;
    drag_origin_height = client->height;
}

static void notify_pointer_focus(uint32_t time_msec) {
    update_drag();
    double sx = 0;
    double sy = 0;
    struct wlr_scene_node *node = wlr_scene_node_at(&scene->tree.node, cursor->x, cursor->y, &sx, &sy);
    struct wlr_scene_surface *surface = node ? scene_surface_from_node_018(node) : NULL;
    if (surface && pointer_surface != surface->surface) {
        pointer_surface = surface->surface;
        wlr_seat_pointer_notify_enter(seat, pointer_surface, sx, sy);
        struct wlr_surface *root = wlr_surface_get_root_surface(pointer_surface);
        Client *client = client_from_surface(root);
        if (client) focus_client(client);
        else {
            XClient *xclient;
            int found = 0;
            wl_list_for_each(xclient, &xclients, link) if (xclient->surface->surface == root) {
                if (!xclient->surface->override_redirect) focus_xclient(xclient);
                found = 1;
            }
            if (!found && !locked) {
                LayerSurface *layer;
                wl_list_for_each(layer, &layer_surfaces, link) if (layer->surface->surface == root && layer->surface->current.keyboard_interactive != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
                    focus_client(NULL);
                    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
                    if (keyboard) wlr_seat_keyboard_notify_enter(seat, root, keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
                    else wlr_seat_keyboard_notify_enter(seat, root, NULL, 0, NULL);
                    update_shortcuts_inhibitors(root);
                }
            }
        }
    } else if (!surface && pointer_surface) {
        pointer_surface = NULL;
        wlr_seat_pointer_notify_clear_focus(seat);
    }
    if (surface) wlr_seat_pointer_notify_motion(seat, time_msec, sx, sy);
    else if (cursor_manager) wlr_cursor_set_xcursor(cursor, cursor_manager, "left_ptr");
}

static void handle_request_cursor(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_seat_pointer_request_set_cursor_event *event = data;
    if (!event->seat_client || !wlr_seat_client_validate_event_serial(event->seat_client, event->serial)) return;
    wlr_cursor_set_surface(cursor, event->surface, event->hotspot_x, event->hotspot_y);
}

static void handle_cursor_motion(struct wl_listener *listener, void *data) {
    (void)listener;
    reset_idle_timer();
    if (idle_notifier) wlr_idle_notifier_v1_notify_activity(idle_notifier, seat);
    struct wlr_pointer_motion_event *event = data;
    wlr_cursor_move(cursor, &event->pointer->base, event->delta_x, event->delta_y);
    notify_pointer_focus(event->time_msec);
}

static void handle_cursor_motion_absolute(struct wl_listener *listener, void *data) {
    (void)listener;
    reset_idle_timer();
    if (idle_notifier) wlr_idle_notifier_v1_notify_activity(idle_notifier, seat);
    struct wlr_pointer_motion_absolute_event *event = data;
    wlr_cursor_warp_absolute(cursor, &event->pointer->base, event->x, event->y);
    notify_pointer_focus(event->time_msec);
}

static void handle_cursor_button(struct wl_listener *listener, void *data) {
    (void)listener;
    reset_idle_timer();
    if (idle_notifier) wlr_idle_notifier_v1_notify_activity(idle_notifier, seat);
    struct wlr_pointer_button_event *event = data;
    double sx, sy;
    struct wlr_scene_node *node = wlr_scene_node_at(&scene->tree.node, cursor->x, cursor->y, &sx, &sy);
    struct wlr_scene_surface *surface_node = node ? scene_surface_from_node_018(node) : NULL;
    Client *client = surface_node ? client_from_surface(surface_node->surface) : NULL;
    XClient *xclient = NULL;
    if (surface_node && !client) {
        struct wlr_surface *root = wlr_surface_get_root_surface(surface_node->surface);
        XClient *candidate;
        wl_list_for_each(candidate, &xclients, link) if (candidate->surface->surface == root) xclient = candidate;
    }
    if (event->state == WL_POINTER_BUTTON_STATE_PRESSED) {
        struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
        uint32_t modifiers = keyboard ? wlr_keyboard_get_modifiers(keyboard) : 0;
        if (xclient && (modifiers & WLR_MODIFIER_ALT) && (event->button == BTN_LEFT || (event->button == BTN_RIGHT && (!xclient->output->tiling || xclient->floating)))) {
            begin_xclient_drag(xclient, event->button == BTN_LEFT ? 1 : 2, event->button == BTN_RIGHT ? WLR_EDGE_RIGHT | WLR_EDGE_BOTTOM : 0, event->button);
            return;
        }
        if (client && (modifiers & WLR_MODIFIER_ALT) && (event->button == BTN_LEFT || (event->button == BTN_RIGHT && (!client->output->tiling || client->floating)))) {
            begin_client_drag(client, event->button == BTN_LEFT ? 1 : 2, event->button == BTN_RIGHT ? WLR_EDGE_RIGHT | WLR_EDGE_BOTTOM : 0, event->button);
            return;
        }
        if (client) focus_client(client);
        else if (xclient && xclient_focusable(xclient)) focus_xclient(xclient);
    } else if (drag_mode && event->button == drag_button) {
        Client *dragged = drag_client;
        XClient *xdragged = drag_xclient;
        int mode = drag_mode;
        drag_mode = 0;
        drag_client = NULL;
        drag_xclient = NULL;
        drag_edges = 0;
        drag_button = 0;
        if (dragged && mode == 2) wlr_xdg_toplevel_set_resizing(dragged->xdg, false);
        if (xdragged && mode == 1) {
            Output *target_output = output_at(cursor->x, cursor->y);
            if (target_output && target_output != xdragged->output) {
                move_xclient_to_output(xdragged, target_output);
            } else if (xdragged->output && xdragged->output->tiling && !xdragged->floating) {
                int width, height, ox, oy;
                if (output_geometry(xdragged->output, &width, &height, &ox, &oy)) {
                    int work_width = xdragged->output->work_width > 0 ? xdragged->output->work_width : width;
                    int work_height = xdragged->output->work_height > 0 ? xdragged->output->work_height : height;
                    xdragged->floating = 1;
                    place_xclient(xdragged, clamp_int((int)cursor->x - ox - drag_origin_width / 2, xdragged->output->work_x, xdragged->output->work_x + work_width - 80), clamp_int((int)cursor->y - oy - drag_origin_height / 2, xdragged->output->work_y, xdragged->output->work_y + work_height - 60), drag_origin_width, drag_origin_height);
                    arrange(xdragged->output);
                }
            }
            focus_xclient(xdragged);
            warp_xclient(xdragged);
        }
        if (dragged && mode == 1) {
            Output *target_output = output_at(cursor->x, cursor->y);
            if (target_output && target_output != dragged->output) {
                move_to_output(dragged, target_output);
            } else if (dragged->output->tiling && !dragged->floating) {
                double tx, ty;
                struct wlr_scene_node *target_node = wlr_scene_node_at(&scene->tree.node, cursor->x, cursor->y, &tx, &ty);
                struct wlr_scene_surface *target_surface = target_node ? scene_surface_from_node_018(target_node) : NULL;
                Client *target = target_surface ? client_from_surface(target_surface->surface) : NULL;
                if (target && target != dragged) {
                    struct wl_list *a = &dragged->link;
                    struct wl_list *b = &target->link;
                    struct wl_list tmp;
                    wl_list_insert(a, &tmp);
                    wl_list_remove(a);
                    wl_list_insert(b, a);
                    wl_list_remove(b);
                    wl_list_insert(&tmp, b);
                    wl_list_remove(&tmp);
                }
            }
            arrange(dragged->output);
            focus_client(dragged);
            warp_client(dragged);
        }
        return;
    }
    wlr_seat_pointer_notify_button(seat, event->time_msec, event->button, event->state);
}

static void handle_cursor_axis(struct wl_listener *listener, void *data) {
    (void)listener;
    reset_idle_timer();
    if (idle_notifier) wlr_idle_notifier_v1_notify_activity(idle_notifier, seat);
    struct wlr_pointer_axis_event *event = data;
    wlr_seat_pointer_notify_axis(seat, event->time_msec, event->orientation, event->delta, event->delta_discrete, event->source, event->relative_direction);
}

static void handle_cursor_frame(struct wl_listener *listener, void *data) {
    (void)listener;
    (void)data;
    wlr_seat_pointer_notify_frame(seat);
}

static void handle_output_frame(struct wl_listener *listener, void *data) {
    (void)data;
    Output *output = wl_container_of(listener, output, frame);
    struct wlr_scene_output *scene_output = wlr_scene_get_scene_output(scene, output->wlr);
    if (scene_output) wlr_scene_output_commit(scene_output, NULL);
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (scene_output) wlr_scene_output_send_frame_done(scene_output, &now);
}

static void handle_output_request_state(struct wl_listener *listener, void *data) {
    Output *output = wl_container_of(listener, output, request_state);
    struct wlr_output_event_request_state *event = data;
    if (wlr_output_commit_state(output->wlr, event->state)) {
        configure_layer_surfaces(output);
        arrange(output);
        update_lock_backgrounds();
    }
}

static void handle_output_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    Output *output = wl_container_of(listener, output, destroy);
    int lost_focus = (focused && focused->output == output) || (focused_xclient && focused_xclient->output == output);
    if (focused && focused->output == output) {
        wlr_xdg_toplevel_set_activated(focused->xdg, false);
        update_client_decorations(focused);
        focused = NULL;
    }
    if (focused_xclient && focused_xclient->output == output) {
        wlr_xwayland_surface_activate(focused_xclient->surface, false);
        if (focused_xclient->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused_xclient->foreign, false);
        update_xclient_decorations(focused_xclient);
        focused_xclient = NULL;
    }
    if (lost_focus) wlr_seat_keyboard_notify_clear_focus(seat);
    wlr_output_layout_remove(output_layout, output->wlr);
    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->request_state.link);
    wl_list_remove(&output->destroy.link);
    wl_list_remove(&output->link);
    Output *fallback = first_output();
    Client *client, *temporary;
    wl_list_for_each_safe(client, temporary, &clients, link) {
        if (client->output != output) continue;
        if (client->fullscreen) {
            client->fullscreen = 0;
            client->x = client->old_x;
            client->y = client->old_y;
            client->width = client->old_width;
            client->height = client->old_height;
            wlr_xdg_toplevel_set_fullscreen(client->xdg, false);
            if (client->foreign) wlr_foreign_toplevel_handle_v1_set_fullscreen(client->foreign, false);
        }
        if (client->maximized) {
            client->maximized = 0;
            client->x = client->max_x;
            client->y = client->max_y;
            client->width = client->max_width;
            client->height = client->max_height;
            client->floating = client->max_floating;
            wlr_xdg_toplevel_set_maximized(client->xdg, false);
            if (client->foreign) wlr_foreign_toplevel_handle_v1_set_maximized(client->foreign, false);
        }
        if (client->minimized) {
            client->minimized = 0;
            if (client->foreign) wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, false);
        }
        sync_foreign_output(client->foreign, &client->foreign_output, fallback);
        client->output = fallback;
        if (fallback) {
            client->workspace = fallback->workspace;
            int width, height, x, y;
            if (output_geometry(fallback, &width, &height, &x, &y)) {
                int work_width = fallback->work_width > 0 ? fallback->work_width : width;
                int work_height = fallback->work_height > 0 ? fallback->work_height : height;
                client->x = fallback->work_x + (work_width - client->width) / 2;
                client->y = fallback->work_y + (work_height - client->height) / 2;
            }
        } else wlr_scene_node_set_enabled(&client->tree->node, false);
    }
    XClient *xclient, *xtemporary;
    wl_list_for_each_safe(xclient, xtemporary, &xclients, link) {
        if (xclient->output != output) continue;
        if (xclient->fullscreen) {
            xclient->fullscreen = 0;
            xclient->x = xclient->old_x;
            xclient->y = xclient->old_y;
            xclient->width = xclient->old_width;
            xclient->height = xclient->old_height;
            wlr_xwayland_surface_set_fullscreen(xclient->surface, false);
            if (xclient->foreign) wlr_foreign_toplevel_handle_v1_set_fullscreen(xclient->foreign, false);
        }
        if (xclient->maximized) {
            xclient->maximized = 0;
            xclient->x = xclient->max_x;
            xclient->y = xclient->max_y;
            xclient->width = xclient->max_width;
            xclient->height = xclient->max_height;
            xclient->floating = xclient->max_floating;
            wlr_xwayland_surface_set_maximized(xclient->surface, false);
            if (xclient->foreign) wlr_foreign_toplevel_handle_v1_set_maximized(xclient->foreign, false);
        }
        if (xclient->minimized) {
            xclient->minimized = 0;
            wlr_xwayland_surface_set_minimized(xclient->surface, false);
            if (xclient->foreign) wlr_foreign_toplevel_handle_v1_set_minimized(xclient->foreign, false);
        }
        sync_foreign_output(xclient->foreign, &xclient->foreign_output, fallback);
        xclient->output = fallback;
        if (fallback) {
            xclient->workspace = fallback->workspace;
            int width, height, x, y;
            if (output_geometry(fallback, &width, &height, &x, &y)) {
                int work_width = fallback->work_width > 0 ? fallback->work_width : width;
                int work_height = fallback->work_height > 0 ? fallback->work_height : height;
                place_xclient(xclient, fallback->work_x + (work_width - xclient->width) / 2, fallback->work_y + (work_height - xclient->height) / 2, xclient->width, xclient->height);
            }
        } else {
            if (xclient->tree) wlr_scene_node_set_enabled(&xclient->tree->node, false);
            if (xclient->decoration_tree) wlr_scene_node_set_enabled(&xclient->decoration_tree->node, false);
        }
    }
    LockSurface *lock_surface;
    wl_list_for_each(lock_surface, &lock_surfaces, link) {
        if (lock_surface->output != output) continue;
        if (fallback) {
            lock_surface->output = fallback;
            lock_surface->surface->output = fallback->wlr;
            int width, height, x, y;
            if (output_geometry(fallback, &width, &height, &x, &y)) {
                wlr_session_lock_surface_v1_configure(lock_surface->surface, width, height);
                wlr_scene_node_set_position(&lock_surface->tree->node, x, y);
            }
        } else {
            lock_surface->output = NULL;
            lock_surface->surface->output = NULL;
            if (lock_surface->tree) wlr_scene_node_set_enabled(&lock_surface->tree->node, false);
        }
    }
    LayerSurface *layer, *layer_tmp;
    wl_list_for_each_safe(layer, layer_tmp, &layer_surfaces, link) {
        if (layer->output != output) continue;
        if (fallback) {
            int index = layer->layer_index;
            if (index < 0 || index > 3) index = 2;
            layer->output = fallback;
            layer->surface->output = fallback->wlr;
            wlr_scene_node_reparent(&layer->scene->tree->node, fallback->layer_trees[index]);
        } else {
            wlr_layer_surface_v1_destroy(layer->surface);
        }
    }
    if (output->background) wlr_scene_node_destroy(&output->background->node);
    if (output->lock_background) wlr_scene_node_destroy(&output->lock_background->node);
    for (int i = 0; i < 4; i++) if (output->layer_trees[i]) wlr_scene_node_destroy(&output->layer_trees[i]->node);
    free(output);
    if (fallback) {
        configure_layer_surfaces(fallback);
        arrange(fallback);
        Client *next = current_client(fallback);
        XClient *next_x = current_xclient(fallback);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) {
            focus_xclient(next_x);
            warp_xclient(next_x);
        } else if (next) {
            focus_client(next);
            warp_client(next);
        }
    } else if (lost_focus) {
        wlr_seat_keyboard_notify_clear_focus(seat);
    }
    publish_output_configuration();
    update_lock_backgrounds();
}

static void handle_new_output(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_output *wlr = data;
    int output_count = 0;
    Output *existing_output;
    wl_list_for_each(existing_output, &outputs, link) output_count++;
    if (output_count >= MAX_OUTPUTS) return;
    if (!wlr_output_init_render(wlr, allocator, renderer)) return;
    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, true);
    struct wlr_output_mode *mode = wlr_output_preferred_mode(wlr);
    if (mode) wlr_output_state_set_mode(&state, mode);
    bool committed = wlr_output_commit_state(wlr, &state);
    wlr_output_state_finish(&state);
    if (!committed) return;
    Output *output = calloc(1, sizeof(*output));
    if (!output) return;
    output->wlr = wlr;
    output->workspace = 0;
    output->tiling = 1;
    float bg[4];
    rgba(color_bg, bg);
    output->background = wlr_scene_rect_create(background_tree, 1, 1, bg);
    for (int i = 0; i < 4; i++) output->layer_trees[i] = wlr_scene_tree_create(layer_groups[i]);
    if (!output->background || !output->layer_trees[0] || !output->layer_trees[1] || !output->layer_trees[2] || !output->layer_trees[3]) {
        if (output->background) wlr_scene_node_destroy(&output->background->node);
        for (int i = 0; i < 4; i++) if (output->layer_trees[i]) wlr_scene_node_destroy(&output->layer_trees[i]->node);
        free(output);
        return;
    }
    snprintf(output->name, sizeof(output->name), "%s", wlr->name);
    wl_list_insert(outputs.prev, &output->link);
    wlr_output_layout_add_auto(output_layout, wlr);
    reorder_outputs();
    if (default_monitor[0]) {
        Output *preferred = output_target(first_output(), default_monitor);
        if (preferred == output) {
            int width, height, x, y;
            if (output_geometry(output, &width, &height, &x, &y)) wlr_cursor_warp(cursor, NULL, x + width / 2.0, y + height / 2.0);
        }
    }
    output->frame.notify = handle_output_frame;
    output->request_state.notify = handle_output_request_state;
    output->destroy.notify = handle_output_destroy;
    wl_signal_add(&wlr->events.frame, &output->frame);
    wl_signal_add(&wlr->events.request_state, &output->request_state);
    wl_signal_add(&wlr->events.destroy, &output->destroy);
    wlr_cursor_attach_output_layout(cursor, output_layout);
    if (cursor_manager) wlr_cursor_set_xcursor(cursor, cursor_manager, "left_ptr");
    configure_layer_surfaces(output);
    arrange(output);
    if (locked) {
        LockSurface *lock_surface;
        wl_list_for_each(lock_surface, &lock_surfaces, link) if (!lock_surface->output) {
            lock_surface->output = output;
            lock_surface->surface->output = output->wlr;
            int width, height, x, y;
            if (output_geometry(output, &width, &height, &x, &y)) {
                wlr_session_lock_surface_v1_configure(lock_surface->surface, width, height);
                wlr_scene_node_set_position(&lock_surface->tree->node, x, y);
                wlr_scene_node_set_enabled(&lock_surface->tree->node, true);
            }
        }
    }
    publish_output_configuration();
    update_lock_backgrounds();
}

static void handle_toplevel_map(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, map);
    client->mapped = 1;
    if (!client->creation_order) client->creation_order = ++creation_counter;
    arrange(client->output);
    focus_client(client);
}

static void handle_toplevel_unmap(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, unmap);
    client->mapped = 0;
    if (focused == client) {
        Client *next = current_client(client->output);
        XClient *next_x = current_xclient(client->output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) {
            focus_xclient(next_x);
            warp_xclient(next_x);
        } else {
            focus_client(next);
            warp_client(next);
        }
    }
    arrange(client->output);
}

static void handle_toplevel_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, destroy);
    Output *output = client->output;
    if (drag_client == client) {
        drag_client = NULL;
        drag_mode = 0;
    }
    if (focused == client) focus_client(NULL);
    wl_list_remove(&client->map.link);
    wl_list_remove(&client->unmap.link);
    wl_list_remove(&client->destroy.link);
    wl_list_remove(&client->request_fullscreen.link);
    wl_list_remove(&client->request_move.link);
    wl_list_remove(&client->request_resize.link);
    wl_list_remove(&client->request_minimize.link);
    wl_list_remove(&client->request_maximize.link);
    wl_list_remove(&client->commit.link);
    if (client->decoration_tree) wlr_scene_node_destroy(&client->decoration_tree->node);
    wl_list_remove(&client->link);
    destroy_client_foreign(client);
    free(client);
    arrange(output);
    if (output) {
        Client *next = current_client(output);
        XClient *next_x = current_xclient(output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) focus_xclient(next_x);
        else focus_client(next);
    }
}

static void handle_toplevel_commit(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, commit);
    if (client->foreign) {
        wlr_foreign_toplevel_handle_v1_set_title(client->foreign, client->xdg->title ? client->xdg->title : "");
        wlr_foreign_toplevel_handle_v1_set_app_id(client->foreign, client->xdg->app_id ? client->xdg->app_id : "");
    }
    if (client->xdg->base->initial_commit) wlr_xdg_toplevel_set_size(client->xdg, client->width, client->height);
}

static void handle_request_fullscreen(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, request_fullscreen);
    (void)data;
    set_client_fullscreen(client, client->xdg->requested.fullscreen);
}

static void handle_toplevel_request_move(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, request_move);
    struct wlr_xdg_toplevel_move_event *event = data;
    if (!wlr_seat_validate_pointer_grab_serial(seat, client->xdg->base->surface, event->serial)) return;
    begin_client_drag(client, 1, 0, BTN_LEFT);
}

static void handle_toplevel_request_resize(struct wl_listener *listener, void *data) {
    Client *client = wl_container_of(listener, client, request_resize);
    struct wlr_xdg_toplevel_resize_event *event = data;
    if (!wlr_seat_validate_pointer_grab_serial(seat, client->xdg->base->surface, event->serial)) return;
    begin_client_drag(client, 2, event->edges, BTN_LEFT);
}

static void handle_toplevel_request_maximize(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, request_maximize);
    set_client_maximized(client, client->xdg->requested.maximized);
}

static void handle_toplevel_request_minimize(struct wl_listener *listener, void *data) {
    (void)data;
    Client *client = wl_container_of(listener, client, request_minimize);
    if (client->minimized) return;
    int was_focused = focused == client;
    client->minimized = 1;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_minimized(client->foreign, true);
    arrange(client->output);
    if (was_focused) {
        Client *next = current_client(client->output);
        XClient *next_x = current_xclient(client->output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) {
            focus_xclient(next_x);
            warp_xclient(next_x);
        } else {
            focus_client(next);
            warp_client(next);
        }
    }
}

static void handle_new_toplevel(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_xdg_toplevel *toplevel = data;
    Client *client = calloc(1, sizeof(*client));
    if (!client) return;
    client->xdg = toplevel;
    wlr_xdg_toplevel_set_wm_capabilities(toplevel, (1 << WLR_XDG_TOPLEVEL_WM_CAPABILITIES_WINDOW_MENU) | (1 << WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MAXIMIZE) | (1 << WLR_XDG_TOPLEVEL_WM_CAPABILITIES_FULLSCREEN) | (1 << WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MINIMIZE));
    client->output = output_at(cursor->x, cursor->y);
    if (!client->output) client->output = first_output();
    client->workspace = client->output ? client->output->workspace : 0;
    client->width = default_width;
    client->height = default_height;
    client->fw = default_width;
    client->fh = default_height;
    client->floating = toplevel->parent != NULL;
    if (toplevel->parent) {
        Client *parent;
        wl_list_for_each(parent, &clients, link) if (parent->xdg == toplevel->parent) {
            client->output = parent->output;
            client->workspace = parent->workspace;
            client->fx = parent->fx + (parent->fw - client->fw) / 2;
            client->fy = parent->fy + (parent->fh - client->fh) / 2;
            break;
        }
    }
    if (client->output && !toplevel->parent) {
        int width, height, ox, oy;
        if (output_geometry(client->output, &width, &height, &ox, &oy)) {
            int work_width = client->output->work_width > 0 ? client->output->work_width : width;
            int work_height = client->output->work_height > 0 ? client->output->work_height : height;
            client->fx = client->output->work_x + (work_width - client->fw) / 2;
            client->fy = client->output->work_y + (work_height - client->fh) / 2;
        }
    }
    client->x = client->fx;
    client->y = client->fy;
    client->width = client->fw;
    client->height = client->fh;
    client->tree = wlr_scene_xdg_surface_create(windows_tree, toplevel->base);
    if (!client->tree) {
        free(client);
        return;
    }
    wlr_scene_node_set_enabled(&client->tree->node, false);
    client->decoration_tree = wlr_scene_tree_create(windows_tree);
    if (!client->decoration_tree) {
        wlr_scene_node_destroy(&client->tree->node);
        free(client);
        return;
    }
    float border_color[4];
    rgba(color_border, border_color);
    for (int i = 0; i < 4; i++) {
        client->borders[i] = wlr_scene_rect_create(client->decoration_tree, 1, 1, border_color);
        if (!client->borders[i]) {
            wlr_scene_node_destroy(&client->decoration_tree->node);
            wlr_scene_node_destroy(&client->tree->node);
            free(client);
            return;
        }
    }
    wlr_scene_node_set_enabled(&client->decoration_tree->node, false);
    client->map.notify = handle_toplevel_map;
    client->unmap.notify = handle_toplevel_unmap;
    client->destroy.notify = handle_toplevel_destroy;
    client->request_fullscreen.notify = handle_request_fullscreen;
    client->request_move.notify = handle_toplevel_request_move;
    client->request_resize.notify = handle_toplevel_request_resize;
    client->request_minimize.notify = handle_toplevel_request_minimize;
    client->request_maximize.notify = handle_toplevel_request_maximize;
    client->commit.notify = handle_toplevel_commit;
    wl_signal_add(&toplevel->base->surface->events.map, &client->map);
    wl_signal_add(&toplevel->base->surface->events.unmap, &client->unmap);
    wl_signal_add(&toplevel->events.destroy, &client->destroy);
    wl_signal_add(&toplevel->events.request_fullscreen, &client->request_fullscreen);
    wl_signal_add(&toplevel->events.request_move, &client->request_move);
    wl_signal_add(&toplevel->events.request_resize, &client->request_resize);
    wl_signal_add(&toplevel->events.request_minimize, &client->request_minimize);
    wl_signal_add(&toplevel->events.request_maximize, &client->request_maximize);
    wl_signal_add(&toplevel->base->surface->events.commit, &client->commit);
    wl_list_insert(clients.prev, &client->link);
    create_client_foreign(client);
    if (toplevel->parent) {
        Client *parent;
        wl_list_for_each(parent, &clients, link) if (client->foreign && parent != client && parent->xdg == toplevel->parent && parent->foreign) wlr_foreign_toplevel_handle_v1_set_parent(client->foreign, parent->foreign);
    }
}

static void focus_xclient(XClient *client) {
    if ((locked && client) || (client && !xclient_focusable(client))) return;
    if (focused) {
        wlr_xdg_toplevel_set_activated(focused->xdg, false);
        if (focused->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused->foreign, false);
        update_client_decorations(focused);
        focused = NULL;
    }
    Output *previous_output = focused_xclient ? focused_xclient->output : NULL;
    if (focused_xclient && focused_xclient != client) {
        wlr_xwayland_surface_activate(focused_xclient->surface, false);
        if (focused_xclient->foreign) wlr_foreign_toplevel_handle_v1_set_activated(focused_xclient->foreign, false);
        update_xclient_decorations(focused_xclient);
    }
    focused_xclient = client;
    if (!client) {
        Output *target_output = previous_output ? previous_output : first_output();
        Client *fallback = target_output ? current_client(target_output) : NULL;
        XClient *fallback_x = target_output ? current_xclient(target_output) : NULL;
        if (fallback_x && (!fallback || fallback_x->focus_order > fallback->focus_order)) {
            focus_xclient(fallback_x);
            warp_xclient(fallback_x);
        } else if (fallback) {
            focus_client(fallback);
            warp_client(fallback);
        } else {
            wlr_seat_keyboard_notify_clear_focus(seat);
            update_shortcuts_inhibitors(NULL);
        }
        return;
    }
    if (client->workspace != client->output->workspace) {
        client->output->workspace = client->workspace;
        arrange(client->output);
    }
    if (client->minimized) {
        client->minimized = 0;
        wlr_xwayland_surface_set_minimized(client->surface, false);
        wlr_scene_node_set_enabled(&client->tree->node, true);
    }
    client->focus_order = ++focus_counter;
    wlr_scene_node_raise_to_top(&client->tree->node);
    update_xclient_decorations(client);
    wlr_xwayland_surface_activate(client->surface, true);
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_activated(client->foreign, true);
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
    if (keyboard) wlr_seat_keyboard_notify_enter(seat, client->surface->surface, keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
    else wlr_seat_keyboard_notify_enter(seat, client->surface->surface, NULL, 0, NULL);
    update_shortcuts_inhibitors(client->surface->surface);
}

static void handle_xwayland_associate(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, associate);
    if (client->associated || !client->surface->surface) return;
    client->associated = 1;
    wl_signal_add(&client->surface->surface->events.map, &client->map);
    wl_signal_add(&client->surface->surface->events.unmap, &client->unmap);
}

static void handle_xwayland_dissociate(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, dissociate);
    if (!client->associated) return;
    wl_list_remove(&client->map.link);
    wl_list_remove(&client->unmap.link);
    client->associated = 0;
    client->mapped = 0;
    if (focused_xclient == client) focus_xclient(NULL);
    if (client->tree) {
        wlr_scene_node_destroy(&client->tree->node);
        client->tree = NULL;
    }
    if (client->decoration_tree) {
        wlr_scene_node_destroy(&client->decoration_tree->node);
        client->decoration_tree = NULL;
    }
    arrange(client->output);
}

static void handle_xwayland_map(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, map);
    if (!client->surface->surface) return;
    client->mapped = 1;
    if (!client->creation_order) client->creation_order = ++creation_counter;
    int output_width, output_height, output_x, output_y;
    if (client->output && output_geometry(client->output, &output_width, &output_height, &output_x, &output_y) && (client->fw < 100 || client->fh < 80)) {
        client->fw = client->surface->width >= 100 ? client->surface->width : default_width;
        client->fh = client->surface->height >= 80 ? client->surface->height : default_height;
        client->fx = client->surface->x - output_x;
        client->fy = client->surface->y - output_y;
    }
    client->tree = wlr_scene_subsurface_tree_create(windows_tree, client->surface->surface);
    if (!client->tree) return;
    client->decoration_tree = wlr_scene_tree_create(windows_tree);
    if (!client->decoration_tree) {
        wlr_scene_node_destroy(&client->tree->node);
        client->tree = NULL;
        return;
    }
    float border_color[4];
    rgba(color_border, border_color);
    for (int i = 0; i < 4; i++) {
        client->borders[i] = wlr_scene_rect_create(client->decoration_tree, 1, 1, border_color);
        if (!client->borders[i]) {
            wlr_scene_node_destroy(&client->decoration_tree->node);
            wlr_scene_node_destroy(&client->tree->node);
            client->decoration_tree = NULL;
            client->tree = NULL;
            return;
        }
    }
    if (!client->creation_order) client->creation_order = ++creation_counter;
    client->output = output_at(client->surface->x, client->surface->y);
    client->workspace = client->output ? client->output->workspace : 0;
    if (client->surface->parent) {
        XClient *parent;
        wl_list_for_each(parent, &xclients, link) if (parent->surface == client->surface->parent) {
            client->output = parent->output;
            client->workspace = parent->workspace;
            client->floating = 1;
            if (client->foreign && parent->foreign) wlr_foreign_toplevel_handle_v1_set_parent(client->foreign, parent->foreign);
            break;
        }
    }
    client->x = client->surface->x;
    client->y = client->surface->y;
    client->width = client->surface->width > 0 ? client->surface->width : default_width;
    client->height = client->surface->height > 0 ? client->surface->height : default_height;
    if (client->surface->override_redirect || client->surface->parent || client->surface->modal) client->floating = 1;
    if (client->surface->parent) {
        client->x = client->surface->parent->x + (client->surface->parent->width - client->width) / 2;
        client->y = client->surface->parent->y + (client->surface->parent->height - client->height) / 2;
    }
    client->old_x = client->x;
    client->old_y = client->y;
    client->old_width = client->width;
    client->old_height = client->height;
    wlr_scene_node_set_position(&client->tree->node, client->x, client->y);
    wlr_scene_node_set_enabled(&client->tree->node, !client->surface->minimized);
    update_xclient_decorations(client);
    arrange(client->output);
    if (!client->surface->override_redirect) focus_xclient(client);
    else {
        wlr_scene_node_raise_to_top(&client->tree->node);
        update_xclient_decorations(client);
    }
}

static void handle_xwayland_request_move(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, request_move);
    begin_xclient_drag(client, 1, 0, BTN_LEFT);
}

static void handle_xwayland_request_resize(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, request_resize);
    struct wlr_xwayland_resize_event *event = data;
    begin_xclient_drag(client, 2, event->edges, BTN_LEFT);
}

static void handle_xwayland_request_activate(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, request_activate);
    focus_xclient(client);
    warp_xclient(client);
}

static void handle_xwayland_request_configure(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, request_configure);
    struct wlr_xwayland_surface_configure_event *event = data;
    if (client->fullscreen || client->minimized) return;
    if (client->output && (!client->output->tiling || client->floating)) {
        client->x = event->x;
        client->y = event->y;
        client->width = clamp_int(event->width, 100, 16000);
        client->height = clamp_int(event->height, 80, 16000);
    }
    wlr_xwayland_surface_configure(client->surface, client->x, client->y, client->width, client->height);
    if (client->tree) wlr_scene_node_set_position(&client->tree->node, client->x, client->y);
    update_xclient_decorations(client);
}

static void set_xclient_fullscreen(XClient *client, int fullscreen) {
    if (!client) return;
    if (client->fullscreen == fullscreen) {
        if (client->foreign) wlr_foreign_toplevel_handle_v1_set_fullscreen(client->foreign, fullscreen);
        wlr_xwayland_surface_set_fullscreen(client->surface, fullscreen);
        return;
    }
    client->fullscreen = fullscreen;
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_fullscreen(client->foreign, fullscreen);
    if (client->fullscreen) {
        client->old_x = client->x;
        client->old_y = client->y;
        client->old_width = client->width;
        client->old_height = client->height;
        int width, height, x, y;
        if (client->output && output_geometry(client->output, &width, &height, &x, &y)) {
            client->x = x;
            client->y = y;
            client->width = width;
            client->height = height;
        }
    } else {
        client->x = client->old_x;
        client->y = client->old_y;
        client->width = client->old_width;
        client->height = client->old_height;
    }
    wlr_xwayland_surface_set_fullscreen(client->surface, client->fullscreen);
    wlr_xwayland_surface_configure(client->surface, client->x, client->y, client->width, client->height);
    if (client->tree) wlr_scene_node_set_position(&client->tree->node, client->x, client->y);
}

static void handle_xwayland_request_maximize(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, request_maximize);
    set_xclient_maximized(client, client->surface->maximized_vert || client->surface->maximized_horz);
}

static void handle_xwayland_request_fullscreen(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, request_fullscreen);
    set_xclient_fullscreen(client, client->surface->fullscreen);
}

static void handle_xwayland_request_minimize(struct wl_listener *listener, void *data) {
    XClient *client = wl_container_of(listener, client, request_minimize);
    struct wlr_xwayland_minimize_event *event = data;
    set_xclient_minimized(client, event->minimize);
}

static void handle_xwayland_title(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, set_title);
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_title(client->foreign, client->surface->title ? client->surface->title : "");
}

static void handle_xwayland_class(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, set_class);
    if (client->foreign) wlr_foreign_toplevel_handle_v1_set_app_id(client->foreign, client->surface->class ? client->surface->class : "");
}

static void handle_xwayland_unmap(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, unmap);
    client->mapped = 0;
    if (focused_xclient == client) focus_xclient(NULL);
    if (client->tree) {
        wlr_scene_node_destroy(&client->tree->node);
        client->tree = NULL;
    }
    if (client->decoration_tree) {
        wlr_scene_node_destroy(&client->decoration_tree->node);
        client->decoration_tree = NULL;
    }
    arrange(client->output);
}

static void handle_xwayland_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, destroy);
    if (focused_xclient == client) focus_xclient(NULL);
    if (drag_xclient == client) {
        drag_xclient = NULL;
        drag_mode = 0;
    }
    if (client->tree) wlr_scene_node_destroy(&client->tree->node);
    if (client->decoration_tree) wlr_scene_node_destroy(&client->decoration_tree->node);
    if (client->associated) {
        wl_list_remove(&client->map.link);
        wl_list_remove(&client->unmap.link);
    }
    wl_list_remove(&client->associate.link);
    wl_list_remove(&client->dissociate.link);
    wl_list_remove(&client->destroy.link);
    wl_list_remove(&client->request_configure.link);
    wl_list_remove(&client->request_move.link);
    wl_list_remove(&client->request_resize.link);
    wl_list_remove(&client->request_activate.link);
    wl_list_remove(&client->request_fullscreen.link);
    wl_list_remove(&client->request_minimize.link);
    wl_list_remove(&client->request_maximize.link);
    wl_list_remove(&client->set_title.link);
    wl_list_remove(&client->set_class.link);
    wl_list_remove(&client->link);
    Output *output = client->output;
    destroy_xclient_foreign(client);
    free(client);
    if (output) {
        arrange(output);
        Client *next = current_client(output);
        XClient *next_x = current_xclient(output);
        if (next_x && (!next || next_x->focus_order > next->focus_order)) focus_xclient(next_x);
        else if (next) focus_client(next);
    }
}

static void handle_new_xwayland_surface(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_xwayland_surface *surface = data;
    XClient *client = calloc(1, sizeof(*client));
    if (!client) return;
    client->surface = surface;
    client->associate.notify = handle_xwayland_associate;
    client->dissociate.notify = handle_xwayland_dissociate;
    client->map.notify = handle_xwayland_map;
    client->unmap.notify = handle_xwayland_unmap;
    client->destroy.notify = handle_xwayland_destroy;
    client->request_configure.notify = handle_xwayland_request_configure;
    client->request_move.notify = handle_xwayland_request_move;
    client->request_resize.notify = handle_xwayland_request_resize;
    client->request_activate.notify = handle_xwayland_request_activate;
    client->request_fullscreen.notify = handle_xwayland_request_fullscreen;
    client->request_minimize.notify = handle_xwayland_request_minimize;
    client->request_maximize.notify = handle_xwayland_request_maximize;
    client->set_title.notify = handle_xwayland_title;
    client->set_class.notify = handle_xwayland_class;
    wl_signal_add(&surface->events.associate, &client->associate);
    wl_signal_add(&surface->events.dissociate, &client->dissociate);
    wl_signal_add(&surface->events.destroy, &client->destroy);
    wl_signal_add(&surface->events.request_configure, &client->request_configure);
    wl_signal_add(&surface->events.request_move, &client->request_move);
    wl_signal_add(&surface->events.request_resize, &client->request_resize);
    wl_signal_add(&surface->events.request_activate, &client->request_activate);
    wl_signal_add(&surface->events.request_fullscreen, &client->request_fullscreen);
    wl_signal_add(&surface->events.request_minimize, &client->request_minimize);
    wl_signal_add(&surface->events.request_maximize, &client->request_maximize);
    wl_signal_add(&surface->events.set_title, &client->set_title);
    wl_signal_add(&surface->events.set_class, &client->set_class);
    wl_list_insert(xclients.prev, &client->link);
    create_xclient_foreign(client);
}

static void handle_xwayland_ready(struct wl_listener *listener, void *data) {
    (void)listener;
    (void)data;
    wlr_xwayland_set_seat(xwayland, seat);
    xwayland_ready = 1;
    update_xwayland_workareas();
    if (xwayland->display_name) setenv("DISPLAY", xwayland->display_name, 1);
    if (!autostart_started) {
        run_autostart();
        autostart_started = 1;
    }
}

static int set_output_power(Output *output, int enabled) {
    if (!output) return 0;
    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, enabled);
    bool result = wlr_output_commit_state(output->wlr, &state);
    wlr_output_state_finish(&state);
    return result;
}

static void power_outputs(int enabled) {
    Output *output;
    wl_list_for_each(output, &outputs, link) set_output_power(output, enabled);
    outputs_powered_off = !enabled;
}

static int idle_timeout(void *data) {
    (void)data;
    if (idle_inhibit_manager && !wl_list_empty(&idle_inhibit_manager->inhibitors)) return 0;
    if (sleep_timeout > 0) power_outputs(0);
    return 0;
}

static void reset_idle_timer(void) {
    if (outputs_powered_off) power_outputs(1);
    if (idle_timer) {
        if (sleep_timeout > 0 && (!idle_inhibit_manager || wl_list_empty(&idle_inhibit_manager->inhibitors))) wl_event_source_timer_update(idle_timer, sleep_timeout * 1000);
        else wl_event_source_timer_update(idle_timer, -1);
    }
}

static void reorder_outputs(void) {
    if (!monitor_order[0]) return;
    Output *ordered[MAX_OUTPUTS];
    int used[MAX_OUTPUTS] = {0};
    int widths[MAX_OUTPUTS] = {0};
    int heights[MAX_OUTPUTS] = {0};
    size_t count = 0;
    Output *output;
    char config[sizeof(monitor_order)];
    snprintf(config, sizeof(config), "%s", monitor_order);
    char *save = NULL;
    for (char *token = strtok_r(config, " ,", &save); token && count < MAX_OUTPUTS; token = strtok_r(NULL, " ,", &save)) {
        int target_width = 0, target_height = 0;
        int has_size = sscanf(token, "%dx%d", &target_width, &target_height) == 2;
        size_t index = 0;
        wl_list_for_each(output, &outputs, link) {
            if (index >= MAX_OUTPUTS) break;
            int width, height, x, y;
            output_geometry(output, &width, &height, &x, &y);
            int match = !strcmp(output->name, token);
            if (has_size) match = width == target_width && height == target_height;
            if (!used[index] && match) {
                ordered[count++] = output;
                used[index] = 1;
                break;
            }
            index++;
        }
    }
    size_t index = 0;
    wl_list_for_each(output, &outputs, link) {
        if (index < MAX_OUTPUTS && !used[index] && count < MAX_OUTPUTS) ordered[count++] = output;
        index++;
    }
    int max_height = 0;
    for (size_t i = 0; i < count; i++) {
        int x, y;
        output_geometry(ordered[i], &widths[i], &heights[i], &x, &y);
        if (heights[i] > max_height) max_height = heights[i];
        wlr_output_layout_remove(output_layout, ordered[i]->wlr);
    }
    for (size_t i = 0; i < count; i++) wl_list_remove(&ordered[i]->link);
    wl_list_init(&outputs);
    for (size_t i = count; i > 0; i--) wl_list_insert(&outputs, &ordered[i - 1]->link);
    int x = 0;
    for (size_t i = 0; i < count; i++) {
        wlr_output_layout_add(output_layout, ordered[i]->wlr, x, (max_height - heights[i]) / 2);
        x += widths[i];
    }
    wlr_cursor_attach_output_layout(cursor, output_layout);
    update_lock_backgrounds();
    for (size_t i = 0; i < count; i++) {
        configure_layer_surfaces(ordered[i]);
        arrange(ordered[i]);
    }
}

static void configure_layer_surfaces(Output *output) {
    if (!output) return;
    int width, height, x, y;
    if (!output_geometry(output, &width, &height, &x, &y)) return;
    struct wlr_box full = { .x = 0, .y = 0, .width = width, .height = height };
    struct wlr_box usable = full;
    for (int layer_index = 0; layer_index < 4; layer_index++) {
        wlr_scene_node_set_position(&output->layer_trees[layer_index]->node, x, y);
        LayerSurface *layer;
        wl_list_for_each(layer, &layer_surfaces, link) {
            if (layer->output == output && layer->layer_index == layer_index && layer->scene) {
                wlr_scene_layer_surface_v1_configure(layer->scene, &full, &usable);
            }
        }
    }
    output->work_x = usable.x;
    output->work_y = usable.y;
    output->work_width = usable.width;
    output->work_height = usable.height;
}

static void handle_layer_commit(struct wl_listener *listener, void *data) {
    (void)data;
    LayerSurface *layer = wl_container_of(listener, layer, commit);
    layer->layer_index = layer->surface->current.layer;
    if (layer->layer_index < 0 || layer->layer_index > 3) layer->layer_index = 2;
    configure_layer_surfaces(layer->output);
    arrange(layer->output);
    update_xwayland_workareas();
}

static void handle_layer_new_popup(struct wl_listener *listener, void *data) {
    LayerSurface *layer = wl_container_of(listener, layer, new_popup);
    struct wlr_xdg_popup *popup = data;
    wlr_scene_xdg_surface_create(layer->scene->tree, popup->base);
}

static void handle_layer_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    LayerSurface *layer = wl_container_of(listener, layer, destroy);
    wl_list_remove(&layer->commit.link);
    wl_list_remove(&layer->new_popup.link);
    wl_list_remove(&layer->destroy.link);
    wl_list_remove(&layer->link);
    free(layer);
}

static void handle_decoration_request_mode(struct wl_listener *listener, void *data) {
    (void)data;
    Decoration *decoration = wl_container_of(listener, decoration, request_mode);
    wlr_xdg_toplevel_decoration_v1_set_mode(decoration->decoration, WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}

static void handle_decoration_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    Decoration *decoration = wl_container_of(listener, decoration, destroy);
    wl_list_remove(&decoration->request_mode.link);
    wl_list_remove(&decoration->destroy.link);
    free(decoration);
}

static void update_lock_backgrounds(void) {
    if (!locked || !lock_tree) return;
    Output *output;
    wl_list_for_each(output, &outputs, link) {
        int width, height, x, y;
        if (!output_geometry(output, &width, &height, &x, &y)) continue;
        if (!output->lock_background) {
            float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            output->lock_background = wlr_scene_rect_create(lock_tree, width, height, black);
        }
        if (output->lock_background) {
            wlr_scene_rect_set_size(output->lock_background, width, height);
            wlr_scene_node_set_position(&output->lock_background->node, x, y);
        }
    }
}

static void focus_lock_surface(LockSurface *surface) {
    if (!surface || !surface->surface || !surface->surface->surface) return;
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
    if (keyboard) wlr_seat_keyboard_notify_enter(seat, surface->surface->surface, keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
    else wlr_seat_keyboard_notify_enter(seat, surface->surface->surface, NULL, 0, NULL);
    update_shortcuts_inhibitors(surface->surface->surface);
}

static void handle_lock_surface_commit(struct wl_listener *listener, void *data) {
    (void)data;
    LockSurface *surface = wl_container_of(listener, surface, commit);
    if (!surface->output || !surface->tree) return;
    int width, height, x, y;
    if (!output_geometry(surface->output, &width, &height, &x, &y)) return;
    if (surface->surface->current.width != (uint32_t)width || surface->surface->current.height != (uint32_t)height) {
        wlr_session_lock_surface_v1_configure(surface->surface, width, height);
    }
    wlr_scene_node_set_position(&surface->tree->node, x, y);
    wlr_scene_node_set_enabled(&surface->tree->node, true);
    focus_lock_surface(surface);
}

static void handle_lock_surface_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    LockSurface *surface = wl_container_of(listener, surface, destroy);
    wl_list_remove(&surface->commit.link);
    wl_list_remove(&surface->destroy.link);
    wl_list_remove(&surface->link);
    if (surface->tree) wlr_scene_node_destroy(&surface->tree->node);
    free(surface);
    if (locked && !wl_list_empty(&lock_surfaces)) {
        LockSurface *next;
        wl_list_for_each(next, &lock_surfaces, link) {
            focus_lock_surface(next);
            break;
        }
    } else if (locked) {
        wlr_seat_keyboard_notify_clear_focus(seat);
    }
}

static void handle_lock_new_surface(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_session_lock_surface_v1 *lock_surface = data;
    Output *output = output_by_wlr(lock_surface->output);
    if (!output) output = first_output();
    if (!output) return;
    lock_surface->output = output->wlr;
    int width, height, x, y;
    if (!output_geometry(output, &width, &height, &x, &y)) return;
    wlr_session_lock_surface_v1_configure(lock_surface, width, height);
    LockSurface *surface = calloc(1, sizeof(*surface));
    if (!surface) return;
    surface->surface = lock_surface;
    surface->output = output;
    surface->tree = wlr_scene_subsurface_tree_create(lock_tree, lock_surface->surface);
    if (!surface->tree) {
        free(surface);
        return;
    }
    wlr_scene_node_set_position(&surface->tree->node, x, y);
    surface->commit.notify = handle_lock_surface_commit;
    surface->destroy.notify = handle_lock_surface_destroy;
    wl_signal_add(&lock_surface->surface->events.commit, &surface->commit);
    wl_signal_add(&lock_surface->events.destroy, &surface->destroy);
    wl_list_insert(&lock_surfaces, &surface->link);
    focus_lock_surface(surface);
}

static void finish_session_lock(int destroy_lock) {
    struct wlr_session_lock_v1 *lock = session_lock;
    if (!lock) return;
    locked = 0;
    wl_list_remove(&lock_new_surface.link);
    wl_list_remove(&lock_unlock.link);
    wl_list_remove(&lock_destroy.link);
    LockSurface *surface, *temporary;
    wl_list_for_each_safe(surface, temporary, &lock_surfaces, link) {
        wl_list_remove(&surface->commit.link);
        wl_list_remove(&surface->destroy.link);
        wl_list_remove(&surface->link);
        if (surface->tree) wlr_scene_node_destroy(&surface->tree->node);
        free(surface);
    }
    Output *output;
    wl_list_for_each(output, &outputs, link) output->lock_background = NULL;
    if (lock_tree) {
        wlr_scene_node_destroy(&lock_tree->node);
        lock_tree = NULL;
    }
    session_lock = NULL;
    if (destroy_lock) wlr_session_lock_v1_destroy(lock);
    update_shortcuts_inhibitors(NULL);
    Output *target = output_at(cursor->x, cursor->y);
    Client *client = current_client(target);
    XClient *xclient = current_xclient(target);
    if (xclient && (!client || xclient->focus_order > client->focus_order)) {
        focus_xclient(xclient);
        warp_xclient(xclient);
    } else if (client) {
        focus_client(client);
        warp_client(client);
    } else {
        wlr_seat_keyboard_notify_clear_focus(seat);
    }
}

static void handle_lock_unlock(struct wl_listener *listener, void *data) {
    (void)listener;
    (void)data;
    finish_session_lock(1);
}

static void handle_lock_destroy(struct wl_listener *listener, void *data) {
    (void)listener;
    (void)data;
    finish_session_lock(0);
}

static void handle_new_lock(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_session_lock_v1 *lock = data;
    if (session_lock) {
        wlr_session_lock_v1_destroy(lock);
        return;
    }
    session_lock = lock;
    locked = 1;
    lock_tree = wlr_scene_tree_create(&scene->tree);
    if (!lock_tree) {
        locked = 0;
        session_lock = NULL;
        wlr_session_lock_v1_destroy(lock);
        return;
    }
    update_lock_backgrounds();
    lock_new_surface.notify = handle_lock_new_surface;
    lock_unlock.notify = handle_lock_unlock;
    lock_destroy.notify = handle_lock_destroy;
    wl_signal_add(&lock->events.new_surface, &lock_new_surface);
    wl_signal_add(&lock->events.unlock, &lock_unlock);
    wl_signal_add(&lock->events.destroy, &lock_destroy);
    wlr_seat_keyboard_notify_clear_focus(seat);
    update_shortcuts_inhibitors(NULL);
    wlr_session_lock_v1_send_locked(lock);
}

static void handle_activation_request(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_xdg_activation_v1_request_activate_event *event = data;
    struct wlr_surface *root = wlr_surface_get_root_surface(event->surface);
    Client *client = client_from_surface(root);
    if (client) {
        focus_client(client);
        warp_client(client);
        return;
    }
    XClient *xclient;
    wl_list_for_each(xclient, &xclients, link) if (xclient->surface->surface == root) {
        focus_xclient(xclient);
        warp_xclient(xclient);
        return;
    }
}

static void handle_new_decoration(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_xdg_toplevel_decoration_v1 *decoration = data;
    Decoration *state = calloc(1, sizeof(*state));
    if (!state) {
        wlr_xdg_toplevel_decoration_v1_set_mode(decoration, WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
        return;
    }
    state->decoration = decoration;
    state->request_mode.notify = handle_decoration_request_mode;
    state->destroy.notify = handle_decoration_destroy;
    wl_signal_add(&decoration->events.request_mode, &state->request_mode);
    wl_signal_add(&decoration->events.destroy, &state->destroy);
    wlr_xdg_toplevel_decoration_v1_set_mode(decoration, WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}

static void handle_new_layer_surface(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_layer_surface_v1 *surface = data;
    Output *output = output_by_wlr(surface->output);
    if (!output) output = first_output();
    if (!output) {
        wlr_layer_surface_v1_destroy(surface);
        return;
    }
    int layer_index = surface->pending.layer;
    if (layer_index < 0 || layer_index > 3) layer_index = 2;
    surface->output = output->wlr;
    LayerSurface *layer = calloc(1, sizeof(*layer));
    if (!layer) {
        wlr_layer_surface_v1_destroy(surface);
        return;
    }
    layer->surface = surface;
    layer->output = output;
    layer->layer_index = layer_index;
    layer->scene = wlr_scene_layer_surface_v1_create(output->layer_trees[layer_index], surface);
    if (!layer->scene) {
        free(layer);
        wlr_layer_surface_v1_destroy(surface);
        return;
    }
    layer->commit.notify = handle_layer_commit;
    layer->new_popup.notify = handle_layer_new_popup;
    layer->destroy.notify = handle_layer_destroy;
    wl_signal_add(&surface->surface->events.commit, &layer->commit);
    wl_signal_add(&surface->events.new_popup, &layer->new_popup);
    wl_signal_add(&surface->events.destroy, &layer->destroy);
    wl_list_insert(&layer_surfaces, &layer->link);
    configure_layer_surfaces(output);
    arrange(output);
}

static void update_xwayland_workareas(void) {
    if (!xwayland || !xwayland_ready) return;
    Output *output = first_output();
    if (!output) return;
    int width, height, x, y;
    if (!output_geometry(output, &width, &height, &x, &y)) return;
    int work_width = output->work_width > 0 ? output->work_width : width;
    int work_height = output->work_height > 0 ? output->work_height : height;
    struct wlr_box workareas[MAX_WS];
    for (int i = 0; i < workspace_count; i++) {
        workareas[i].x = x + output->work_x;
        workareas[i].y = y + output->work_y;
        workareas[i].width = work_width;
        workareas[i].height = work_height;
    }
    wlr_xwayland_set_workareas(xwayland, workareas, workspace_count);
}

static void publish_output_configuration(void) {
    if (!output_manager) return;
    struct wlr_output_configuration_v1 *configuration = wlr_output_configuration_v1_create();
    if (!configuration) return;
    Output *output;
    wl_list_for_each(output, &outputs, link) {
        struct wlr_output_configuration_head_v1 *head = wlr_output_configuration_head_v1_create(configuration, output->wlr);
        if (!head) continue;
        int width, height, x, y;
        output_geometry(output, &width, &height, &x, &y);
        head->state.x = x;
        head->state.y = y;
    }
    wlr_output_manager_v1_set_configuration(output_manager, configuration);
}

static int test_output_configuration(struct wlr_output_configuration_v1 *configuration) {
    struct wlr_output_configuration_head_v1 *head;
    wl_list_for_each(head, &configuration->heads, link) {
        struct wlr_output_state state;
        wlr_output_state_init(&state);
        wlr_output_head_v1_state_apply(&head->state, &state);
        bool valid = wlr_output_test_state(head->state.output, &state);
        wlr_output_state_finish(&state);
        if (!valid) return 0;
    }
    return 1;
}

static void handle_output_manager_test(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_output_configuration_v1 *configuration = data;
    if (test_output_configuration(configuration)) wlr_output_configuration_v1_send_succeeded(configuration);
    else wlr_output_configuration_v1_send_failed(configuration);
    wlr_output_configuration_v1_destroy(configuration);
}

static void handle_power_manager_set_mode(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_output_power_v1_set_mode_event *event = data;
    set_output_power(output_by_wlr(event->output), event->mode == ZWLR_OUTPUT_POWER_V1_MODE_ON);
}

static void handle_output_manager_apply(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_output_configuration_v1 *configuration = data;
    if (!test_output_configuration(configuration)) {
        wlr_output_configuration_v1_send_failed(configuration);
        wlr_output_configuration_v1_destroy(configuration);
        return;
    }
    struct wlr_output_configuration_head_v1 *head;
    wl_list_for_each(head, &configuration->heads, link) {
        struct wlr_output_state state;
        wlr_output_state_init(&state);
        wlr_output_head_v1_state_apply(&head->state, &state);
        bool committed = wlr_output_commit_state(head->state.output, &state);
        wlr_output_state_finish(&state);
        if (!committed) {
            wlr_output_configuration_v1_send_failed(configuration);
            wlr_output_configuration_v1_destroy(configuration);
            return;
        }
        if (head->state.enabled) wlr_output_layout_add(output_layout, head->state.output, head->state.x, head->state.y);
        else wlr_output_layout_remove(output_layout, head->state.output);
    }
    wlr_cursor_attach_output_layout(cursor, output_layout);
    update_lock_backgrounds();
    Output *output;
    wl_list_for_each(output, &outputs, link) {
        configure_layer_surfaces(output);
        arrange(output);
    }
    publish_output_configuration();
    wlr_output_configuration_v1_send_succeeded(configuration);
    wlr_output_configuration_v1_destroy(configuration);
}

static void handle_idle_inhibitor_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    IdleInhibitor *state = wl_container_of(listener, state, destroy);
    wl_list_remove(&state->destroy.link);
    free(state);
    reset_idle_timer();
}

static void handle_new_idle_inhibitor(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_idle_inhibitor_v1 *inhibitor = data;
    IdleInhibitor *state = calloc(1, sizeof(*state));
    if (state) {
        state->destroy.notify = handle_idle_inhibitor_destroy;
        wl_signal_add(&inhibitor->events.destroy, &state->destroy);
    }
    reset_idle_timer();
}

static void handle_new_shortcuts_inhibitor(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_keyboard_shortcuts_inhibitor_v1 *inhibitor = data;
    struct wlr_surface *surface = focused ? focused->xdg->base->surface : focused_xclient ? focused_xclient->surface->surface : NULL;
    if (inhibitor->surface == surface && inhibitor->seat == seat) wlr_keyboard_shortcuts_inhibitor_v1_activate(inhibitor);
}

static int handle_sigusr1(int signal_number, void *data) {
    (void)signal_number;
    (void)data;
    reload_config();
    return 0;
}

static void reload_config(void) {
    load_config();
    Output *configured_output;
    wl_list_for_each(configured_output, &outputs, link) if (configured_output->workspace >= workspace_count) configured_output->workspace = workspace_count - 1;
    Client *configured_client;
    wl_list_for_each(configured_client, &clients, link) if (configured_client->workspace >= workspace_count) configured_client->workspace = workspace_count - 1;
    XClient *configured_xclient;
    wl_list_for_each(configured_xclient, &xclients, link) if (configured_xclient->workspace >= workspace_count) configured_xclient->workspace = workspace_count - 1;
    if (idle_timer) wl_event_source_timer_update(idle_timer, sleep_timeout > 0 ? sleep_timeout * 1000 : -1);
    if (setup_command[0]) spawn_command(setup_command);
    reorder_outputs();
    Output *output;
    wl_list_for_each(output, &outputs, link) arrange(output);
    publish_output_configuration();
    update_xwayland_workareas();
    run_autostart();
}

static void setup_cursor(void) {
    cursor = wlr_cursor_create();
    if (!cursor) return;
    cursor_manager = wlr_xcursor_manager_create(NULL, 24);
    if (cursor_manager) {
        wlr_xcursor_manager_load(cursor_manager, 1);
        wlr_cursor_set_xcursor(cursor, cursor_manager, "left_ptr");
    }
    wlr_cursor_attach_output_layout(cursor, output_layout);
    cursor_motion.notify = handle_cursor_motion;
    cursor_motion_absolute.notify = handle_cursor_motion_absolute;
    cursor_button.notify = handle_cursor_button;
    cursor_axis.notify = handle_cursor_axis;
    cursor_frame.notify = handle_cursor_frame;
    wl_signal_add(&cursor->events.motion, &cursor_motion);
    wl_signal_add(&cursor->events.motion_absolute, &cursor_motion_absolute);
    wl_signal_add(&cursor->events.button, &cursor_button);
    wl_signal_add(&cursor->events.axis, &cursor_axis);
    wl_signal_add(&cursor->events.frame, &cursor_frame);
    request_cursor.notify = handle_request_cursor;
    wl_signal_add(&seat->events.request_set_cursor, &request_cursor);
}

int main(void) {
    wlr_log_init(WLR_INFO, NULL);
    signal(SIGCHLD, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
    wl_list_init(&outputs);
    wl_list_init(&clients);
    wl_list_init(&keyboards);
    wl_list_init(&xclients);
    wl_list_init(&layer_surfaces);
    wl_list_init(&lock_surfaces);
    load_config();
    display = wl_display_create();
    if (!display) return 1;
    event_loop = wl_display_get_event_loop(display);
    backend = wlr_backend_autocreate(event_loop, NULL);
    if (!backend) return 1;
    renderer = wlr_renderer_autocreate(backend);
    if (!renderer || !wlr_renderer_init_wl_display(renderer, display)) return 1;
    allocator = wlr_allocator_autocreate(backend, renderer);
    if (!allocator) return 1;
    compositor = wlr_compositor_create(display, 5, renderer);
    if (!compositor) return 1;
    wlr_subcompositor_create(display);
    wlr_viewporter_create(display);
    wlr_fractional_scale_manager_v1_create(display, 1);
    wlr_single_pixel_buffer_manager_v1_create(display);
    wlr_presentation_create(display, backend);
    wlr_data_device_manager_create(display);
    wlr_primary_selection_v1_device_manager_create(display);
    wlr_data_control_manager_v1_create(display);
    output_layout = wlr_output_layout_create(display);
    scene = wlr_scene_create();
    if (!output_layout || !scene) return 1;
    background_tree = wlr_scene_tree_create(&scene->tree);
    layer_groups[0] = wlr_scene_tree_create(&scene->tree);
    layer_groups[1] = wlr_scene_tree_create(&scene->tree);
    windows_tree = wlr_scene_tree_create(&scene->tree);
    layer_groups[2] = wlr_scene_tree_create(&scene->tree);
    layer_groups[3] = wlr_scene_tree_create(&scene->tree);
    if (!background_tree || !layer_groups[0] || !layer_groups[1] || !windows_tree || !layer_groups[2] || !layer_groups[3]) return 1;
    wlr_scene_attach_output_layout(scene, output_layout);
    xdg_shell = wlr_xdg_shell_create(display, 3);
    layer_shell = wlr_layer_shell_v1_create(display, 4);
    decoration_manager = wlr_xdg_decoration_manager_v1_create(display);
    output_manager = wlr_output_manager_v1_create(display);
    power_manager = wlr_output_power_manager_v1_create(display);
    xdg_output_manager = wlr_xdg_output_manager_v1_create(display, output_layout);
    if (!xdg_shell || !layer_shell || !decoration_manager || !output_manager || !power_manager || !xdg_output_manager) return 1;
    new_layer_surface.notify = handle_new_layer_surface;
    wl_signal_add(&layer_shell->events.new_surface, &new_layer_surface);
    new_decoration.notify = handle_new_decoration;
    wl_signal_add(&decoration_manager->events.new_toplevel_decoration, &new_decoration);
    seat = wlr_seat_create(display, "seat0");
    idle_inhibit_manager = wlr_idle_inhibit_v1_create(display);
    idle_notifier = wlr_idle_notifier_v1_create(display);
    shortcuts_inhibit_manager = wlr_keyboard_shortcuts_inhibit_v1_create(display);
    foreign_manager = wlr_foreign_toplevel_manager_v1_create(display);
    activation_manager = wlr_xdg_activation_v1_create(display);
    lock_manager = wlr_session_lock_manager_v1_create(display);
    if (!lock_manager || !activation_manager || !foreign_manager || !seat || !idle_inhibit_manager || !idle_notifier || !shortcuts_inhibit_manager) return 1;
    new_idle_inhibitor.notify = handle_new_idle_inhibitor;
    wl_signal_add(&idle_inhibit_manager->events.new_inhibitor, &new_idle_inhibitor);
    new_shortcuts_inhibitor.notify = handle_new_shortcuts_inhibitor;
    wl_signal_add(&shortcuts_inhibit_manager->events.new_inhibitor, &new_shortcuts_inhibitor);
    activation_request.notify = handle_activation_request;
    wl_signal_add(&activation_manager->events.request_activate, &activation_request);
    new_lock.notify = handle_new_lock;
    wl_signal_add(&lock_manager->events.new_lock, &new_lock);
    setup_cursor();
    if (!cursor) return 1;
    if (output_manager) {
        output_manager_apply.notify = handle_output_manager_apply;
        output_manager_test.notify = handle_output_manager_test;
        wl_signal_add(&output_manager->events.apply, &output_manager_apply);
        wl_signal_add(&output_manager->events.test, &output_manager_test);
    }
    new_output.notify = handle_new_output;
    new_input.notify = handle_new_input;
    new_xdg_toplevel.notify = handle_new_toplevel;
    wl_signal_add(&backend->events.new_output, &new_output);
    wl_signal_add(&backend->events.new_input, &new_input);
    wl_signal_add(&xdg_shell->events.new_toplevel, &new_xdg_toplevel);
    new_decoration.notify = handle_new_decoration;
    wl_signal_add(&decoration_manager->events.new_toplevel_decoration, &new_decoration);
    unsetenv("DISPLAY");
    xwayland = wlr_xwayland_create(display, compositor, false);
    if (xwayland) {
        static struct wl_listener xwayland_ready;
        xwayland_ready.notify = handle_xwayland_ready;
        wl_signal_add(&xwayland->events.ready, &xwayland_ready);
        new_xwayland_surface.notify = handle_new_xwayland_surface;
        wl_signal_add(&xwayland->events.new_surface, &new_xwayland_surface);
    }
    const char *socket = wl_display_add_socket_auto(display);
    if (!socket) return 1;
    setenv("WAYLAND_DISPLAY", socket, 1);
    setenv("XDG_SESSION_TYPE", "wayland", 1);
    setenv("XDG_CURRENT_DESKTOP", "ghostwm", 1);
    setenv("XDG_SESSION_DESKTOP", "ghostwm", 1);
    if (!wlr_backend_start(backend)) return 1;
    if (setup_command[0]) spawn_command(setup_command);
    if (!xwayland) {
        run_autostart();
        autostart_started = 1;
    }
    idle_timer = wl_event_loop_add_timer(event_loop, idle_timeout, NULL);
    if (idle_timer && sleep_timeout > 0) wl_event_source_timer_update(idle_timer, sleep_timeout * 1000);
    wl_event_loop_add_signal(event_loop, SIGUSR1, handle_sigusr1, NULL);
    wl_display_run(display);
    wl_display_destroy_clients(display);
    wl_display_destroy(display);
    return 0;
}

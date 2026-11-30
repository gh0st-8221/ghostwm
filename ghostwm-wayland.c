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
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_output_management_v1.h>
#include <wlr/types/wlr_output_power_management_v1.h>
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
    int old_x;
    int old_y;
    int old_width;
    int old_height;
    int fullscreen;
    int minimized;
    int maximized;
    int old_floating;
    int max_x;
    int max_y;
    int max_width;
    int max_height;
    int max_floating;
    int workspace;
    int floating;
    uint64_t focus_order;
    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener destroy;
    struct wl_listener request_configure;
    struct wl_listener request_move;
    struct wl_listener request_resize;
    struct wl_listener request_fullscreen;
    struct wl_listener request_activate;
    struct wl_listener request_close;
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
static struct wl_listener output_manager_apply;
static struct wl_listener output_manager_test;
static struct wl_listener power_manager_set_mode;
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
    return client->surface->mapped && !client->minimized && client->output && client->workspace == client->output->workspace;
}

static void update_xclient_decorations(XClient *client) {
    if (!client || !client->decoration_tree) return;
    int bw = client->fullscreen ? 0 : border_width;
    wlr_scene_node_set_position(&client->decoration_tree->node, client->x - bw, client->y - bw);
    wlr_scene_node_set_enabled(&client->decoration_tree->node, client->surface->mapped && !client->minimized && bw > 0);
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
            if (client->width < 100 || client->height < 80) {
                client->width = clamp_int(default_width, 100, area_width - 40);
                client->height = clamp_int(default_height, 80, area_height - 40);
                client->x = area_x + (area_width - client->width) / 2;
                client->y = area_y + (area_height - client->height) / 2;
            }
            client->x = clamp_int(client->x, area_x, area_x + area_width - 80);
            client->y = clamp_int(client->y, area_y, area_y + area_height - 60);
            client->width = clamp_int(client->width, 100, area_x + area_width - client->x);
            client->height = clamp_int(client->height, 80, area_y + area_height - client->y);
            place_client(client, client->x, client->y, client->width, client->height);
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
            int local_x = xclient->x - ox;
            int local_y = xclient->y - oy;
            if (xclient->width < 100 || xclient->height < 80) {
                xclient->width = clamp_int(default_width, 100, area_width - 40);
                xclient->height = clamp_int(default_height, 80, area_height - 40);
                local_x = area_x + (area_width - xclient->width) / 2;
                local_y = area_y + (area_height - xclient->height) / 2;
            }
            local_x = clamp_int(local_x, area_x, area_x + area_width - 80);
            local_y = clamp_int(local_y, area_y, area_y + area_height - 60);
            place_xclient(xclient, local_x, local_y, clamp_int(xclient->width, 100, area_x + area_width - local_x), clamp_int(xclient->height, 80, area_y + area_height - local_y));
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
            wlr_xwayland_surface_set_maximized(xclient->surface, false, false);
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
    wl_list_insert(&outputs.prev, &output->link);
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
    struct wlr_xdg_toplevel_set_fullscreen_event *event = data;
    set_client_fullscreen(client, event->fullscreen);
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
    client->floating = toplevel->parent != NULL;
    if (toplevel->parent) {
        Client *parent;
        wl_list_for_each(parent, &clients, link) if (parent->xdg == toplevel->parent) {
            client->output = parent->output;
            client->workspace = parent->workspace;
            client->x = parent->x + (parent->width - client->width) / 2;
            client->y = parent->y + (parent->height - client->height) / 2;
            break;
        }
    }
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
    wl_list_insert(&clients.prev, &client->link);
    create_client_foreign(client);
    if (toplevel->parent) {
        Client *parent;
        wl_list_for_each(parent, &clients, link) if (client->foreign && parent != client && parent->xdg == toplevel->parent && parent->foreign) wlr_foreign_toplevel_handle_v1_set_parent(client->foreign, parent->foreign);
    }
}

static void focus_xclient(XClient *client) {
    if (locked && client) return;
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

static void handle_xwayland_map(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, map);
    if (!client->surface->surface) return;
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
    if (client->surface->override_redirect || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_DIALOG) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_UTILITY) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_MENU) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_TOOLTIP) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_NOTIFICATION) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_SPLASH) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_DROPDOWN_MENU) || wlr_xwayland_surface_has_window_type(client->surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_POPUP_MENU)) client->floating = 1;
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
    if (!client->surface->override_redirect || wlr_xwayland_surface_override_redirect_wants_focus(client->surface)) focus_xclient(client);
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

static void handle_xwayland_request_close(struct wl_listener *listener, void *data) {
    (void)data;
    XClient *client = wl_container_of(listener, client, request_close);
    wlr_xwayland_surface_close(client->surface);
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
    wl_list_remove(&client->map.link);
    wl_list_remove(&client->unmap.link);
    wl_list_remove(&client->destroy.link);
    wl_list_remove(&client->request_configure.link);
    wl_list_remove(&client->request_move.link);
    wl_list_remove(&client->request_resize.link);
    wl_list_remove(&client->request_activate.link);
    wl_list_remove(&client->request_close.link);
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
    client->map.notify = handle_xwayland_map;
    client->unmap.notify = handle_xwayland_unmap;
    client->destroy.notify = handle_xwayland_destroy;
    client->request_configure.notify = handle_xwayland_request_configure;
    client->request_move.notify = handle_xwayland_request_move;
    client->request_resize.notify = handle_xwayland_request_resize;
    client->request_activate.notify = handle_xwayland_request_activate;
    client->request_close.notify = handle_xwayland_request_close;
    client->request_fullscreen.notify = handle_xwayland_request_fullscreen;
    client->request_minimize.notify = handle_xwayland_request_minimize;
    client->request_maximize.notify = handle_xwayland_request_maximize;
    client->set_title.notify = handle_xwayland_title;
    client->set_class.notify = handle_xwayland_class;
    wl_signal_add(&surface->events.map, &client->map);
    wl_signal_add(&surface->events.unmap, &client->unmap);
    wl_signal_add(&surface->events.destroy, &client->destroy);
    wl_signal_add(&surface->events.request_configure, &client->request_configure);
    wl_signal_add(&surface->events.request_move, &client->request_move);
    wl_signal_add(&surface->events.request_resize, &client->request_resize);
    wl_signal_add(&surface->events.request_activate, &client->request_activate);
    wl_signal_add(&surface->events.request_close, &client->request_close);
    wl_signal_add(&surface->events.request_fullscreen, &client->request_fullscreen);
    wl_signal_add(&surface->events.request_minimize, &client->request_minimize);
    wl_signal_add(&surface->events.request_maximize, &client->request_maximize);
    wl_signal_add(&surface->events.set_title, &client->set_title);
    wl_signal_add(&surface->events.set_class, &client->set_class);
    wl_list_insert(&xclients.prev, &client->link);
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

static void handle_power_manager_set_mode(struct wl_listener *listener, void *data) {
    (void)listener;
    struct wlr_output_power_v1_set_mode_event *event = data;
    set_output_power(output_by_wlr(event->output), event->mode == ZWLR_OUTPUT_POWER_V1_MODE_ON);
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

static void handle_sigusr1(int signal_number, void *data) {
    (void)signal_number;
    (void)data;
    reload_config();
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
    wlr_presentation_create(display, backend, 1);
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
    if (!xdg_shell || !layer_shell || !decoration_manager || !output_manager) return 1;
    wlr_xdg_output_manager_v1_create(display, output_layout);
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
    if (power_manager) {
        power_manager_set_mode.notify = handle_power_manager_set_mode;
        wl_signal_add(&power_manager->events.set_mode, &power_manager_set_mode);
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

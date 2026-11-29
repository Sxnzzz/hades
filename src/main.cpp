#include <cstdio>
#include <iostream>

extern "C" {
#include <wayland-server-core.h>
}


/*
 * ------------------------------------------------------------
 * Opaque wlroots types
 *
 * The wlroots headers cannot be included from C++:
 * they use C99 static array parameters, e.g.
 *
 *     const float matrix[static 9]
 *
 * which is not valid C++. Everything that needs the real
 * struct definitions lives in wlroots_backend.c and is
 * reached through the shims below.
 * ------------------------------------------------------------
 */

struct wlr_backend;
struct wlr_renderer;
struct wlr_allocator;
struct wlr_output;
struct wlr_shm;
struct wlr_xdg_shell;
struct wlr_xdg_toplevel;
struct wlr_scene;
struct wlr_scene_output;
struct wlr_scene_rect;
struct wlr_scene_node;
struct wlr_surface;

extern "C" {

struct wlr_backend *
hades_backend_create(struct wl_display *display);

int hades_backend_start(
    struct wlr_backend *backend
);

void hades_backend_destroy(
    struct wlr_backend *backend
);

void hades_backend_add_output_listener(
    struct wlr_backend *backend,
    struct wl_listener *listener
);

struct wlr_renderer *
hades_renderer_create(
    struct wlr_backend *backend
);

struct wlr_allocator *
hades_allocator_create(
    struct wlr_backend *backend,
    struct wlr_renderer *renderer
);

int hades_output_init_render(
    struct wlr_output *output,
    struct wlr_allocator *allocator,
    struct wlr_renderer *renderer
);

const char *hades_output_get_name(
    struct wlr_output *output
);

void hades_output_add_frame_listener(
    struct wlr_output *output,
    struct wl_listener *listener
);

void hades_output_add_destroy_listener(
    struct wlr_output *output,
    struct wl_listener *listener
);

struct wlr_shm *
hades_shm_create(
    struct wl_display *display,
    struct wlr_renderer *renderer
);

struct wlr_xdg_shell *
hades_xdg_shell_create(
    struct wl_display *display
);

void hades_xdg_shell_add_new_toplevel_listener(
    struct wlr_xdg_shell *shell,
    struct wl_listener *listener
);

const char *hades_toplevel_get_title(
    struct wlr_xdg_toplevel *toplevel
);

void hades_toplevel_add_destroy_listener(
    struct wlr_xdg_toplevel *toplevel,
    struct wl_listener *listener
);

int hades_create_compositor(
    wl_display *display,
    wlr_renderer *renderer
);

int hades_create_subcompositor(
    wl_display *display
);

struct wlr_scene *
hades_scene_create(void);

void hades_scene_destroy(
    struct wlr_scene *scene
);

struct wlr_scene_output *
hades_scene_output_create(
    struct wlr_scene *scene,
    struct wlr_output *output
);

void hades_scene_output_destroy(
    struct wlr_scene_output *scene_output
);

struct wlr_scene_rect *
hades_scene_rect_create(
    struct wlr_scene *scene,
    int width,
    int height,
    const float color[4]
);

int hades_scene_output_commit(
    struct wlr_scene_output *scene_output
);

struct wlr_scene_node *
hades_scene_surface_create(
    struct wlr_scene *scene,
    struct wlr_surface *surface,
    int x,
    int y
);
}


/*
 * ------------------------------------------------------------
 * Server structures
 * ------------------------------------------------------------
 */

struct Server;

struct Output {
    Server *server;
    struct wlr_output *output;

    struct wlr_scene_output *scene_output;

    struct wl_listener frame;
    struct wl_listener destroy;
};

struct View {
    Server *server;
    struct wlr_xdg_toplevel *toplevel;

    struct wlr_scene_node *scene_node;

    struct wl_listener destroy;
};

struct Server {
    struct wl_display *display;

    struct wlr_backend *backend;
    struct wlr_renderer *renderer;
    struct wlr_allocator *allocator;

    struct wlr_shm *shm;
    struct wlr_xdg_shell *xdg_shell;

    struct wlr_scene *scene;

    struct wl_listener new_output;
    struct wl_listener new_toplevel;

    struct wlr_scene_rect *background;
};


/*
 * ------------------------------------------------------------
 * Output handling
 * ------------------------------------------------------------
 */

static void handle_output_frame(
    struct wl_listener *listener,
    void *data
) {
    (void)data;

    Output *output =
        wl_container_of(
            listener,
            output,
            frame
        );

    if (!hades_scene_output_commit(output->scene_output)) {
        std::fprintf(
            stderr,
            "Hades: failed to render scene output frame\n"
        );
    }
}


static void handle_output_destroy(
    struct wl_listener *listener,
    void *data
) {
    (void)data;

    Output *output =
        wl_container_of(
            listener,
            output,
            destroy
        );

    std::printf(
        "Output destroyed\n"
    );

    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->destroy.link);

    hades_scene_output_destroy(
        output->scene_output
    );

    delete output;
}


static void handle_new_output(
    struct wl_listener *listener,
    void *data
) {
    Server *server =
        wl_container_of(
            listener,
            server,
            new_output
        );

    struct wlr_output *output =
        static_cast<struct wlr_output *>(data);

    if (!output) {
        std::fprintf(
            stderr,
            "Hades: new_output contained NULL output\n"
        );
        return;
    }

    const char *name =
        hades_output_get_name(output);

    std::printf(
        "New output: %s\n",
        name ? name : "(unknown)"
    );

    if (!hades_output_init_render(
            output,
            server->allocator,
            server->renderer
        )) {

        std::fprintf(
            stderr,
            "Hades: failed to initialize output rendering\n"
        );

        return;
    }

    Output *out =
        new Output{};

    out->server = server;
    out->output = output;

    out->scene_output =
        hades_scene_output_create(
            server->scene,
            output
        );

    if (!out->scene_output) {
        std::fprintf(
            stderr,
            "Hades: failed to create scene output for %s\n",
            name ? name : "(unknown)"
        );

        delete out;
        return;
    }

    /*
     * Frame listener.
     */
    out->frame.notify =
        handle_output_frame;

    hades_output_add_frame_listener(
        output,
        &out->frame
    );

    /*
     * Destroy listener.
     */
    out->destroy.notify =
        handle_output_destroy;

    hades_output_add_destroy_listener(
        output,
        &out->destroy
    );

    /*
     * Render an initial frame using the scene graph.
     */
    if (!hades_scene_output_commit(out->scene_output)) {
        std::fprintf(
            stderr,
            "Hades: failed to commit initial scene frame\n"
        );
    } else {
        std::printf(
            "Scene rendering successfully initialized: %s\n",
            name ? name : "(unknown)"
        );
    }
}


/*
 * ------------------------------------------------------------
 * XDG toplevel handling
 * ------------------------------------------------------------
 */

static void handle_view_destroy(
    struct wl_listener *listener,
    void *data
) {
    (void)data;

    View *view =
        wl_container_of(
            listener,
            view,
            destroy
        );

    std::printf(
        "View destroyed\n"
    );

    wl_list_remove(&view->destroy.link);

    delete view;
}


static void handle_new_toplevel(
    struct wl_listener *listener,
    void *data
) {
    Server *server =
        wl_container_of(
            listener,
            server,
            new_toplevel
        );

    struct wlr_xdg_toplevel *toplevel =
        static_cast<struct wlr_xdg_toplevel *>(data);

    if (!toplevel) {
        std::fprintf(
            stderr,
            "Hades: new_toplevel contained NULL toplevel\n"
        );
        return;
    }

    View *view =
        new View{};

    view->server = server;
    view->toplevel = toplevel;

    view->destroy.notify =
        handle_view_destroy;

    hades_toplevel_add_destroy_listener(
        toplevel,
        &view->destroy
    );

    const char *title =
        hades_toplevel_get_title(toplevel);

    std::printf(
        "New toplevel: %s\n",
        title ? title : "(untitled)"
    );
}


/*
 * ------------------------------------------------------------
 * Main
 * ------------------------------------------------------------
 */

int main() {
    Server server{};

    /*
     * Wayland display.
     */
    server.display =
        wl_display_create();

    if (!server.display) {
        std::fprintf(
            stderr,
            "Hades: failed to create Wayland display\n"
        );

        return 1;
    }


    /*
     * Backend.
     */
    server.backend =
        hades_backend_create(
            server.display
        );

    if (!server.backend) {
        std::fprintf(
            stderr,
            "Hades: failed to create backend\n"
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }


    /*
     * Renderer.
     */
    server.renderer =
        hades_renderer_create(
            server.backend
        );

    if (!server.renderer) {
        std::fprintf(
            stderr,
            "Hades: failed to create renderer\n"
        );

        hades_backend_destroy(
            server.backend
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }


    /*
     * Allocator.
     */
    server.allocator =
        hades_allocator_create(
            server.backend,
            server.renderer
        );

    if (!server.allocator) {
        std::fprintf(
            stderr,
            "Hades: failed to create allocator\n"
        );

        hades_backend_destroy(
            server.backend
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }


    /*
     * wl_shm.
     *
     * wlroots 0.20 requires ARGB8888 and XRGB8888.
     * Use the renderer-aware helper.
     */
    server.shm =
        hades_shm_create(
            server.display,
            server.renderer
        );

    if (!server.shm) {
        std::fprintf(
            stderr,
            "Hades: failed to create wl_shm\n"
        );

        hades_backend_destroy(
            server.backend
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }

    if (!hades_create_compositor(server.display, server.renderer)) {
        std::cerr << "[HADES] Compositor protocol initialization failed\n";
        return 1;
    }

    if (!hades_create_subcompositor(server.display)) {
        std::cerr << "[HADES] Subcompositor initialization failed\n";
        return 1;
    }


    /*
     * XDG shell.
     */
    server.xdg_shell =
        hades_xdg_shell_create(
            server.display
        );

    if (!server.xdg_shell) {
        std::fprintf(
            stderr,
            "Hades: failed to create XDG shell\n"
        );

        hades_backend_destroy(
            server.backend
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }

    /*
     * Scene graph.
     */
    server.scene =
        hades_scene_create();

    if (!server.scene) {
        std::fprintf(
            stderr,
            "Hades: failed to create scene graph\n"
        );

        hades_backend_destroy(server.backend);
        wl_display_destroy(server.display);

        return 1;
    }

    const float background_color[4] = {
        0.125f,  // R
        0.125f,  // G
        0.145f,  // B
        1.0f     // A
    };

    server.background =
        hades_scene_rect_create(
            server.scene,
            1280,
            720,
            background_color
        );

    if (!server.background) {
        std::fprintf(stderr, "Hades: failed to create scene background\n");
        return 1;
    }

    /*
     * Listen for outputs.
     */
    server.new_output.notify =
        handle_new_output;

    hades_backend_add_output_listener(
        server.backend,
        &server.new_output
    );


    /*
     * Listen for XDG toplevels.
     */
    server.new_toplevel.notify =
        handle_new_toplevel;

    hades_xdg_shell_add_new_toplevel_listener(
        server.xdg_shell,
        &server.new_toplevel
    );


    /*
     * Create Wayland socket.
     */
    const char *socket =
        wl_display_add_socket_auto(
            server.display
        );

    if (!socket) {
        std::fprintf(
            stderr,
            "Hades: failed to create Wayland socket\n"
        );

        hades_backend_destroy(
            server.backend
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }


    /*
     * Start backend.
     */
    if (!hades_backend_start(
            server.backend
        )) {

        std::fprintf(
            stderr,
            "Hades: failed to start backend\n"
        );

        hades_backend_destroy(
            server.backend
        );

        wl_display_destroy(
            server.display
        );

        return 1;
    }


    std::printf(
        "Hades started on WAYLAND_DISPLAY=%s\n",
        socket
    );


    /*
     * Run Wayland event loop.
     */
    wl_display_run(
        server.display
    );


    /*
     * Cleanup.
     */
    hades_scene_destroy(server.scene);
    hades_backend_destroy(server.backend);
    wl_display_destroy(server.display);

    return 0;
}

#include <stdint.h>
#include <stdio.h>

#include <wayland-server-core.h>
#include <wayland-server-protocol.h>

#include <wlr/backend.h>

#include <wlr/render/allocator.h>
#include <wlr/render/pass.h>
#include <wlr/render/wlr_renderer.h>

#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_shm.h>
#include <wlr/types/wlr_xdg_shell.h>

#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_subcompositor.h>

#include <wlr/types/wlr_scene.h>


/*
 * ------------------------------------------------------------
 * Backend
 * ------------------------------------------------------------
 */

struct wlr_backend *
hades_backend_create(
    struct wl_display *display
) {
    struct wl_event_loop *loop =
        wl_display_get_event_loop(
            display
        );

    return wlr_backend_autocreate(
        loop,
        NULL
    );
}


int hades_backend_start(
    struct wlr_backend *backend
) {
    return wlr_backend_start(
        backend
    );
}


void hades_backend_destroy(
    struct wlr_backend *backend
) {
    if (backend) {
        wlr_backend_destroy(
            backend
        );
    }
}


void hades_backend_add_output_listener(
    struct wlr_backend *backend,
    struct wl_listener *listener
) {
    wl_signal_add(
        &backend->events.new_output,
        listener
    );
}


/*
 * ------------------------------------------------------------
 * Renderer
 * ------------------------------------------------------------
 */

struct wlr_renderer *
hades_renderer_create(
    struct wlr_backend *backend
) {
    /*
     * IMPORTANT:
     *
     * Do NOT call wlr_renderer_init_wl_display()
     * here.
     *
     * In particular, do not create another wl_display.
     *
     * The compositor already has its own Wayland display.
     */
    return wlr_renderer_autocreate(
        backend
    );
}


/*
 * ------------------------------------------------------------
 * Allocator
 * ------------------------------------------------------------
 */

struct wlr_allocator *
hades_allocator_create(
    struct wlr_backend *backend,
    struct wlr_renderer *renderer
) {
    return wlr_allocator_autocreate(
        backend,
        renderer
    );
}


/*
 * ------------------------------------------------------------
 * Output rendering
 * ------------------------------------------------------------
 */

int hades_output_init_render(
    struct wlr_output *output,
    struct wlr_allocator *allocator,
    struct wlr_renderer *renderer
) {
    /*
     * Attach the renderer and allocator to the output.
     */
    if (!wlr_output_init_render(
            output,
            allocator,
            renderer
        )) {
        return 0;
    }

    /*
     * Configure and enable the output.
     */
    struct wlr_output_state state;
    wlr_output_state_init(&state);

    wlr_output_state_set_enabled(
        &state,
        true
    );

    /*
     * Use the preferred mode when the backend provides one.
     */
    struct wlr_output_mode *mode =
        wlr_output_preferred_mode(output);

    if (mode != NULL) {
        wlr_output_state_set_mode(
            &state,
            mode
        );
    }

    /*
     * Apply the output configuration.
     */
    int success =
        wlr_output_commit_state(
            output,
            &state
        );

    wlr_output_state_finish(
        &state
    );

    if (!success) {
        return 0;
    }

    return 1;
}


int hades_output_render(
    struct wlr_output *output
) {
    fprintf(
        stderr,
        "\n[HADES RENDER] ---- frame start ----\n"
    );

    fprintf(
        stderr,
        "[HADES RENDER] output=%s size=%dx%d enabled=%d\n",
        output->name,
        output->width,
        output->height,
        output->enabled
    );

    if (!output->enabled) {
        fprintf(
            stderr,
            "[HADES RENDER] ERROR: output is disabled\n"
        );
        return 0;
    }

    if (output->width <= 0 || output->height <= 0) {
        fprintf(
            stderr,
            "[HADES RENDER] ERROR: invalid output dimensions\n"
        );
        return 0;
    }

    /*
     * Initialize output state properly.
     */
    struct wlr_output_state state;
    wlr_output_state_init(&state);

    fprintf(
        stderr,
        "[HADES RENDER] output state initialized\n"
    );

    /*
     * Begin render pass.
     */
    struct wlr_render_pass *pass =
        wlr_output_begin_render_pass(
            output,
            &state,
            NULL
        );

    if (!pass) {
        fprintf(
            stderr,
            "[HADES RENDER] ERROR: begin_render_pass returned NULL\n"
        );

        wlr_output_state_finish(&state);
        return 0;
    }

    fprintf(
        stderr,
        "[HADES RENDER] render pass acquired\n"
    );

    /*
     * Draw background rectangle.
     */
    struct wlr_render_rect_options rect = {
        .box = {
            .x = 0,
            .y = 0,
            .width = output->width,
            .height = output->height,
        },

        .color = {
            .r = 0.08f,
            .g = 0.08f,
            .b = 0.10f,
            .a = 1.0f,
        },

        .clip = NULL,

        .blend_mode =
            WLR_RENDER_BLEND_MODE_NONE,
    };

    wlr_render_pass_add_rect(
        pass,
        &rect
    );

    fprintf(
        stderr,
        "[HADES RENDER] background rectangle added\n"
    );

    /*
     * Submit render pass.
     */
    if (!wlr_render_pass_submit(pass)) {
        fprintf(
            stderr,
            "[HADES RENDER] ERROR: render pass submission failed\n"
        );

        wlr_output_state_finish(&state);
        return 0;
    }

    fprintf(
        stderr,
        "[HADES RENDER] render pass submitted\n"
    );

    /*
     * Commit output state.
     */
    if (!wlr_output_commit_state(
            output,
            &state
        )) {
        fprintf(
            stderr,
            "[HADES RENDER] ERROR: output commit failed\n"
        );

        wlr_output_state_finish(&state);
        return 0;
    }

    fprintf(
        stderr,
        "[HADES RENDER] output commit successful\n"
    );

    /*
     * Release state resources.
     */
    wlr_output_state_finish(&state);

    fprintf(
        stderr,
        "[HADES RENDER] ---- frame complete ----\n\n"
    );

    return 1;
}


/*
 * ------------------------------------------------------------
 * Output accessors
 *
 * main.cpp cannot see struct wlr_output, so field access
 * and signal registration happen here.
 * ------------------------------------------------------------
 */

const char *
hades_output_get_name(
    struct wlr_output *output
) {
    return output->name;
}


void hades_output_add_frame_listener(
    struct wlr_output *output,
    struct wl_listener *listener
) {
    wl_signal_add(
        &output->events.frame,
        listener
    );
}


void hades_output_add_destroy_listener(
    struct wlr_output *output,
    struct wl_listener *listener
) {
    wl_signal_add(
        &output->events.destroy,
        listener
    );
}


/*
 * ------------------------------------------------------------
 * wl_shm
 * ------------------------------------------------------------
 */

struct wlr_shm *
hades_shm_create(
    struct wl_display *display,
    struct wlr_renderer *renderer
) {
    /*
     * wlroots 0.20 provides the renderer-aware helper.
     *
     * Do not manually pass a format array.
     */
    return wlr_shm_create_with_renderer(
        display,
        1,
        renderer
    );
}


/*
 * ------------------------------------------------------------
 * XDG shell
 * ------------------------------------------------------------
 */

struct wlr_xdg_shell *
hades_xdg_shell_create(
    struct wl_display *display
) {
    return wlr_xdg_shell_create(
        display,
        3
    );
}


void hades_xdg_shell_add_new_toplevel_listener(
    struct wlr_xdg_shell *shell,
    struct wl_listener *listener
) {
    wl_signal_add(
        &shell->events.new_toplevel,
        listener
    );
}


const char *
hades_toplevel_get_title(
    struct wlr_xdg_toplevel *toplevel
) {
    return toplevel->title;
}


void hades_toplevel_add_destroy_listener(
    struct wlr_xdg_toplevel *toplevel,
    struct wl_listener *listener
) {
    wl_signal_add(
        &toplevel->events.destroy,
        listener
    );
}

int hades_create_compositor(
    struct wl_display *display,
    struct wlr_renderer *renderer
) {
    struct wlr_compositor *compositor =
        wlr_compositor_create(display, 6, renderer);

    if (!compositor) {
        fprintf(stderr, "[HADES] Failed to create wl_compositor\n");
        return 0;
    }

    fprintf(stderr, "[HADES] wl_compositor created (version 6)\n");
    return 1;
}

int hades_create_subcompositor(
    struct wl_display *display
) {
    struct wlr_subcompositor *subcompositor =
        wlr_subcompositor_create(display);

    if (!subcompositor) {
        fprintf(stderr, "[HADES] Failed to create wl_subcompositor\n");
        return 0;
    }

    fprintf(stderr, "[HADES] wl_subcompositor created\n");
    return 1;
}

/*
 * ------------------------------------------------------------
 * Scene graph
 * ------------------------------------------------------------
 */

struct wlr_scene *
hades_scene_create(void) {
    struct wlr_scene *scene =
        wlr_scene_create();

    if (!scene) {
        fprintf(stderr, "[HADES] Failed to create scene graph\n");
        return NULL;
    }

    fprintf(stderr, "[HADES] Scene graph created\n");
    return scene;
}

void hades_scene_destroy(
    struct wlr_scene *scene
) {
    if (!scene) {
        return;
    }

    wlr_scene_node_destroy(
        &scene->tree.node
    );

    fprintf(stderr, "[HADES] Scene graph destroyed\n");
}

struct wlr_scene_output *
hades_scene_output_create(
    struct wlr_scene *scene,
    struct wlr_output *output
) {
    struct wlr_scene_output *scene_output =
        wlr_scene_output_create(
            scene,
            output
        );

    if (!scene_output) {
        fprintf(
            stderr,
            "[HADES] Failed to create scene output\n"
        );
        return NULL;
    }

    fprintf(
        stderr,
        "[HADES] Scene output created for %s\n",
        output->name
    );

    return scene_output;
}

int hades_scene_output_commit(
    struct wlr_scene_output *scene_output
) {
    if (!scene_output) {
        fprintf(stderr, "[HADES] Scene output is NULL\n");
        return 0;
    }

    if (!wlr_scene_output_commit(
            scene_output,
            NULL
        )) {
        fprintf(stderr, "[HADES] Scene output commit failed\n");
        return 0;
    }

    fprintf(stderr, "[HADES] Scene output committed\n");
    return 1;
}

void hades_scene_output_destroy(
    struct wlr_scene_output *scene_output
) {
    if (!scene_output) {
        return;
    }

    wlr_scene_output_destroy(
        scene_output
    );

    fprintf(
        stderr,
        "[HADES] Scene output destroyed\n"
    );
}

struct wlr_scene_rect *
hades_scene_rect_create(
    struct wlr_scene *scene,
    int width,
    int height,
    const float color[4]
) {
    struct wlr_scene_rect *rect =
        wlr_scene_rect_create(
            &scene->tree,
            width,
            height,
            color
        );

    if (!rect) {
        fprintf(stderr, "[HADES] Failed to create scene background\n");
        return NULL;
    }

    fprintf(stderr, "[HADES] Scene background created\n");
    return rect;
}

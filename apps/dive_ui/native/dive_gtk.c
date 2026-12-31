#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <cairo.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// One colour + one word per state, never colour alone (a11y):
// idle bone/blue, listening teal, thinking violet, acting blue,
// done green, blocked amber, error crimson.
typedef enum {
    STATE_READY = 0,
    STATE_ACTING = 1,
    STATE_BLOCKED = 2,
    STATE_DONE = 3,
    STATE_ERROR = 4,
    STATE_LISTENING = 5,
    STATE_THINKING = 6
} DiveState;

typedef struct {
    GtkWidget *win;
    GtkWidget *pill;
    GtkWidget *avatar_area;
    GtkWidget *wave_area;
    GtkWidget *goal_lbl;
    GtkWidget *caption_lbl;
    GtkWidget *pill_area;
    GtkWidget *body;
    GtkWidget *entry;
    GtkWidget *output;
    GtkWidget *live_chk;
    GtkWidget *yes_chk;
    GtkWidget *verify_chk;
    GtkWidget *prov_combo;
    GtkWidget *meta_lbl;
    GtkWidget *stage_route;
    GtkWidget *stage_endorse;
    GtkWidget *stage_exec;
    GtkWidget *stage_watch;
    GtkWidget *aura_area;
    GtkWidget *hdr_box;
    GtkWidget *tools_box;
    GtkWidget *empty_card;
    GtkWidget *more_btn;
    GtkWidget *mic_btn;
    gboolean tools_open;
    gboolean has_run;
    gboolean reduced_motion;
    guint spring_id;
    double spring_from;
    double spring_to;
    double spring_t;
    char *agent_bin;
    char *status_text;
    GPid voice_pid;
    guint voice_watch_id;
    gboolean voice_alive;
    GPid repl_pid;
    int repl_in_fd;
    FILE *repl_out_fp;
    gboolean repl_alive;
    DiveState state;
    double t;
    int mode; // 0 = compact, 1 = expanded drawer, 2 = acting card, 3 = mini orb
    gboolean expanded;
    int collapsed_w;
    int expanded_w;
    guint anim_id;
} DiveNotchCtx;

static DiveNotchCtx *g_ctx = NULL;

static void apply_rounded_shape(GtkWidget *win, int width, int height, int radius) {
    if (!win || width <= 4 || height <= 4) return;
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_A1, width, height);
    cairo_t *cr = cairo_create(surf);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    double r = (double)radius;
    if (r > width * 0.5) r = width * 0.5;
    if (r > height * 0.5) r = height * 0.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, width - r, r, r, -M_PI * 0.5, 0.0);
    cairo_arc(cr, width - r, height - r, r, 0.0, M_PI * 0.5);
    cairo_arc(cr, r, height - r, r, M_PI * 0.5, M_PI);
    cairo_arc(cr, r, r, r, M_PI, 1.5 * M_PI);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 1);
    cairo_fill(cr);
    cairo_destroy(cr);

    cairo_region_t *reg = gdk_cairo_region_create_from_surface(surf);
    gtk_widget_shape_combine_region(win, reg);
    cairo_region_destroy(reg);
    cairo_surface_destroy(surf);
}

static void on_win_size_alloc(GtkWidget *win, GtkAllocation *alloc, gpointer data) {
    (void)data;
    if (!alloc) return;
    apply_rounded_shape(win, alloc->width, alloc->height, 24);
}

static char *dup_slice(const uint8_t *ptr, size_t len) {
    if (!ptr || len == 0) {
        char *empty = (char *)malloc(1);
        if (empty) empty[0] = '\0';
        return empty;
    }
    char *s = (char *)malloc(len + 1);
    if (!s) return NULL;
    memcpy(s, ptr, len);
    s[len] = '\0';
    return s;
}

static void position_top_center(GtkWidget *win, int width) {
    GdkDisplay *disp = gdk_display_get_default();
    if (!disp) return;
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geom;
    gdk_monitor_get_geometry(mon, &geom);
    gtk_window_move(GTK_WINDOW(win), geom.x + (geom.width - width) / 2, geom.y + 8);
}

static void rounded_rect_path(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI * 0.5, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, M_PI * 0.5);
    cairo_arc(cr, x + r, y + h - r, r, M_PI * 0.5, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 1.5 * M_PI);
    cairo_close_path(cr);
}

static void set_a11y(GtkWidget *w, const char *name, const char *desc) {
    if (!w) return;
    gtk_widget_set_tooltip_text(w, desc ? desc : name);
    AtkObject *acc = gtk_widget_get_accessible(w);
    if (acc) {
        atk_object_set_name(acc, name);
        if (desc) atk_object_set_description(acc, desc);
    }
}

static gboolean detect_reduced_motion(void) {
    const char *env = getenv("DIVE_REDUCED_MOTION");
    if (env && env[0] && strcmp(env, "0") != 0) return TRUE;
    GtkSettings *settings = gtk_settings_get_default();
    if (settings) {
        gboolean animations = TRUE;
        g_object_get(settings, "gtk-enable-animations", &animations, NULL);
        if (!animations) return TRUE;
    }
    return FALSE;
}

// 1. Glass top edge: frosted highlight + vibrancy ribbon + thinking shimmer.
// Crimson stays rare (Blood site rule): one short segment, stop, errors.

static gboolean on_draw_aura(GtkWidget *w, cairo_t *cr, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    int width = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w);
    if (width <= 2 || height <= 1) return FALSE;

    double shift = ctx ? sin(ctx->t * 0.9) * 0.08 : 0.0;
    cairo_pattern_t *pat = cairo_pattern_create_linear(0, 0, width, 0);
    cairo_pattern_add_color_stop_rgba(pat, 0.00, 0.788, 0.498, 0.992, 0.0);
    cairo_pattern_add_color_stop_rgba(pat, CLAMP(0.22 + shift, 0.05, 0.40), 0.663, 0.451, 0.984, 0.90);
    cairo_pattern_add_color_stop_rgba(pat, CLAMP(0.45 + shift, 0.25, 0.60), 1.000, 0.616, 0.773, 0.95);
    cairo_pattern_add_color_stop_rgba(pat, CLAMP(0.62 + shift, 0.45, 0.78), 1.000, 0.804, 0.573, 0.90);
    cairo_pattern_add_color_stop_rgba(pat, CLAMP(0.82 + shift, 0.65, 0.95), 0.471, 0.906, 0.808, 0.92);
    cairo_pattern_add_color_stop_rgba(pat, 1.00, 0.471, 0.918, 0.831, 0.0);

    cairo_set_source(cr, pat);
    cairo_rectangle(cr, 0, 0, width, height);
    cairo_fill(cr);
    cairo_pattern_destroy(pat);

    // macOS-glass specular top edge.
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.55);
    cairo_rectangle(cr, 24, 0, width - 48, 1);
    cairo_fill(cr);

    // Thinking/listening shimmer: a soft band travelling the ribbon.
    DiveState st = ctx ? ctx->state : STATE_READY;
    if (ctx && !ctx->reduced_motion &&
        (st == STATE_THINKING || st == STATE_LISTENING || st == STATE_ACTING)) {
        double phase = fmod(ctx->t * 0.55, 1.4) - 0.2;
        double bx = phase * width;
        cairo_pattern_t *shim = cairo_pattern_create_linear(bx - 90, 0, bx + 90, 0);
        cairo_pattern_add_color_stop_rgba(shim, 0.0, 1, 1, 1, 0.0);
        cairo_pattern_add_color_stop_rgba(shim, 0.5, 1, 1, 1, 0.75);
        cairo_pattern_add_color_stop_rgba(shim, 1.0, 1, 1, 1, 0.0);
        cairo_set_source(cr, shim);
        cairo_rectangle(cr, 0, 0, width, height);
        cairo_fill(cr);
        cairo_pattern_destroy(shim);
    }
    return TRUE;
}

// 2. Signature Blue Cursor Mascot Avatar with soft glow & blinking pill eyes
static gboolean on_draw_avatar(GtkWidget *w, cairo_t *cr, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    int W = gtk_widget_get_allocated_width(w);
    int H = gtk_widget_get_allocated_height(w);
    double t = ctx ? ctx->t : 0.0;
    DiveState st = ctx ? ctx->state : STATE_READY;

    // Dark rounded icon backing (matches BUADive notch-action.png)
    rounded_rect_path(cr, 0, 0, W, H, 7.0);
    cairo_set_source_rgba(cr, 0.09, 0.10, 0.13, 1.0);
    cairo_fill(cr);

    // Subtle state glow behind the cursor mascot
    cairo_pattern_t *glow = cairo_pattern_create_radial(W * 0.5, H * 0.5, 2.0, W * 0.5, H * 0.5, W * 0.56);
    if (st == STATE_BLOCKED) {
        cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.96, 0.62, 0.04, 0.42);
    } else if (st == STATE_ERROR) {
        cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.94, 0.27, 0.27, 0.45);
    } else if (st == STATE_DONE) {
        cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.06, 0.73, 0.51, 0.36);
    } else if (st == STATE_LISTENING) {
        cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.10, 0.78, 0.72, 0.42);
    } else if (st == STATE_THINKING) {
        cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.62, 0.42, 0.98, 0.42);
    } else {
        cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.30, 0.58, 1.00, 0.38);
    }
    cairo_pattern_add_color_stop_rgba(glow, 1.0, 0.0, 0.0, 0.0, 0.0);
    cairo_set_source(cr, glow);
    cairo_rectangle(cr, 0, 0, W, H);
    cairo_fill(cr);
    cairo_pattern_destroy(glow);

    double bob = (ctx && ctx->reduced_motion) ? 0.0 : sin(t * 2.6) * (st == STATE_ACTING ? 1.2 : 0.6);
    cairo_save(cr);
    cairo_translate(cr, 0, bob);

    // Rounded cursor mascot silhouette (pointing up-right like BUADive cursor.png)
    double s = (double)H / 32.0;
    cairo_new_path(cr);
    cairo_move_to(cr, 24.0 * s, 5.2 * s);
    cairo_curve_to(cr, 25.4 * s, 4.2 * s, 26.8 * s, 5.5 * s, 25.9 * s, 7.1 * s);
    cairo_line_to(cr, 18.6 * s, 25.2 * s);
    cairo_curve_to(cr, 17.8 * s, 27.1 * s, 15.1 * s, 27.0 * s, 14.5 * s, 25.0 * s);
    cairo_line_to(cr, 12.6 * s, 19.2 * s);
    cairo_curve_to(cr, 12.3 * s, 18.4 * s, 11.7 * s, 17.8 * s, 10.9 * s, 17.5 * s);
    cairo_line_to(cr, 5.6 * s, 15.6 * s);
    cairo_curve_to(cr, 3.6 * s, 14.9 * s, 3.7 * s, 12.2 * s, 5.6 * s, 11.4 * s);
    cairo_close_path(cr);

    cairo_pattern_t *body = cairo_pattern_create_linear(6 * s, 24 * s, 26 * s, 5 * s);
    if (st == STATE_BLOCKED) {
        cairo_pattern_add_color_stop_rgb(body, 0.0, 0.85, 0.47, 0.02);
        cairo_pattern_add_color_stop_rgb(body, 1.0, 0.99, 0.83, 0.30);
    } else if (st == STATE_ERROR) {
        cairo_pattern_add_color_stop_rgb(body, 0.0, 0.86, 0.15, 0.15);
        cairo_pattern_add_color_stop_rgb(body, 1.0, 0.99, 0.65, 0.65);
    } else if (st == STATE_LISTENING) {
        cairo_pattern_add_color_stop_rgb(body, 0.0, 0.05, 0.62, 0.58);
        cairo_pattern_add_color_stop_rgb(body, 1.0, 0.55, 0.95, 0.88);
    } else if (st == STATE_THINKING) {
        cairo_pattern_add_color_stop_rgb(body, 0.0, 0.45, 0.28, 0.88);
        cairo_pattern_add_color_stop_rgb(body, 1.0, 0.82, 0.68, 1.00);
    } else if (st == STATE_DONE) {
        cairo_pattern_add_color_stop_rgb(body, 0.0, 0.05, 0.58, 0.38);
        cairo_pattern_add_color_stop_rgb(body, 1.0, 0.55, 0.92, 0.72);
    } else {
        cairo_pattern_add_color_stop_rgb(body, 0.0, 0.22, 0.49, 0.99);
        cairo_pattern_add_color_stop_rgb(body, 0.65, 0.38, 0.66, 1.00);
        cairo_pattern_add_color_stop_rgb(body, 1.0, 0.70, 0.84, 1.00);
    }
    cairo_set_source(cr, body);
    cairo_fill(cr);
    cairo_pattern_destroy(body);

    // Adorable blinking vertical pill eyes (shifted slightly when acting)
    double blink_phase = fmod(t, 4.2);
    double eye_scale_y = (blink_phase > 4.02) ? 0.18 : 1.0;
    double look_x = (st == STATE_ACTING || st == STATE_THINKING) ? sin(t * 4.0) * 0.9 * s : 0.0;
    double eye_h = 4.6 * s * eye_scale_y;
    double eye_y = (13.4 * s) - eye_h * 0.5;

    cairo_set_source_rgb(cr, 0.03, 0.04, 0.06);
    rounded_rect_path(cr, 15.6 * s + look_x, eye_y, 2.5 * s, eye_h, 1.2 * s);
    cairo_fill(cr);
    rounded_rect_path(cr, 19.6 * s + look_x, eye_y, 2.5 * s, eye_h, 1.2 * s);
    cairo_fill(cr);

    cairo_restore(cr);
    return TRUE;
}

// 3. Signature Multi-Bar Waveform (BUADive / Muse live activity equalizer)
static gboolean on_draw_wave(GtkWidget *w, cairo_t *cr, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    int W = gtk_widget_get_allocated_width(w);
    int H = gtk_widget_get_allocated_height(w);
    double t = ctx ? ctx->t : 0.0;
    DiveState st = ctx ? ctx->state : STATE_READY;

    const int bars = 13;
    double bar_w = 2.0;
    double gap = (double)(W - bars * bar_w) / (double)(bars - 1);
    double cy = H * 0.5;

    for (int i = 0; i < bars; i++) {
        double dist = fabs((double)i - (bars - 1) * 0.5) / ((bars - 1) * 0.5);
        double env = 1.0 - dist * dist * 0.78;
        double speed = (st == STATE_ACTING) ? 7.0 : (st == STATE_LISTENING ? 9.0 : (st == STATE_THINKING ? 4.5 : 2.2));
        double amp = (st == STATE_ACTING) ? 0.95 : (st == STATE_LISTENING ? 1.0 : (st == STATE_THINKING ? 0.62 : (st == STATE_BLOCKED ? 0.52 : 0.34)));
        // Pseudo voice level: two detuned sines so listening feels reactive.
        double level = 0.72 + 0.28 * sin(t * 3.1) * sin(t * 1.37 + 1.1);
        if (ctx && ctx->reduced_motion) level = 0.55;
        double wave = 0.5 + 0.5 * sin(t * speed - i * 0.65) * level;
        double bh = 3.0 + (H - 5.0) * env * amp * (0.28 + 0.72 * wave);
        double x = i * (bar_w + gap);

        if (st == STATE_BLOCKED) {
            cairo_set_source_rgba(cr, 0.99, 0.78, 0.34, 0.55 + 0.45 * env);
        } else if (st == STATE_ERROR) {
            cairo_set_source_rgba(cr, 0.98, 0.44, 0.44, 0.55 + 0.45 * env);
        } else if (st == STATE_DONE) {
            cairo_set_source_rgba(cr, 0.52, 0.94, 0.76, 0.55 + 0.45 * env);
        } else if (st == STATE_LISTENING) {
            cairo_set_source_rgba(cr, 0.45, 0.94, 0.88, 0.55 + 0.45 * env);
        } else if (st == STATE_THINKING) {
            cairo_set_source_rgba(cr, 0.78, 0.66, 1.00, 0.55 + 0.45 * env);
        } else {
            cairo_set_source_rgba(cr, 0.95, 0.96, 0.98, 0.48 + 0.52 * env);
        }
        rounded_rect_path(cr, x, cy - bh * 0.5, bar_w, bh, 1.0);
        cairo_fill(cr);
    }
    return TRUE;
}

// 4. Crisp High-Contrast White Status Pill with Rotating Dotted Spinner (exact notch-action.png!)
static gboolean on_draw_status_pill(GtkWidget *w, cairo_t *cr, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    int W = gtk_widget_get_allocated_width(w);
    int H = gtk_widget_get_allocated_height(w);
    double t = ctx ? ctx->t : 0.0;
    DiveState st = ctx ? ctx->state : STATE_READY;
    const char *label = (ctx && ctx->status_text) ? ctx->status_text : "Ready";

    rounded_rect_path(cr, 0, 1, W, H - 2, (H - 2) * 0.5);
    if (st == STATE_BLOCKED) {
        cairo_set_source_rgb(cr, 0.99, 0.93, 0.78);
    } else if (st == STATE_ERROR) {
        cairo_set_source_rgb(cr, 0.99, 0.86, 0.86);
    } else if (st == STATE_LISTENING) {
        cairo_set_source_rgb(cr, 0.86, 0.98, 0.95);
    } else if (st == STATE_THINKING) {
        cairo_set_source_rgb(cr, 0.93, 0.89, 1.00);
    } else if (st == STATE_DONE) {
        cairo_set_source_rgb(cr, 0.87, 0.98, 0.91);
    } else {
        cairo_set_source_rgb(cr, 0.957, 0.945, 0.933); // bone #f4f1ee
    }
    cairo_fill(cr);

    double cx = 14.0;
    double cy = H * 0.5;
    if (st == STATE_ACTING || st == STATE_THINKING || st == STATE_LISTENING) {
        const int dots = 8;
        for (int i = 0; i < dots; i++) {
            double ang = t * 5.0 + i * (2.0 * M_PI / dots);
            double dx = cx + cos(ang) * 5.0;
            double dy = cy + sin(ang) * 5.0;
            double a = 0.20 + 0.80 * ((double)i / (dots - 1));
            cairo_set_source_rgba(cr, 0.06, 0.07, 0.09, a);
            cairo_arc(cr, dx, dy, 1.15, 0, 2.0 * M_PI);
            cairo_fill(cr);
        }
    } else if (st == STATE_DONE) {
        cairo_set_source_rgb(cr, 0.04, 0.55, 0.36);
        cairo_arc(cr, cx, cy, 4.2, 0, 2.0 * M_PI);
        cairo_fill(cr);
    } else if (st == STATE_BLOCKED) {
        cairo_set_source_rgb(cr, 0.78, 0.42, 0.02);
        cairo_arc(cr, cx, cy, 4.2, 0, 2.0 * M_PI);
        cairo_fill(cr);
    } else if (st == STATE_ERROR) {
        cairo_set_source_rgb(cr, 0.80, 0.14, 0.14);
        cairo_arc(cr, cx, cy, 4.2, 0, 2.0 * M_PI);
        cairo_fill(cr);
    } else {
        // Gentle ready ring + sky dot
        cairo_set_source_rgb(cr, 0.22, 0.49, 0.99);
        cairo_arc(cr, cx, cy, 3.8, 0, 2.0 * M_PI);
        cairo_fill(cr);
    }

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.5);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, label, &ext);
    cairo_set_source_rgb(cr, 0.05, 0.06, 0.08);
    cairo_move_to(cr, 25.0, cy - (ext.height * 0.5 + ext.y_bearing));
    cairo_show_text(cr, label);
    return TRUE;
}

static gboolean on_anim_tick(gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ctx) return FALSE;
    ctx->t += ctx->reduced_motion ? 0.0 : 0.05;
    if (ctx->avatar_area) gtk_widget_queue_draw(ctx->avatar_area);
    if (ctx->wave_area) gtk_widget_queue_draw(ctx->wave_area);
    if (ctx->pill_area) gtk_widget_queue_draw(ctx->pill_area);
    if (ctx->aura_area) gtk_widget_queue_draw(ctx->aura_area);
    return TRUE;
}

static void set_state_text(DiveNotchCtx *ctx, DiveState st, const char *status, const char *caption) {
    if (!ctx) return;
    ctx->state = st;
    free(ctx->status_text);
    ctx->status_text = strdup(status ? status : "Ready");
    if (caption && ctx->caption_lbl) {
        gtk_label_set_text(GTK_LABEL(ctx->caption_lbl), caption);
    }
    if (st == STATE_ACTING || st == STATE_THINKING || st == STATE_LISTENING) {
        ctx->has_run = TRUE;
        if (ctx->empty_card) gtk_widget_hide(ctx->empty_card);
    }
    if (ctx->avatar_area) gtk_widget_queue_draw(ctx->avatar_area);
    if (ctx->wave_area) gtk_widget_queue_draw(ctx->wave_area);
    if (ctx->pill_area) gtk_widget_queue_draw(ctx->pill_area);
}

static void set_output_text(DiveNotchCtx *ctx, const char *text) {
    if (!ctx || !ctx->output) return;
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(ctx->output));
    gtk_text_buffer_set_text(buf, text ? text : "", -1);
}

static void set_stage_badge(GtkWidget *lbl, const char *text, const char *css_cls) {
    if (!lbl) return;
    const char *glyph = "○ ";
    if (strcmp(css_cls, "stage-ok") == 0) glyph = "✓ ";
    else if (strcmp(css_cls, "stage-block") == 0) glyph = "! ";
    else if (strcmp(css_cls, "stage-err") == 0) glyph = "× ";
    char buf[96];
    snprintf(buf, sizeof(buf), "%s%s", glyph, text);
    gtk_label_set_text(GTK_LABEL(lbl), buf);
    GtkStyleContext *sc = gtk_widget_get_style_context(lbl);
    gtk_style_context_remove_class(sc, "stage-idle");
    gtk_style_context_remove_class(sc, "stage-ok");
    gtk_style_context_remove_class(sc, "stage-block");
    gtk_style_context_remove_class(sc, "stage-err");
    gtk_style_context_add_class(sc, css_cls);
}

static gboolean extract_tag_us(const char *hay, const char *tag, char *buf, size_t bufsz) {
    const char *p = strstr(hay, tag);
    if (!p) return FALSE;
    p += strlen(tag);
    size_t k = 0;
    while (*p >= '0' && *p <= '9' && k + 1 < bufsz) {
        buf[k++] = *p++;
    }
    buf[k] = '\0';
    return k > 0;
}

static void update_timeline_from_output(DiveNotchCtx *ctx, const char *body, gboolean ok, const char *elapsed_us) {
    if (!ctx) return;
    char rbuf[32] = {0}, vbuf[32] = {0}, tbuf[32] = {0}, gbuf[32] = {0}, qbuf[32] = {0};
    char lbl[64];

    if (extract_tag_us(body, "route=", rbuf, sizeof(rbuf))) {
        snprintf(lbl, sizeof(lbl), "%s µs", rbuf);
        set_stage_badge(ctx->stage_route, lbl, "stage-ok");
    } else if (strstr(body, "[qasida-warm]") || strstr(body, "[qasida-route]")) {
        set_stage_badge(ctx->stage_route, "ok", "stage-ok");
    } else {
        set_stage_badge(ctx->stage_route, "ready", "stage-idle");
    }

    if (strstr(body, "DENY ") || strstr(body, "BLOCKED (high)")) {
        snprintf(lbl, sizeof(lbl), "blocked");
        set_stage_badge(ctx->stage_endorse, lbl, "stage-block");
    } else if (extract_tag_us(body, "val=", vbuf, sizeof(vbuf))) {
        snprintf(lbl, sizeof(lbl), "%s µs", vbuf);
        set_stage_badge(ctx->stage_endorse, lbl, "stage-ok");
    } else {
        set_stage_badge(ctx->stage_endorse, "untrusted<t>", "stage-idle");
    }

    if (extract_tag_us(body, "tool=", tbuf, sizeof(tbuf))) {
        snprintf(lbl, sizeof(lbl), "%s µs", tbuf);
        set_stage_badge(ctx->stage_exec, lbl, ok ? "stage-ok" : "stage-err");
    } else if (elapsed_us && elapsed_us[0]) {
        snprintf(lbl, sizeof(lbl), "%s µs", elapsed_us);
        set_stage_badge(ctx->stage_exec, lbl, ok ? "stage-ok" : "stage-err");
    } else {
        set_stage_badge(ctx->stage_exec, "safe-argv", "stage-idle");
    }

    if (extract_tag_us(body, "grab_us=", gbuf, sizeof(gbuf)) && extract_tag_us(body, "qasida_us=", qbuf, sizeof(qbuf))) {
        snprintf(lbl, sizeof(lbl), "%s+%s µs", gbuf, qbuf);
        gboolean settled = (strstr(body, "WATCH_SETTLED") != NULL) || (strstr(body, "settle=ok") != NULL);
        set_stage_badge(ctx->stage_watch, lbl, settled ? "stage-ok" : "stage-idle");
    } else if (strstr(body, "WATCH_SETTLED") || strstr(body, "settle=ok")) {
        set_stage_badge(ctx->stage_watch, "settled", "stage-ok");
    } else {
        set_stage_badge(ctx->stage_watch, "mit-shm", "stage-idle");
    }
}

static gboolean start_repl_worker(DiveNotchCtx *ctx) {
    if (!ctx || !ctx->agent_bin) return FALSE;
    char *argv[] = { "stdbuf", "-oL", ctx->agent_bin, "repl", "--framed", NULL };
    int in_fd = -1, out_fd = -1;
    GError *err = NULL;
    gboolean ok = g_spawn_async_with_pipes(
        NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
        NULL, NULL, &ctx->repl_pid, &in_fd, &out_fd, NULL, &err
    );
    if (!ok) {
        if (err) g_error_free(err);
        ctx->repl_alive = FALSE;
        return FALSE;
    }
    ctx->repl_in_fd = in_fd;
    ctx->repl_out_fp = fdopen(out_fd, "r");
    if (!ctx->repl_out_fp) {
        close(in_fd);
        close(out_fd);
        g_spawn_close_pid(ctx->repl_pid);
        ctx->repl_alive = FALSE;
        return FALSE;
    }
    char line[256];
    if (fgets(line, sizeof(line), ctx->repl_out_fp) && strncmp(line, "READY\t", 6) == 0) {
        ctx->repl_alive = TRUE;
        return TRUE;
    }
    fclose(ctx->repl_out_fp);
    ctx->repl_out_fp = NULL;
    close(ctx->repl_in_fd);
    ctx->repl_in_fd = -1;
    g_spawn_close_pid(ctx->repl_pid);
    ctx->repl_alive = FALSE;
    return FALSE;
}

static void stop_repl_worker(DiveNotchCtx *ctx) {
    if (!ctx || !ctx->repl_alive) return;
    const char *bye = "quit\n";
    ssize_t wr = write(ctx->repl_in_fd, bye, strlen(bye));
    (void)wr;
    if (ctx->repl_out_fp) {
        fclose(ctx->repl_out_fp);
        ctx->repl_out_fp = NULL;
    }
    if (ctx->repl_in_fd >= 0) {
        close(ctx->repl_in_fd);
        ctx->repl_in_fd = -1;
    }
    g_spawn_close_pid(ctx->repl_pid);
    ctx->repl_alive = FALSE;
}

static gboolean send_repl_line(DiveNotchCtx *ctx, const char *wire_line, const char *ok_status, const char *ok_caption, const char *prov_name, gboolean live) {
    if (!ctx || !ctx->repl_alive || !ctx->repl_out_fp) return FALSE;
    set_state_text(ctx, STATE_THINKING, "thinking", "thinking…");
    while (gtk_events_pending()) gtk_main_iteration();
    set_state_text(ctx, STATE_ACTING, "acting", ok_caption);
    while (gtk_events_pending()) gtk_main_iteration();

    size_t len = strlen(wire_line);
    ssize_t w1 = write(ctx->repl_in_fd, wire_line, len);
    ssize_t w2 = write(ctx->repl_in_fd, "\n", 1);
    if (w1 < 0 || w2 < 0) {
        stop_repl_worker(ctx);
        return FALSE;
    }

    GString *acc = g_string_new("");
    char line[2048];
    gboolean got_end = FALSE;
    gboolean ok = TRUE;
    char elapsed_us[32] = "0";

    while (fgets(line, sizeof(line), ctx->repl_out_fp)) {
        if (strncmp(line, "END_REPLY\t", 10) == 0) {
            got_end = TRUE;
            char *parts[6] = {0};
            char *copy = strdup(line);
            char *tok = strtok(copy, "\t\r\n");
            int idx = 0;
            while (tok && idx < 6) {
                parts[idx++] = tok;
                tok = strtok(NULL, "\t\r\n");
            }
            if (idx >= 2) ok = (strcmp(parts[1], "1") == 0);
            if (idx >= 5) snprintf(elapsed_us, sizeof(elapsed_us), "%s", parts[4]);
            free(copy);
            break;
        }
        g_string_append(acc, line);
    }

    if (!got_end) {
        g_string_free(acc, TRUE);
        stop_repl_worker(ctx);
        return FALSE;
    }

    g_strchomp(acc->str);
    const char *body = acc->str[0] ? acc->str : "(ok)";
    set_output_text(ctx, body);
    update_timeline_from_output(ctx, body, ok, elapsed_us);

    if (strstr(body, "DENY ") != NULL || strstr(body, "BLOCKED (high)") != NULL) {
        set_state_text(ctx, STATE_BLOCKED, "blocked", "guarded by qasida / consent policy.");
    } else if (ok) {
        set_state_text(ctx, STATE_DONE, ok_status, ok_caption);
    } else {
        set_state_text(ctx, STATE_ERROR, "error", "that returned an error.");
    }

    if (ctx->meta_lbl) {
        char mbuf[192];
        snprintf(mbuf, sizeof(mbuf), "warm · last %s µs · %s · %s · mit-shm + untrusted<t>",
                 elapsed_us, prov_name ? prov_name : "mock", live ? "live" : "dry-run");
        gtk_label_set_text(GTK_LABEL(ctx->meta_lbl), mbuf);
    }

    g_string_free(acc, TRUE);
    return TRUE;
}

static void run_agent_argv(DiveNotchCtx *ctx, char **argv, const char *ok_status, const char *ok_caption) {
    if (!ctx || !argv || !argv[0]) return;
    set_state_text(ctx, STATE_THINKING, "thinking", "thinking…");
    while (gtk_events_pending()) gtk_main_iteration();
    set_state_text(ctx, STATE_ACTING, "acting", ok_caption);
    while (gtk_events_pending()) gtk_main_iteration();

    gchar *out = NULL;
    gchar *err = NULL;
    gint exit_status = 0;
    GError *gerr = NULL;
    gboolean spawned = g_spawn_sync(
        NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
        NULL, NULL, &out, &err, &exit_status, &gerr
    );
    if (!spawned) {
        set_state_text(ctx, STATE_ERROR, "error", "could not start dive_agent.");
        set_output_text(ctx, gerr ? gerr->message : "spawn error");
        if (gerr) g_error_free(gerr);
        g_free(out);
        g_free(err);
        return;
    }

    const char *body = (out && out[0]) ? out : ((err && err[0]) ? err : "(no output)");
    set_output_text(ctx, body);
    update_timeline_from_output(ctx, body, exit_status == 0, "");

    if (strstr(body, "DENY ") != NULL || strstr(body, "BLOCKED (high)") != NULL) {
        set_state_text(ctx, STATE_BLOCKED, "blocked", "guarded by qasida / consent policy.");
    } else if (exit_status == 0) {
        set_state_text(ctx, STATE_DONE, ok_status, ok_caption);
    } else {
        set_state_text(ctx, STATE_ERROR, "error", "that returned an error.");
    }
    g_free(out);
    g_free(err);
}


static void set_expanded(DiveNotchCtx *ctx, gboolean expanded);
// Real voice: mic -> dive-voice (whisper.cpp) -> steer-exec --stdin.
// Toggle with mic button, alt+shift+space, or SIGUSR2 (dive-hotkey --voice).
static void append_output_text(DiveNotchCtx *ctx, const char *text) {
    if (!ctx || !ctx->output || !text) return;
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(ctx->output));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buf, &end);
    gtk_text_buffer_insert(buf, &end, text, -1);
}
static gboolean voice_io_watch(GIOChannel *ch, GIOCondition cond, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    gchar *line = NULL; gsize len = 0;
    GIOStatus st = g_io_channel_read_line(ch, &line, &len, NULL, NULL);
    if (st == G_IO_STATUS_NORMAL && line) {
        append_output_text(ctx, line);
        if (strstr(line, "heard:") == line)
            set_state_text(ctx, STATE_LISTENING, "listening", line + 7);
        g_free(line);
        return TRUE;
    }
    if (cond & (G_IO_HUP | G_IO_ERR)) return FALSE;
    return TRUE;
}
static void voice_child_watch(GPid pid, gint status, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ctx) return;
    ctx->voice_alive = FALSE;
    ctx->voice_pid = 0;
    if (ctx->mic_btn) gtk_button_set_label(GTK_BUTTON(ctx->mic_btn), "🎙 mic");
    if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        set_state_text(ctx, STATE_ERROR, "voice not ready",
                       "run once: dive-voice --setup");
        append_output_text(ctx, "\nvoice exited — run: dive-voice --setup && dive-voice --doctor\n");
    } else if (ctx->state == STATE_LISTENING) {
        set_state_text(ctx, STATE_READY, "ready", "voice off.");
    }
    g_spawn_close_pid(pid);
}
static void stop_voice(DiveNotchCtx *ctx) {
    if (!ctx || !ctx->voice_alive || ctx->voice_pid <= 0) return;
    kill(ctx->voice_pid, SIGTERM);
}
static char *find_voice_bin(DiveNotchCtx *ctx) {
    const char *env = getenv("DIVE_VOICE_BIN");
    if (env && access(env, X_OK) == 0) return strdup(env);
    if (ctx && ctx->agent_bin) {
        char *dir = g_path_get_dirname(ctx->agent_bin);
        char *cand = g_build_filename(dir, "dive-voice", NULL);
        g_free(dir);
        if (access(cand, X_OK) == 0) return cand;
        g_free(cand);
        char *dir2 = g_path_get_dirname(ctx->agent_bin);
        char *repo = g_build_filename(dir2, "..", "scripts", "voice_stream.sh", NULL);
        g_free(dir2);
        if (access(repo, X_OK) == 0) return repo;
        g_free(repo);
    }
    if (access("/usr/local/bin/dive-voice", X_OK) == 0)
        return strdup("/usr/local/bin/dive-voice");
    return g_find_program_in_path("dive-voice");
}
static void toggle_voice(DiveNotchCtx *ctx) {
    if (!ctx) return;
    if (ctx->voice_alive) { stop_voice(ctx); return; }
    char *voice_bin = find_voice_bin(ctx);
    if (!voice_bin) {
        set_state_text(ctx, STATE_ERROR, "voice not ready",
                       "dive-voice missing — reinstall .deb");
        return;
    }
    if (!ctx->expanded) set_expanded(ctx, TRUE);
    gboolean yes = ctx->yes_chk && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->yes_chk));
    gboolean verify = ctx->verify_chk && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->verify_chk));
    char *argv[8]; int i = 0;
    argv[i++] = voice_bin;
    argv[i++] = "--stream";
    argv[i++] = "--live";
    if (yes) argv[i++] = "--yes";
    if (verify) argv[i++] = "--verify";
    argv[i] = NULL;
    gchar **envp = g_get_environ();
    if (ctx->agent_bin) envp = g_environ_setenv(envp, "DIVE_BIN", ctx->agent_bin, TRUE);
    gint out_fd = -1, err_fd = -1; GError *err = NULL;
    gboolean ok = g_spawn_async_with_pipes(NULL, argv, envp,
        G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
        NULL, NULL, &ctx->voice_pid, NULL, &out_fd, &err_fd, &err);
    g_strfreev(envp);
    if (!ok) {
        set_state_text(ctx, STATE_ERROR, "voice failed",
                       err ? err->message : "could not start dive-voice");
        if (err) g_error_free(err);
        g_free(voice_bin);
        return;
    }
    ctx->voice_alive = TRUE;
    if (ctx->mic_btn) gtk_button_set_label(GTK_BUTTON(ctx->mic_btn), "■ stop");
    set_state_text(ctx, STATE_LISTENING, "listening",
                   "listening — speak a command. esc stops.");
    set_output_text(ctx, "voice on (whisper local) — say: open terminal / snap left / stop\n");
    GIOChannel *ch = g_io_channel_unix_new(out_fd);
    g_io_channel_set_flags(ch, G_IO_FLAG_NONBLOCK, NULL);
    ctx->voice_watch_id = g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR,
                                         voice_io_watch, ctx);
    g_io_channel_unref(ch);
    if (err_fd >= 0) {
        GIOChannel *ech = g_io_channel_unix_new(err_fd);
        g_io_channel_set_flags(ech, G_IO_FLAG_NONBLOCK, NULL);
        g_io_add_watch(ech, G_IO_IN | G_IO_HUP | G_IO_ERR, voice_io_watch, ctx);
        g_io_channel_unref(ech);
    }
    g_child_watch_add(ctx->voice_pid, voice_child_watch, ctx);
    g_free(voice_bin);
}

// Spring expand/collapse: ease-out-back width with a small overshoot,
// ~280ms. Reduced motion (env or GTK setting) makes it instant.
static gboolean spring_tick(gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ctx) return FALSE;
    ctx->spring_t += 0.055;
    double t = ctx->spring_t;
    if (t >= 1.0) {
        t = 1.0;
        ctx->spring_id = 0;
    }
    double c1 = 1.20158; // gentle overshoot, not bouncy
    double c3 = c1 + 1.0;
    double u = t - 1.0;
    double eased = 1.0 + c3 * u * u * u + c1 * u * u;
    double w = ctx->spring_from + (ctx->spring_to - ctx->spring_from) * eased;
    if (w < 160) w = 160;
    gtk_widget_set_size_request(ctx->pill, (int)w, -1);
    position_top_center(ctx->win, (int)w);
    return t < 1.0;
}

static void spring_to_width(DiveNotchCtx *ctx, int target) {
    if (!ctx || !ctx->pill) return;
    GtkAllocation alloc;
    gtk_widget_get_allocation(ctx->pill, &alloc);
    ctx->spring_from = alloc.width > 10 ? alloc.width : target;
    ctx->spring_to = target;
    ctx->spring_t = 0.0;
    if (ctx->reduced_motion || ctx->spring_from == ctx->spring_to) {
        gtk_widget_set_size_request(ctx->pill, target, -1);
        position_top_center(ctx->win, target);
        return;
    }
    if (!ctx->spring_id) ctx->spring_id = g_timeout_add(16, spring_tick, ctx);
}

static void set_expanded(DiveNotchCtx *ctx, gboolean expanded) {
    if (!ctx || !ctx->win || !ctx->pill || !ctx->body) return;
    ctx->expanded = expanded;
    if (expanded) {
        gtk_widget_show(ctx->body);
        if (ctx->tools_box && !ctx->tools_open) gtk_widget_hide(ctx->tools_box);
        if (ctx->empty_card && ctx->has_run) gtk_widget_hide(ctx->empty_card);
        if (ctx->caption_lbl) gtk_widget_show(ctx->caption_lbl);
        spring_to_width(ctx, ctx->expanded_w);
        if (ctx->entry) gtk_widget_grab_focus(ctx->entry);
    } else {
        gtk_widget_hide(ctx->body);
        spring_to_width(ctx, ctx->collapsed_w);
    }
}

static void toggle_notch(DiveNotchCtx *ctx) {
    if (!ctx) return;
    set_expanded(ctx, !ctx->expanded);
}

static void toggle_tools(DiveNotchCtx *ctx) {
    if (!ctx || !ctx->tools_box) return;
    ctx->tools_open = !ctx->tools_open;
    if (ctx->tools_open) gtk_widget_show_all(ctx->tools_box);
    else gtk_widget_hide(ctx->tools_box);
}

static void on_entry_activate(GtkEntry *entry, gpointer data) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    const char *text = gtk_entry_get_text(entry);
    if (!ctx || !text || !text[0]) return;

    gtk_label_set_text(GTK_LABEL(ctx->goal_lbl), text);

    gboolean live = ctx->live_chk && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->live_chk));
    gboolean yes = ctx->yes_chk && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->yes_chk));
    gboolean verify = ctx->verify_chk && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->verify_chk));
    char *prov = ctx->prov_combo ? gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(ctx->prov_combo)) : NULL;
    const char *pname = (prov && prov[0]) ? prov : "mock";

    if (ctx->repl_alive) {
        char wire[1024];
        snprintf(wire, sizeof(wire), "RUN\t%d\t%d\t%d\t%s\t%s", live ? 1 : 0, yes ? 1 : 0, verify ? 1 : 0, pname, text);
        if (send_repl_line(ctx, wire, live ? "done" : "dry-run", text, pname, live)) {
            if (prov) g_free(prov);
            return;
        }
    }

    char *argv[10];
    int i = 0;
    argv[i++] = ctx->agent_bin;
    argv[i++] = "run";
    if (live) argv[i++] = "--live";
    if (yes) argv[i++] = "--yes";
    if (strcmp(pname, "mock") != 0) {
        argv[i++] = "--provider";
        argv[i++] = (char *)pname;
    }
    argv[i++] = (char *)text;
    argv[i] = NULL;
    run_agent_argv(ctx, argv, live ? "done" : "dry-run", text);
    if (prov) g_free(prov);
}

static void on_quick_cmd(GtkWidget *w, gpointer data) {
    (void)w;
    DiveNotchCtx *ctx = g_ctx;
    const char *subcmd = (const char *)data;
    if (!ctx || !subcmd) return;
    if (strcmp(subcmd, "steer") == 0) { toggle_voice(ctx); return; }
    const char *status = "ready";
    const char *cap = "done.";
    if (strcmp(subcmd, "stop") == 0) { status = "stopped"; cap = "stopped. agenda cleared."; }
    else if (strcmp(subcmd, "doctor") == 0) { status = "ready"; cap = "blood + qasida healthy."; }
    else if (strcmp(subcmd, "watch") == 0) { status = "watching"; cap = "watching the screen settle."; }
    else if (strcmp(subcmd, "steer") == 0) { status = "listening"; cap = "listening — steer any time."; }
    else if (strcmp(subcmd, "a11y") == 0) { status = "ready"; cap = "read the accessibility tree."; }
    else if (strcmp(subcmd, "pointer") == 0) { status = "ready"; cap = "captured the pointer."; }
    else if (strcmp(subcmd, "windows") == 0) { status = "ready"; cap = "updated the window list."; }
    else if (strcmp(subcmd, "trace") == 0) { status = "ready"; cap = "recent timings below."; }
    else if (strcmp(subcmd, "bench") == 0) { status = "ready"; cap = "warm worker vs spawn, below."; }
    if (strcmp(subcmd, "steer") == 0) {
        set_state_text(ctx, STATE_LISTENING, "listening", "listening — steer any time.");
        while (gtk_events_pending()) gtk_main_iteration();
    }

    char *prov = ctx->prov_combo ? gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(ctx->prov_combo)) : NULL;
    gboolean live = ctx->live_chk && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->live_chk));
    if (ctx->repl_alive) {
        char wire[128];
        snprintf(wire, sizeof(wire), "CMD\t%s", subcmd);
        if (send_repl_line(ctx, wire, status, cap, prov ? prov : "mock", live)) {
            if (prov) g_free(prov);
            return;
        }
    }
    if (prov) g_free(prov);

    if (strcmp(subcmd, "stop") == 0) {
        char *argv[] = { ctx->agent_bin, "run", "stop", NULL };
        run_agent_argv(ctx, argv, status, cap);
    } else if (strcmp(subcmd, "watch") == 0) {
        char *argv[] = { ctx->agent_bin, "watch", "4", "50", "2", NULL };
        run_agent_argv(ctx, argv, status, cap);
    } else if (strcmp(subcmd, "steer") == 0) {
        char *argv[] = { ctx->agent_bin, "steer-exec", "open | snap left | open downloads | stop", NULL };
        run_agent_argv(ctx, argv, status, cap);
    } else if (strcmp(subcmd, "a11y") == 0) {
        char *argv[] = { ctx->agent_bin, "a11y", "25", NULL };
        run_agent_argv(ctx, argv, status, cap);
    } else if (strcmp(subcmd, "bench") == 0) {
        char *argv[] = { ctx->agent_bin, "bench", "15", NULL };
        run_agent_argv(ctx, argv, status, cap);
    } else if (strcmp(subcmd, "trace") == 0) {
        char *argv[] = { ctx->agent_bin, "trace", "8", NULL };
        run_agent_argv(ctx, argv, status, cap);
    } else {
        char *argv[] = { ctx->agent_bin, (char *)subcmd, NULL };
        run_agent_argv(ctx, argv, status, cap);
    }
}

static gboolean on_header_press(GtkWidget *w, GdkEventButton *ev, gpointer data) {
    (void)w;
    (void)ev;
    toggle_notch((DiveNotchCtx *)data);
    return TRUE;
}

// Keyboard-first: alt+space expand/collapse (bind dive-hotkey to the
// same combo in your WM for a global toggle), enter sends from the
// entry, esc stops an active run or collapses, ctrl+q quits.
static gboolean on_key_press(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ev || !ctx) return FALSE;
    gboolean alt = (ev->state & GDK_MOD1_MASK) != 0;
    gboolean ctrl = (ev->state & GDK_CONTROL_MASK) != 0;
    gboolean shift = (ev->state & GDK_SHIFT_MASK) != 0;
    if (alt && shift && (ev->keyval == GDK_KEY_space || ev->keyval == GDK_KEY_KP_Space)) {
        toggle_voice(ctx);
        return TRUE;
    }
    if (alt && (ev->keyval == GDK_KEY_space || ev->keyval == GDK_KEY_KP_Space)) {
        toggle_notch(ctx);
        return TRUE;
    }
    if (ctrl && (ev->keyval == GDK_KEY_q || ev->keyval == GDK_KEY_Q)) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Escape) {
        if (ctx->voice_alive) {
            stop_voice(ctx);
        } else if (ctx->state == STATE_ACTING || ctx->state == STATE_THINKING ||
            ctx->state == STATE_LISTENING) {
            on_quick_cmd(NULL, (gpointer)"stop");
        } else if (ctx->tools_open) {
            toggle_tools(ctx);
        } else if (ctx->expanded) {
            set_expanded(ctx, FALSE);
        } else {
            gtk_main_quit();
        }
        return TRUE;
    }
    if ((ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) &&
        ctx->entry && !gtk_widget_has_focus(ctx->entry)) {
        if (!ctx->expanded) set_expanded(ctx, TRUE);
        gtk_widget_grab_focus(ctx->entry);
        return TRUE;
    }
    return FALSE;
}

static void on_more_clicked(GtkWidget *w, gpointer data) {
    (void)w;
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ctx) return;
    if (!ctx->expanded) set_expanded(ctx, TRUE);
    toggle_tools(ctx);
}

static void on_mic_clicked(GtkWidget *w, gpointer data) {
    (void)w;
    toggle_voice((DiveNotchCtx *)data);
}

static void on_onboard_offline(GtkWidget *w, gpointer data) {
    (void)w;
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ctx) return;
    if (ctx->prov_combo) gtk_combo_box_set_active(GTK_COMBO_BOX(ctx->prov_combo), 0);
    ctx->has_run = TRUE;
    if (ctx->empty_card) gtk_widget_hide(ctx->empty_card);
    set_state_text(ctx, STATE_READY, "ready", "offline mock ready. type a command.");
    if (ctx->entry) gtk_widget_grab_focus(ctx->entry);
}

static void on_onboard_provider(GtkWidget *w, gpointer data) {
    (void)w;
    DiveNotchCtx *ctx = (DiveNotchCtx *)data;
    if (!ctx) return;
    if (!ctx->tools_open) toggle_tools(ctx);
    if (ctx->prov_combo) gtk_widget_grab_focus(ctx->prov_combo);
}

static gboolean sigusr1_idle(gpointer data) {
    toggle_notch((DiveNotchCtx *)data);
    return FALSE;
}

static void handle_sigusr1(int sig) {
    (void)sig;
    if (g_ctx) g_idle_add(sigusr1_idle, g_ctx);
}
static gboolean sigusr2_idle(gpointer data) {
    toggle_voice((DiveNotchCtx *)data);
    return FALSE;
}
static void handle_sigusr2(int sig) {
    (void)sig;
    if (g_ctx) g_idle_add(sigusr2_idle, g_ctx);
}

int32_t dgtk_init(void) {
    int argc = 0;
    char **argv = NULL;
    return gtk_init_check(&argc, &argv) ? 1 : 0;
}

void dgtk_apply_css(const uint8_t *ptr, size_t len) {
    char *css = dup_slice(ptr, len);
    if (!css) return;
    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    GdkScreen *screen = gdk_screen_get_default();
    if (screen) {
        gtk_style_context_add_provider_for_screen(
            screen, GTK_STYLE_PROVIDER(prov), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
        );
    }
    g_object_unref(prov);
    free(css);
}

void dgtk_launch_notch(
    const uint8_t *agent_ptr, size_t agent_len,
    const uint8_t *init_out_ptr, size_t init_out_len,
    const uint8_t *init_goal_ptr, size_t init_goal_len,
    const uint8_t *init_caption_ptr, size_t init_caption_len,
    int32_t mode
) {
    DiveNotchCtx *ctx = (DiveNotchCtx *)calloc(1, sizeof(DiveNotchCtx));
    if (!ctx) return;
    ctx->agent_bin = dup_slice(agent_ptr, agent_len);
    ctx->collapsed_w = 500;
    ctx->expanded_w = 840;
    ctx->repl_in_fd = -1;
    ctx->repl_out_fp = NULL;
    ctx->repl_alive = FALSE;
    ctx->status_text = strdup(mode == 2 ? "acting" : "ready");
    ctx->state = (mode == 2) ? STATE_ACTING : STATE_READY;
    ctx->t = 0.7;
    ctx->expanded = (mode >= 1);
    ctx->reduced_motion = detect_reduced_motion();
    g_ctx = ctx;

    char *init_out = dup_slice(init_out_ptr, init_out_len);
    char *init_goal = dup_slice(init_goal_ptr, init_goal_len);
    char *init_caption = dup_slice(init_caption_ptr, init_caption_len);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "blood-qasida-dive notch");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_widget_set_app_paintable(win, TRUE);

    GdkScreen *screen = gtk_widget_get_screen(win);
    if (screen) {
        GdkVisual *visual = gdk_screen_get_rgba_visual(screen);
        if (visual) gtk_widget_set_visual(win, visual);
    }

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), ctx);
    g_signal_connect(win, "size-allocate", G_CALLBACK(on_win_size_alloc), ctx);

    GtkWidget *pill = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_name(pill, "dive-pill");
    gtk_container_add(GTK_CONTAINER(win), pill);

    // Top OpenAI Skydive / Muse aurora ribbon (3px glowing spectrum bar)
    GtkWidget *aura = gtk_drawing_area_new();
    gtk_widget_set_size_request(aura, -1, 4);
    g_signal_connect(aura, "draw", G_CALLBACK(on_draw_aura), ctx);
    gtk_box_pack_start(GTK_BOX(pill), aura, FALSE, FALSE, 0);

    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_name(inner, "dive-inner");
    gtk_box_pack_start(GTK_BOX(pill), inner, TRUE, TRUE, 0);

    // Header row matching BUADive notch-action.png:
    //   [Avatar] [Waveform] [Goal text]   [○ Status Pill] [■ Stop]
    GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_start(GTK_BOX(inner), hdr, FALSE, FALSE, 0);

    GtkWidget *avatar = gtk_drawing_area_new();
    gtk_widget_set_size_request(avatar, mode == 3 ? 40 : 36, mode == 3 ? 40 : 36);
    set_a11y(avatar, "dive avatar", "dive status avatar");
    g_signal_connect(avatar, "draw", G_CALLBACK(on_draw_avatar), ctx);
    gtk_box_pack_start(GTK_BOX(hdr), avatar, FALSE, FALSE, 0);

    GtkWidget *wave = gtk_drawing_area_new();
    gtk_widget_set_size_request(wave, 64, 28);
    set_a11y(wave, "activity waveform", "live activity waveform");
    g_signal_connect(wave, "draw", G_CALLBACK(on_draw_wave), ctx);
    gtk_box_pack_start(GTK_BOX(hdr), wave, FALSE, FALSE, 0);

    GtkWidget *goal_evt = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(goal_evt), FALSE);
    GtkWidget *goal_stack = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *kicker = gtk_label_new("● blood + qasida · local first");
    gtk_style_context_add_class(gtk_widget_get_style_context(kicker), "dive-kicker");
    gtk_label_set_xalign(GTK_LABEL(kicker), 0.0f);
    gtk_box_pack_start(GTK_BOX(goal_stack), kicker, FALSE, FALSE, 0);
    GtkWidget *goal_lbl = gtk_label_new((init_goal && init_goal[0]) ? init_goal : "ask dive, or steer mid-task.");
    gtk_style_context_add_class(gtk_widget_get_style_context(goal_lbl), "dive-goal");
    gtk_label_set_xalign(GTK_LABEL(goal_lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(goal_lbl), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(goal_stack), goal_lbl, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(goal_evt), goal_stack);
    gtk_widget_set_valign(goal_evt, GTK_ALIGN_CENTER);
    set_a11y(goal_evt, "toggle dive panel", "expand or collapse the dive panel (alt+space)");
    g_signal_connect(goal_evt, "button-press-event", G_CALLBACK(on_header_press), ctx);
    gtk_box_pack_start(GTK_BOX(hdr), goal_evt, TRUE, TRUE, 0);

    GtkWidget *pill_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(pill_area, 96, 32);
    set_a11y(pill_area, "status", "current dive state");
    g_signal_connect(pill_area, "draw", G_CALLBACK(on_draw_status_pill), ctx);
    gtk_box_pack_start(GTK_BOX(hdr), pill_area, FALSE, FALSE, 0);

    // Hero surface stays clean: tools hide behind ⋯.
    GtkWidget *more_btn = gtk_button_new_with_label("⋯");
    gtk_style_context_add_class(gtk_widget_get_style_context(more_btn), "dive-icon-btn");
    gtk_widget_set_size_request(more_btn, 36, 36);
    set_a11y(more_btn, "more tools", "show provider, safety toggles and quick tools");
    g_signal_connect(more_btn, "clicked", G_CALLBACK(on_more_clicked), ctx);
    gtk_box_pack_start(GTK_BOX(hdr), more_btn, FALSE, FALSE, 0);

    GtkWidget *stop_btn = gtk_button_new_with_label("■");
    gtk_style_context_add_class(gtk_widget_get_style_context(stop_btn), "dive-stop-circle");
    gtk_widget_set_size_request(stop_btn, 36, 36);
    set_a11y(stop_btn, "stop", "stop the current run (esc)");
    g_signal_connect(stop_btn, "clicked", G_CALLBACK(on_quick_cmd), (gpointer)"stop");
    gtk_box_pack_start(GTK_BOX(hdr), stop_btn, FALSE, FALSE, 0);

    // Big bold centered live action caption (signature BUADive notch-action.png look!)
    GtkWidget *caption = gtk_label_new((init_caption && init_caption[0]) ? init_caption : "ready.");
    gtk_style_context_add_class(gtk_widget_get_style_context(caption), "dive-caption");
    gtk_label_set_xalign(GTK_LABEL(caption), 0.5f);
    gtk_box_pack_start(GTK_BOX(inner), caption, FALSE, FALSE, 0);

    // Collapsible Muse/Skydive command drawer
    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_box_pack_start(GTK_BOX(inner), body, TRUE, TRUE, 0);

    // Hero: one input, one mic. Everything else is behind ⋯.
    GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(body), hero, FALSE, FALSE, 0);
    GtkWidget *entry = gtk_entry_new();
    gtk_widget_set_name(entry, "dive-entry");
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "ask dive — \"snap left\", \"open downloads\"  ·  enter to send");
    set_a11y(entry, "command input", "type a command and press enter to send");
    g_signal_connect(entry, "activate", G_CALLBACK(on_entry_activate), ctx);
    gtk_box_pack_start(GTK_BOX(hero), entry, TRUE, TRUE, 0);
    GtkWidget *mic_btn = gtk_button_new_with_label("🎙 mic");
    gtk_style_context_add_class(gtk_widget_get_style_context(mic_btn), "dive-mic");
    set_a11y(mic_btn, "voice steer", "start listening and steer by voice");
    g_signal_connect(mic_btn, "clicked", G_CALLBACK(on_mic_clicked), ctx);
    gtk_box_pack_start(GTK_BOX(hero), mic_btn, FALSE, FALSE, 0);

    // Empty state / onboarding: three short steps, one-tap offline start.
    GtkWidget *empty_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(empty_card), "dive-card");
    GtkWidget *empty_title = gtk_label_new("start in three steps.");
    gtk_style_context_add_class(gtk_widget_get_style_context(empty_title), "dive-card-title");
    gtk_label_set_xalign(GTK_LABEL(empty_title), 0.0f);
    gtk_box_pack_start(GTK_BOX(empty_card), empty_title, FALSE, FALSE, 0);
    const char *steps[] = {
        "1  connect a provider — or stay offline with mock.",
        "2  type a command, or tap mic and steer by voice.",
        "3  approve live actions. nothing risky runs alone."
    };
    for (int i = 0; i < 3; i++) {
        GtkWidget *step = gtk_label_new(steps[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(step), "dive-card-body");
        gtk_label_set_xalign(GTK_LABEL(step), 0.0f);
        gtk_box_pack_start(GTK_BOX(empty_card), step, FALSE, FALSE, 0);
    }
    GtkWidget *onboard_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *offline_btn = gtk_button_new_with_label("start offline · mock");
    gtk_style_context_add_class(gtk_widget_get_style_context(offline_btn), "dive-primary");
    set_a11y(offline_btn, "start offline with mock provider", "use the offline mock provider, no key needed");
    g_signal_connect(offline_btn, "clicked", G_CALLBACK(on_onboard_offline), ctx);
    gtk_box_pack_start(GTK_BOX(onboard_row), offline_btn, FALSE, FALSE, 0);
    GtkWidget *provider_btn = gtk_button_new_with_label("choose provider");
    gtk_style_context_add_class(gtk_widget_get_style_context(provider_btn), "dive-chip");
    set_a11y(provider_btn, "choose provider", "open provider and tool settings");
    g_signal_connect(provider_btn, "clicked", G_CALLBACK(on_onboard_provider), ctx);
    gtk_box_pack_start(GTK_BOX(onboard_row), provider_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(empty_card), onboard_row, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(body), empty_card, FALSE, FALSE, 0);

    // Tools drawer (hidden until ⋯): provider, safety toggles, quick chips.
    GtkWidget *tools_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_pack_start(GTK_BOX(body), tools_box, FALSE, FALSE, 0);
    GtkWidget *ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(tools_box), ctrl, FALSE, FALSE, 0);

    GtkWidget *prov_combo = gtk_combo_box_text_new();
    gtk_widget_set_name(prov_combo, "dive-prov");
    const char *provs[] = {
        "mock", "ollama", "lmstudio", "gemini", "openrouter", "nvidia",
        "groq", "cerebras", "sambanova", "fireworks", "perplexity",
        "deepseek", "together", "mistral", "xai", "openai", "custom",
        "opencode", "claude", "codex"
    };
    for (int i = 0; i < 20; i++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(prov_combo), provs[i]);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(prov_combo), 0);
    set_a11y(prov_combo, "provider", "choose the ai provider");
    gtk_box_pack_start(GTK_BOX(ctrl), prov_combo, FALSE, FALSE, 0);

    GtkWidget *live_chk = gtk_check_button_new_with_label("live");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(live_chk), TRUE); // live by default; consent gate still guards high-risk actions
    gtk_style_context_add_class(gtk_widget_get_style_context(live_chk), "dive-chk");
    gtk_box_pack_start(GTK_BOX(ctrl), live_chk, FALSE, FALSE, 0);

    GtkWidget *yes_chk = gtk_check_button_new_with_label("--yes");
    gtk_style_context_add_class(gtk_widget_get_style_context(yes_chk), "dive-chk");
    gtk_box_pack_start(GTK_BOX(ctrl), yes_chk, FALSE, FALSE, 0);

    GtkWidget *verify_chk = gtk_check_button_new_with_label("verify");
    gtk_style_context_add_class(gtk_widget_get_style_context(verify_chk), "dive-chk");
    gtk_box_pack_start(GTK_BOX(ctrl), verify_chk, FALSE, FALSE, 0);

    GtkWidget *chip_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(tools_box), chip_row, FALSE, FALSE, 0);
    const char *btns[] = { "watch", "steer", "a11y", "windows", "pointer", "doctor", "bench", "trace" };
    const char *cmds[] = { "watch", "steer", "a11y", "windows", "pointer", "doctor", "bench", "trace" };
    for (int i = 0; i < 8; i++) {
        GtkWidget *b = gtk_button_new_with_label(btns[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "dive-chip");
        set_a11y(b, btns[i], btns[i]);
        g_signal_connect(b, "clicked", G_CALLBACK(on_quick_cmd), (gpointer)cmds[i]);
        gtk_box_pack_start(GTK_BOX(chip_row), b, FALSE, FALSE, 0);
    }

    // Timeline as story cards: what happened, in order, not log text.
    GtkWidget *timeline = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(body), timeline, FALSE, FALSE, 0);
    const char *card_titles[] = { "route", "endorse", "exec", "watch" };
    const char *card_details[] = { "○ ready", "○ untrusted<t>", "○ safe-argv", "○ mit-shm" };
    GtkWidget *stage_lbls[4];
    for (int i = 0; i < 4; i++) {
        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_style_context_add_class(gtk_widget_get_style_context(card), "stage-card");
        GtkWidget *title = gtk_label_new(card_titles[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(title), "stage-title");
        gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
        gtk_box_pack_start(GTK_BOX(card), title, FALSE, FALSE, 0);
        stage_lbls[i] = gtk_label_new(card_details[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(stage_lbls[i]), "stage-idle");
        gtk_label_set_xalign(GTK_LABEL(stage_lbls[i]), 0.0f);
        gtk_box_pack_start(GTK_BOX(card), stage_lbls[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(timeline), card, TRUE, TRUE, 0);
        if (i < 3) {
            GtkWidget *arrow = gtk_label_new("›");
            gtk_style_context_add_class(gtk_widget_get_style_context(arrow), "stage-arrow");
            gtk_widget_set_valign(arrow, GTK_ALIGN_CENTER);
            gtk_box_pack_start(GTK_BOX(timeline), arrow, FALSE, FALSE, 0);
        }
    }
    GtkWidget *st_route = stage_lbls[0];
    GtkWidget *st_endorse = stage_lbls[1];
    GtkWidget *st_exec = stage_lbls[2];
    GtkWidget *st_watch = stage_lbls[3];

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_widget_set_size_request(scroll, -1, 96);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(body), scroll, TRUE, TRUE, 0);

    GtkWidget *tv = gtk_text_view_new();
    gtk_widget_set_name(tv, "dive-output");
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 10);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(tv), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(tv), 8);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(tv), 8);
    gtk_container_add(GTK_CONTAINER(scroll), tv);

    GtkWidget *meta = gtk_label_new("starting · 20 providers · warm mit-shm · untrusted<t> · alt+space · esc stops");
    gtk_style_context_add_class(gtk_widget_get_style_context(meta), "dive-meta");
    gtk_label_set_xalign(GTK_LABEL(meta), 0.0f);
    gtk_box_pack_start(GTK_BOX(body), meta, FALSE, FALSE, 0);

    ctx->win = win;
    ctx->pill = pill;
    ctx->aura_area = aura;
    ctx->avatar_area = avatar;
    ctx->wave_area = wave;
    ctx->goal_lbl = goal_lbl;
    ctx->caption_lbl = caption;
    ctx->pill_area = pill_area;
    ctx->body = body;
    ctx->entry = entry;
    ctx->output = tv;
    ctx->live_chk = live_chk;
    ctx->yes_chk = yes_chk;
    ctx->verify_chk = verify_chk;
    ctx->prov_combo = prov_combo;
    ctx->meta_lbl = meta;
    ctx->stage_route = st_route;
    ctx->stage_endorse = st_endorse;
    ctx->stage_exec = st_exec;
    ctx->stage_watch = st_watch;
    ctx->hdr_box = hdr;
    ctx->tools_box = tools_box;
    ctx->empty_card = empty_card;
    ctx->more_btn = more_btn;
    ctx->mic_btn = mic_btn;
    ctx->mode = mode;

    if (mode != 3 && start_repl_worker(ctx)) {
        gtk_label_set_text(GTK_LABEL(ctx->meta_lbl), "warm session · 20 providers · warm mit-shm · untrusted<t> · alt+space · esc stops");
    } else if (mode != 3) {
        gtk_label_set_text(GTK_LABEL(ctx->meta_lbl), "spawn fallback · 20 providers · untrusted<t> enforced · alt+space · esc stops");
    }

    if (init_out && init_out[0]) set_output_text(ctx, init_out);
    free(init_out);
    free(init_goal);
    free(init_caption);

    gtk_widget_show_all(win);
    // hero first; ⋯ reveals tools (DIVE_UI_TOOLS=1 opens them at launch)
    const char *tools_env = getenv("DIVE_UI_TOOLS");
    ctx->tools_open = (tools_env && tools_env[0] && strcmp(tools_env, "0") != 0);
    if (!ctx->tools_open) gtk_widget_hide(tools_box);
    if (mode == 3) {
        // mini orb pill
        gtk_widget_hide(body);
        gtk_widget_hide(caption);
        gtk_widget_hide(stop_btn);
        gtk_widget_hide(more_btn);
        gtk_widget_hide(pill_area);
        gtk_widget_hide(kicker);
        gtk_widget_set_size_request(pill, 196, -1);
        position_top_center(win, 196);
    } else if (mode == 2) {
        // compact acting island
        gtk_widget_hide(body);
        gtk_widget_set_size_request(pill, 560, -1);
        position_top_center(win, 560);
    } else if (mode == 1) {
        gtk_widget_set_size_request(pill, ctx->expanded_w, -1);
        position_top_center(win, ctx->expanded_w);
        // no initial focus grab: gtk placeholder only shows unfocused;
        // alt+space / enter focuses the entry when the user invokes it.
    } else {
        gtk_widget_hide(body);
        gtk_widget_hide(caption);
        gtk_widget_set_size_request(pill, ctx->collapsed_w, -1);
        position_top_center(win, ctx->collapsed_w);
    }

    ctx->anim_id = g_timeout_add(50, on_anim_tick, ctx);
    signal(SIGUSR1, handle_sigusr1);
    signal(SIGUSR2, handle_sigusr2);
    gtk_main();

    stop_voice(ctx);
    stop_repl_worker(ctx);
    if (ctx->anim_id) g_source_remove(ctx->anim_id);
    if (ctx->spring_id) g_source_remove(ctx->spring_id);
    free(ctx->status_text);
    free(ctx->agent_bin);
    free(ctx);
    g_ctx = NULL;
}

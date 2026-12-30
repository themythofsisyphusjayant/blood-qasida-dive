#include <atspi/atspi.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int count;
    int max_items;
    const char *click_target;
    int clicked;
    int cx;
    int cy;
} WalkCtx;

static gboolean is_interesting_role(AtspiRole role) {
    switch (role) {
        case ATSPI_ROLE_PUSH_BUTTON:
        case ATSPI_ROLE_TOGGLE_BUTTON:
        case ATSPI_ROLE_CHECK_BOX:
        case ATSPI_ROLE_RADIO_BUTTON:
        case ATSPI_ROLE_MENU_ITEM:
        case ATSPI_ROLE_TEXT:
        case ATSPI_ROLE_ENTRY:
        case ATSPI_ROLE_PASSWORD_TEXT:
        case ATSPI_ROLE_LINK:
        case ATSPI_ROLE_COMBO_BOX:
        case ATSPI_ROLE_LIST_ITEM:
        case ATSPI_ROLE_PAGE_TAB:
        case ATSPI_ROLE_ICON:
        case ATSPI_ROLE_TOOL_BAR:
        case ATSPI_ROLE_FRAME:
        case ATSPI_ROLE_WINDOW:
            return TRUE;
        default:
            return FALSE;
    }
}

static gboolean ci_contains(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return FALSE;
    gchar *lh = g_ascii_strdown(hay, -1);
    gchar *ln = g_ascii_strdown(needle, -1);
    gboolean found = (strstr(lh, ln) != NULL);
    g_free(lh);
    g_free(ln);
    return found;
}

static void walk_node(AtspiAccessible *node, int depth, WalkCtx *ctx) {
    if (!node || depth > 8 || ctx->count >= ctx->max_items || ctx->clicked) return;

    GError *err = NULL;
    AtspiRole role = atspi_accessible_get_role(node, &err);
    if (err) { g_clear_error(&err); return; }

    gchar *name = atspi_accessible_get_name(node, &err);
    if (err) { g_clear_error(&err); g_free(name); return; }

    gchar *role_name = atspi_accessible_get_role_name(node, &err);
    if (err) { g_clear_error(&err); }

    int x = 0, y = 0, w = 0, h = 0;
    AtspiComponent *comp = atspi_accessible_get_component_iface(node);
    if (comp) {
        AtspiRect *r = atspi_component_get_extents(comp, ATSPI_COORD_TYPE_SCREEN, &err);
        if (!err && r) {
            x = r->x; y = r->y; w = r->width; h = r->height;
            g_free(r);
        } else {
            g_clear_error(&err);
        }
        g_object_unref(comp);
    }

    if (is_interesting_role(role) && name && name[0] && w > 0 && h > 0) {
        if (ctx->click_target) {
            if (ci_contains(name, ctx->click_target)) {
                AtspiAction *act = atspi_accessible_get_action_iface(node);
                if (act) {
                    gboolean ok = atspi_action_do_action(act, 0, &err);
                    g_clear_error(&err);
                    g_object_unref(act);
                    if (ok) {
                        ctx->clicked = 1;
                        ctx->cx = x + w / 2;
                        ctx->cy = y + h / 2;
                        printf("A11Y_CLICKED role=\"%s\" name=\"%s\" center=%d,%d\n",
                               role_name ? role_name : "unknown", name, ctx->cx, ctx->cy);
                        g_free(name);
                        g_free(role_name);
                        return;
                    }
                }
                ctx->cx = x + w / 2;
                ctx->cy = y + h / 2;
                printf("A11Y_TARGET role=\"%s\" name=\"%s\" center=%d,%d\n",
                       role_name ? role_name : "unknown", name, ctx->cx, ctx->cy);
                ctx->clicked = 1;
                g_free(name);
                g_free(role_name);
                return;
            }
        } else {
            ctx->count++;
            /* Strip newlines/tabs so Blood parser stays line-oriented */
            for (gchar *p = name; *p; p++) {
                if (*p == '\n' || *p == '\r' || *p == '\t') *p = ' ';
            }
            printf("e%d\trole=%s\tname=\"%s\"\trect=%d,%d,%d,%d\n",
                   ctx->count, role_name ? role_name : "unknown", name, x, y, w, h);
        }
    }

    g_free(name);
    g_free(role_name);

    gint n_children = atspi_accessible_get_child_count(node, &err);
    if (err || n_children <= 0) { g_clear_error(&err); return; }
    if (n_children > 48) n_children = 48;

    for (gint i = 0; i < n_children && ctx->count < ctx->max_items && !ctx->clicked; i++) {
        AtspiAccessible *child = atspi_accessible_get_child_at_index(node, i, &err);
        if (err) { g_clear_error(&err); continue; }
        if (child) {
            walk_node(child, depth + 1, ctx);
            g_object_unref(child);
        }
    }
}

int main(int argc, char **argv) {
    WalkCtx ctx = { 0, 40, NULL, 0, 0, 0 };

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--limit") == 0 && i + 1 < argc) {
            int n = atoi(argv[++i]);
            if (n > 0 && n <= 200) ctx.max_items = n;
        } else if (strcmp(argv[i], "--click") == 0 && i + 1 < argc) {
            ctx.click_target = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("dive_a11y — AT-SPI2 semantic UI element tree & action invoker\n");
            printf("Usage: dive_a11y [--limit N] | dive_a11y --click <name_substr>\n");
            return 0;
        }
    }

    int init_rc = atspi_init();
    if (init_rc != 0 && init_rc != 1) {
        printf("A11Y_UNAVAILABLE (atspi_init=%d; falling back to wmctrl window tree)\n", init_rc);
        return 0;
    }

    AtspiAccessible *desktop = atspi_get_desktop(0);
    if (!desktop) {
        printf("A11Y_UNAVAILABLE (no AT-SPI2 desktop bus; falling back to wmctrl window tree)\n");
        return 0;
    }

    GError *err = NULL;
    gint n_apps = atspi_accessible_get_child_count(desktop, &err);
    if (err || n_apps <= 0) {
        g_clear_error(&err);
        g_object_unref(desktop);
        printf("A11Y_EMPTY (0 accessible apps registered on current session)\n");
        return 0;
    }

    for (gint i = 0; i < n_apps && ctx.count < ctx.max_items && !ctx.clicked; i++) {
        AtspiAccessible *app = atspi_accessible_get_child_at_index(desktop, i, &err);
        if (err) { g_clear_error(&err); continue; }
        if (app) {
            walk_node(app, 0, &ctx);
            g_object_unref(app);
        }
    }
    g_object_unref(desktop);

    if (ctx.click_target && !ctx.clicked) {
        printf("A11Y_NOT_FOUND target=\"%s\"\n", ctx.click_target);
        return 1;
    }
    if (!ctx.click_target && ctx.count == 0) {
        printf("A11Y_EMPTY (no labeled interactive controls exposed)\n");
    }
    return 0;
}

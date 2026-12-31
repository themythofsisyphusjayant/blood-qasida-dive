#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>

#define OUT_W 96
#define OUT_H 54

typedef struct {
    Display *dpy;
    Window root;
    int w;
    int h;
    int use_shm;
    XShmSegmentInfo shminfo;
    XImage *shm_img;
} GrabCtx;

static int g_x_err = 0;
static int catch_x_err(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    g_x_err = 1;
    return 0;
}

static uint64_t now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000ULL);
}

static unsigned long get_active_window_xid(Display *dpy, Window root) {
    Atom prop = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", True);
    if (prop == None) return 0;
    Atom actual_type;
    int actual_format = 0;
    unsigned long nitems = 0, bytes_after = 0;
    unsigned char *data = NULL;
    if (XGetWindowProperty(dpy, root, prop, 0, 1, False, AnyPropertyType,
                           &actual_type, &actual_format, &nitems, &bytes_after,
                           &data) == Success && data != NULL) {
        unsigned long wid = 0;
        if (nitems >= 1 && actual_format == 32) {
            wid = *(unsigned long *)data;
        }
        XFree(data);
        return wid;
    }
    return 0;
}

static void init_shm(GrabCtx *ctx) {
    ctx->use_shm = 0;
    ctx->shm_img = NULL;
    if (!XShmQueryExtension(ctx->dpy)) return;
    int scr = DefaultScreen(ctx->dpy);
    XImage *img = XShmCreateImage(
        ctx->dpy, DefaultVisual(ctx->dpy, scr),
        (unsigned int)DefaultDepth(ctx->dpy, scr),
        ZPixmap, NULL, &ctx->shminfo,
        (unsigned int)ctx->w, (unsigned int)ctx->h
    );
    if (!img) return;
    ctx->shminfo.shmid = shmget(IPC_PRIVATE, (size_t)img->bytes_per_line * (size_t)img->height, IPC_CREAT | 0600);
    if (ctx->shminfo.shmid < 0) {
        XDestroyImage(img);
        return;
    }
    ctx->shminfo.shmaddr = img->data = (char *)shmat(ctx->shminfo.shmid, NULL, 0);
    if (ctx->shminfo.shmaddr == (char *)-1) {
        shmctl(ctx->shminfo.shmid, IPC_RMID, NULL);
        XDestroyImage(img);
        return;
    }
    ctx->shminfo.readOnly = False;
    g_x_err = 0;
    int (*old_handler)(Display *, XErrorEvent *) = XSetErrorHandler(catch_x_err);
    Status ok = XShmAttach(ctx->dpy, &ctx->shminfo);
    XSync(ctx->dpy, False);
    XSetErrorHandler(old_handler);
    if (!ok || g_x_err) {
        shmdt(ctx->shminfo.shmaddr);
        shmctl(ctx->shminfo.shmid, IPC_RMID, NULL);
        XDestroyImage(img);
        return;
    }
    ctx->shm_img = img;
    ctx->use_shm = 1;
}

static void free_shm(GrabCtx *ctx) {
    if (ctx->use_shm && ctx->shm_img) {
        XShmDetach(ctx->dpy, &ctx->shminfo);
        XDestroyImage(ctx->shm_img);
        shmdt(ctx->shminfo.shmaddr);
        shmctl(ctx->shminfo.shmid, IPC_RMID, NULL);
        ctx->shm_img = NULL;
        ctx->use_shm = 0;
    }
}

static int grab_frame_p5(GrabCtx *ctx, uint8_t *out_gray, uint64_t *grab_us_out, unsigned long *win_out) {
    uint64_t t0 = now_us();
    XImage *img = NULL;
    int owned = 0;
    if (ctx->use_shm && ctx->shm_img) {
        if (XShmGetImage(ctx->dpy, ctx->root, ctx->shm_img, 0, 0, AllPlanes)) {
            img = ctx->shm_img;
        }
    }
    if (!img) {
        img = XGetImage(ctx->dpy, ctx->root, 0, 0, (unsigned int)ctx->w, (unsigned int)ctx->h, AllPlanes, ZPixmap);
        owned = 1;
    }
    if (!img) return -1;

    uint64_t rmask = img->red_mask ? img->red_mask : 0xFF0000UL;
    uint64_t gmask = img->green_mask ? img->green_mask : 0x00FF00UL;
    uint64_t bmask = img->blue_mask ? img->blue_mask : 0x0000FFUL;
    int rshift = 0, gshift = 0, bshift = 0;
    while (rshift < 32 && ((rmask >> rshift) & 1UL) == 0) rshift++;
    while (gshift < 32 && ((gmask >> gshift) & 1UL) == 0) gshift++;
    while (bshift < 32 && ((bmask >> bshift) & 1UL) == 0) bshift++;
    uint64_t rmax = rmask >> rshift;
    uint64_t gmax = gmask >> gshift;
    uint64_t bmax = bmask >> bshift;
    if (rmax == 0) rmax = 255;
    if (gmax == 0) gmax = 255;
    if (bmax == 0) bmax = 255;

    int bpp = img->bits_per_pixel;
    int w = ctx->w, h = ctx->h;
    for (int oy = 0; oy < OUT_H; oy++) {
        int y0 = (oy * h) / OUT_H;
        int y1 = ((oy + 1) * h) / OUT_H;
        if (y1 <= y0) y1 = y0 + 1;
        for (int ox = 0; ox < OUT_W; ox++) {
            int x0 = (ox * w) / OUT_W;
            int x1 = ((ox + 1) * w) / OUT_W;
            if (x1 <= x0) x1 = x0 + 1;
            uint32_t acc = 0;
            uint32_t cnt = 0;
            int sy_step = (y1 - y0) > 4 ? (y1 - y0) / 4 : 1;
            int sx_step = (x1 - x0) > 4 ? (x1 - x0) / 4 : 1;
            for (int y = y0; y < y1; y += sy_step) {
                const uint8_t *row = (const uint8_t *)img->data + y * img->bytes_per_line;
                for (int x = x0; x < x1; x += sx_step) {
                    unsigned long px = 0;
                    if (bpp == 32) {
                        px = *(const uint32_t *)(row + x * 4);
                    } else if (bpp == 24) {
                        const uint8_t *p = row + x * 3;
                        px = (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16);
                    } else {
                        px = XGetPixel(img, x, y);
                    }
                    uint32_t r = (uint32_t)(((px & rmask) >> rshift) * 255UL / rmax);
                    uint32_t g = (uint32_t)(((px & gmask) >> gshift) * 255UL / gmax);
                    uint32_t b = (uint32_t)(((px & bmask) >> bshift) * 255UL / bmax);
                    acc += (77U * r + 150U * g + 29U * b) >> 8;
                    cnt++;
                }
            }
            out_gray[oy * OUT_W + ox] = cnt ? (uint8_t)(acc / cnt) : 0;
        }
    }

    if (owned) XDestroyImage(img);
    if (win_out) *win_out = get_active_window_xid(ctx->dpy, ctx->root);
    if (grab_us_out) *grab_us_out = now_us() - t0;
    return 0;
}

static int write_p5(const char *path, const uint8_t *buf) {
    FILE *fp = (strcmp(path, "-") == 0) ? stdout : fopen(path, "wb");
    if (!fp) return -1;
    fprintf(fp, "P5\n%d %d\n255\n", OUT_W, OUT_H);
    size_t wrote = fwrite(buf, 1, OUT_W * OUT_H, fp);
    if (fp != stdout) fclose(fp);
    return (wrote == OUT_W * OUT_H) ? 0 : -1;
}

static int run_serve_loop(GrabCtx *ctx) {
    uint8_t gray[OUT_W * OUT_H];
    char line[1024];
    int empty_streak = 0;
    while (fgets(line, sizeof(line), stdin) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0) {
            if (++empty_streak >= 4) break;
            continue;
        }
        empty_streak = 0;
        if (strcmp(line, "QUIT") == 0) {
            printf("BYE\n");
            fflush(stdout);
            return 0;
        }
        if (strcmp(line, "PING") == 0) {
            printf("PONG\n");
            fflush(stdout);
            continue;
        }
        if (strncmp(line, "GRAB\t", 5) == 0) {
            const char *path = line + 5;
            if (!path[0]) path = "/tmp/dive_frame.pgm";
            uint64_t dt = 0;
            unsigned long wid = 0;
            if (grab_frame_p5(ctx, gray, &dt, &wid) != 0) {
                printf("ERR\tcapture_failed\n");
                fflush(stdout);
                continue;
            }
            if (write_p5(path, gray) != 0) {
                printf("ERR\twrite_failed\n");
                fflush(stdout);
                continue;
            }
            printf("GRAB_OK\tmode=%s\tpath=%s\twin=%lu\tgrab_us=%llu\n",
                   ctx->use_shm ? "xshm" : "xgetimage",
                   path, wid, (unsigned long long)dt);
            fflush(stdout);
            continue;
        }
        printf("ERR\tunknown_op\n");
        fflush(stdout);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *out_path = NULL;
    int meta = 0;
    int bench_n = 0;
    int serve = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--meta") == 0) {
            meta = 1;
        } else if (strcmp(argv[i], "--serve") == 0) {
            serve = 1;
        } else if (strcmp(argv[i], "--bench") == 0 && i + 1 < argc) {
            bench_n = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("dive_grab — Zero-disk MIT-SHM X11 root capture -> 96x54 P5 PGM\n");
            printf("Usage: dive_grab [--meta] <out.pgm|-> | dive_grab --serve | dive_grab --bench <N>\n");
            return 0;
        } else {
            out_path = argv[i];
        }
    }

    GrabCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.dpy = XOpenDisplay(NULL);
    if (!ctx.dpy) {
        fprintf(stderr, "dive_grab: cannot open DISPLAY\n");
        return 1;
    }
    ctx.root = RootWindow(ctx.dpy, DefaultScreen(ctx.dpy));
    XWindowAttributes attrs;
    if (!XGetWindowAttributes(ctx.dpy, ctx.root, &attrs)) {
        XCloseDisplay(ctx.dpy);
        fprintf(stderr, "dive_grab: XGetWindowAttributes failed\n");
        return 1;
    }
    ctx.w = attrs.width;
    ctx.h = attrs.height;
    init_shm(&ctx);

    if (serve) {
        int rc = run_serve_loop(&ctx);
        free_shm(&ctx);
        XCloseDisplay(ctx.dpy);
        return rc;
    }

    uint8_t gray[OUT_W * OUT_H];
    if (bench_n > 0) {
        uint64_t total_us = 0;
        uint64_t dt = 0;
        unsigned long wid = 0;
        for (int i = 0; i < bench_n; i++) {
            if (grab_frame_p5(&ctx, gray, &dt, &wid) != 0) {
                free_shm(&ctx);
                XCloseDisplay(ctx.dpy);
                return 1;
            }
            total_us += dt;
        }
        printf("GRAB_BENCH mode=%s iters=%d res=%dx%d out=%dx%d avg_us=%llu total_us=%llu\n",
               ctx.use_shm ? "xshm" : "xgetimage",
               bench_n, ctx.w, ctx.h, OUT_W, OUT_H,
               (unsigned long long)(total_us / (uint64_t)bench_n),
               (unsigned long long)total_us);
        free_shm(&ctx);
        XCloseDisplay(ctx.dpy);
        return 0;
    }

    if (!out_path) out_path = "/tmp/dive_frame.pgm";
    uint64_t dt = 0;
    unsigned long wid = 0;
    if (grab_frame_p5(&ctx, gray, &dt, &wid) != 0) {
        free_shm(&ctx);
        XCloseDisplay(ctx.dpy);
        fprintf(stderr, "dive_grab: capture failed\n");
        return 1;
    }
    if (write_p5(out_path, gray) != 0) {
        free_shm(&ctx);
        XCloseDisplay(ctx.dpy);
        fprintf(stderr, "dive_grab: failed to write %s\n", out_path);
        return 1;
    }
    if (meta && strcmp(out_path, "-") != 0) {
        printf("GRAB_OK mode=%s path=%s size=%dx%d src=%dx%d win=%lu grab_us=%llu\n",
               ctx.use_shm ? "xshm" : "xgetimage",
               out_path, OUT_W, OUT_H, ctx.w, ctx.h, wid,
               (unsigned long long)dt);
    }
    free_shm(&ctx);
    XCloseDisplay(ctx.dpy);
    return 0;
}

/*
 * Copyright (C) 2026 Murilo Freire
 *
 * This file is part of Kommando firmware (GPL-3.0-or-later).
 *
 * ui_fonts.c — generates main/ui/fonts/*.c on the PC.
 *
 *   ui_fonts <Inter_500Medium.ttf> <output dir>
 *
 * Text comes from Inter through LVGL's TTF reader. The icons are Tabler
 * outlines (24x24, 2 px round strokes) drawn here straight from their SVG paths.
 * To add an icon: add a row to ICONS, a UI_ICON_* in main/ui/ui_theme.h, a row
 * in ICON_TABLE in main/commands.c, and the option in the blueprint.
 */
#include "lvgl.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ICON_PX    22
#define ICON_BASE  0xE000

static const struct { const char *name, *path; } ICONS[] = {
    { "bulb",    "M3 12h1m8 -9v1m8 8h1m-15.4 -6.4l.7 .7m12.1 -.7l-.7 .7 M9 16a5 5 0 1 1 6 0a3.5 3.5 0 0 0 -1 3a2 2 0 0 1 -4 0a3.5 3.5 0 0 0 -1 -3 M9.7 17l4.6 0" },
    { "lamp",    "M9 20h6 M12 20v-8 M5 12h14l-4 -8h-6l-4 8" },
    { "strip",   "M5 8h14a2 2 0 0 1 2 2v4a2 2 0 0 1 -2 2h-14a2 2 0 0 1 -2 -2v-4a2 2 0 0 1 2 -2 M8 12v.01 M12 12v.01 M16 12v.01" },   /* own drawing */
    { "kitchen", "M19 3v12h-5c-.023 -3.681 .184 -7.406 5 -12m0 12v6h-1v-3m-10 -14v17m-3 -17v3a3 3 0 1 0 6 0v-3" },
    { "sofa",    "M4 11a2 2 0 0 1 2 2v1h12v-1a2 2 0 1 1 4 0v5a1 1 0 0 1 -1 1h-18a1 1 0 0 1 -1 -1v-5a2 2 0 0 1 2 -2 M4 11v-3a3 3 0 0 1 3 -3h10a3 3 0 0 1 3 3v3 M12 5v9" },
    { "bed",     "M5 9a2 2 0 1 0 4 0a2 2 0 1 0 -4 0 M22 17v-3h-20 M2 8v9 M12 14h10v-2a3 3 0 0 0 -3 -3h-7v5" },
    { "door",    "M14 12v.01 M3 21h18 M6 21v-16a2 2 0 0 1 2 -2h8a2 2 0 0 1 2 2v16" },
    { "tv",      "M3 9a2 2 0 0 1 2 -2h14a2 2 0 0 1 2 2v9a2 2 0 0 1 -2 2h-14a2 2 0 0 1 -2 -2l0 -9 M16 3l-4 4l-4 -4" },
    { "fan",     "M9 13a3 3 0 1 0 6 0a3 3 0 1 0 -6 0 M14.167 10.5c.722 -1.538 1.156 -3.043 1.303 -4.514c.22 -1.63 -.762 -2.986 -3.47 -2.986s-3.69 1.357 -3.47 2.986c.147 1.471 .581 2.976 1.303 4.514 M13.169 16.751c.97 1.395 2.057 2.523 3.257 3.386c1.3 1 2.967 .833 4.321 -1.512c1.354 -2.345 .67 -3.874 -.85 -4.498c-1.348 -.608 -2.868 -.985 -4.562 -1.128 M8.664 13c-1.693 .143 -3.213 .52 -4.56 1.128c-1.522 .623 -2.206 2.153 -.852 4.498s3.02 2.517 4.321 1.512c1.2 -.863 2.287 -1.991 3.258 -3.386" },
    { "plug",    "M9.785 6l8.215 8.215l-2.054 2.054a5.81 5.81 0 1 1 -8.215 -8.215l2.054 -2.054 M4 20l3.5 -3.5 M15 4l-3.5 3.5 M20 9l-3.5 3.5" },
    { "sun",     "M8 12a4 4 0 1 0 8 0a4 4 0 1 0 -8 0 M3 12h1m8 -9v1m8 8h1m-9 8v1m-6.4 -15.4l.7 .7m12.1 -.7l-.7 .7m0 11.4l.7 .7m-12.1 -.7l-.7 .7" },
    { "wifi",    "M12 18l.01 0 M9.172 15.172a4 4 0 0 1 5.656 0 M6.343 12.343a8 8 0 0 1 11.314 0 M3.515 9.515c4.686 -4.687 12.284 -4.687 17 0" },
    { "home",    "M5 12l-2 0l9 -9l9 9l-2 0 M5 12v7a2 2 0 0 0 2 2h10a2 2 0 0 0 2 -2v-7 M9 21v-6a2 2 0 0 1 2 -2h2a2 2 0 0 1 2 2v6" },
    { "power",   "M7 6a7.75 7.75 0 1 0 10 0 M12 4l0 8" },
    { "bell",    "M10 5a2 2 0 1 1 4 0a7 7 0 0 1 4 6v3a4 4 0 0 0 2 3h-16a4 4 0 0 0 2 -3v-3a7 7 0 0 1 4 -6 M9 17v1a3 3 0 0 0 6 0v-1" },
    { "up",      "M6 15l6 -6l6 6" },
    { "down",    "M6 9l6 6l6 -6" },
    { "ok",      "M5 12l5 5l10 -10" },
    { "close",   "M18 6l-12 12 M6 6l12 12" },
    { "audio",   "M15 8a5 5 0 0 1 0 8 M17.7 5a9 9 0 0 1 0 14 M6 15h-2a1 1 0 0 1 -1 -1v-4a1 1 0 0 1 1 -1h2l3.5 -4.5a.8 .8 0 0 1 1.5 .5v14a.8 .8 0 0 1 -1.5 .5l-3.5 -4.5" },
};
#define ICON_COUNT ((int)(sizeof(ICONS) / sizeof(ICONS[0])))

/* ---------- SVG path -> line segments ---------- */

static struct { double x0, y0, x1, y1; } s_seg[4096];
static int s_segs;

static void seg(double x0, double y0, double x1, double y1)
{
    if (s_segs == 4096) { fprintf(stderr, "path too long\n"); exit(1); }
    s_seg[s_segs].x0 = x0; s_seg[s_segs].y0 = y0;
    s_seg[s_segs].x1 = x1; s_seg[s_segs].y1 = y1;
    s_segs++;
}

static void curve(double x0, double y0, double x1, double y1,
                  double x2, double y2, double x3, double y3)
{
    double px = x0, py = y0;
    for (int i = 1; i <= 24; i++) {
        double t = i / 24.0, u = 1 - t;
        double x = u*u*u*x0 + 3*u*u*t*x1 + 3*u*t*t*x2 + t*t*t*x3;
        double y = u*u*u*y0 + 3*u*u*t*y1 + 3*u*t*t*y2 + t*t*t*y3;
        seg(px, py, x, y);
        px = x; py = y;
    }
}

/* Circular arcs only (rx == ry), which is all Tabler uses */
static void arc(double x0, double y0, double r, int large, int sweep, double x1, double y1)
{
    double dx = x1 - x0, dy = y1 - y0, d = hypot(dx, dy);
    if (d == 0) return;
    if (r < d / 2) r = d / 2;
    double h = sqrt(r * r - d * d / 4);
    if (large == sweep) h = -h;
    double cx = (x0 + x1) / 2 - h * dy / d, cy = (y0 + y1) / 2 + h * dx / d;
    double a0 = atan2(y0 - cy, x0 - cx), a1 = atan2(y1 - cy, x1 - cx);
    const double turn = 2 * 3.14159265358979323846;
    if (sweep && a1 < a0) a1 += turn;
    if (!sweep && a1 > a0) a1 -= turn;
    double px = x0, py = y0;
    for (int i = 1; i <= 32; i++) {
        double a = a0 + (a1 - a0) * i / 32;
        double x = cx + r * cos(a), y = cy + r * sin(a);
        seg(px, py, x, y);
        px = x; py = y;
    }
}

static double num(const char **p)
{
    while (**p == ' ' || **p == ',') (*p)++;
    char *end;
    double v = strtod(*p, &end);
    if (end == *p) { fprintf(stderr, "bad number at '%s'\n", *p); exit(1); }
    *p = end;
    return v;
}

static void trace(const char *p)
{
    double x = 0, y = 0, cx = 0, cy = 0;   /* pen, last curve handle */
    char cmd = 0;
    s_segs = 0;
    for (;;) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) return;
        if (strchr("Mmlhvacs", *p)) cmd = *p++;
        else if (cmd == 'M' || cmd == 'm') { fprintf(stderr, "implicit line\n"); exit(1); }
        double nx = x, ny = y;
        switch (cmd) {
        case 'M': nx = num(&p); ny = num(&p); break;
        case 'm': nx += num(&p); ny += num(&p); break;
        case 'l': nx += num(&p); ny += num(&p); seg(x, y, nx, ny); break;
        case 'h': nx += num(&p); seg(x, y, nx, ny); break;
        case 'v': ny += num(&p); seg(x, y, nx, ny); break;
        case 'a': {
            double r = num(&p); num(&p); num(&p);
            int large = (int)num(&p), sweep = (int)num(&p);
            nx += num(&p); ny += num(&p);
            arc(x, y, r, large, sweep, nx, ny);
            break;
        }
        case 'c': case 's': {
            double ax = 2 * x - cx, ay = 2 * y - cy;   /* s mirrors the last handle */
            if (cmd == 'c') { ax = x + num(&p); ay = y + num(&p); }
            double bx = x + num(&p), by = y + num(&p);
            nx += num(&p); ny += num(&p);
            curve(x, y, ax, ay, bx, by, nx, ny);
            cx = bx; cy = by;
            break;
        }
        default: fprintf(stderr, "command '%c'\n", *p); exit(1);
        }
        if (cmd != 'c' && cmd != 's') { cx = nx; cy = ny; }
        x = nx; y = ny;
    }
}

/* Coverage of a round 2-unit stroke, from the distance to the nearest segment */
static int stroke_at(int px, int py)
{
    const double k = ICON_PX / 24.0;
    double x = px + 0.5, y = py + 0.5, best = 1e9;
    for (int i = 0; i < s_segs; i++) {
        double x0 = s_seg[i].x0 * k, y0 = s_seg[i].y0 * k;
        double dx = s_seg[i].x1 * k - x0, dy = s_seg[i].y1 * k - y0;
        double len = dx * dx + dy * dy;
        double t = len > 0 ? ((x - x0) * dx + (y - y0) * dy) / len : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        double d = hypot(x - x0 - t * dx, y - y0 - t * dy);
        if (d < best) best = d;
    }
    double c = k + 0.5 - best;
    return (int)(255 * (c < 0 ? 0 : c > 1 ? 1 : c) + 0.5);
}

/* ---------- LVGL font file writer (4 bits per pixel, uncompressed) ---------- */

typedef struct { int adv, w, h, x, y, index; } glyph_t;
static glyph_t s_glyph[512];
static int     s_glyphs, s_nibbles;
static FILE   *s_out;

static void open_font(const char *dir, const char *name, const char *source)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.c", dir, name);
    s_out = fopen(path, "wb");
    if (!s_out) { perror(path); exit(1); }
    s_glyphs = s_nibbles = 0;
    fprintf(s_out, "/* Generated by tools/ui_fonts. %s */\n"
                   "#include \"lvgl.h\"\n\n"
                   "static const uint8_t glyph_bitmap[] = {", source);
}

static void add_pixel(int a8)
{
    static int high;
    int v = (a8 * 15 + 127) / 255;
    if (s_nibbles % 2 == 0) { high = v; }
    else fprintf(s_out, "%s0x%x%x,", (s_nibbles / 2) % 20 ? "" : "\n    ", high, v);
    s_nibbles++;
}

static void end_glyph(int adv, int w, int h, int x, int y, int start)
{
    if (s_nibbles % 2) add_pixel(0);   /* every glyph starts on a byte */
    glyph_t g = { adv, w, h, x, y, start };
    s_glyph[s_glyphs++] = g;
}

static void close_font(const char *name, const int (*ranges)[2], int range_count,
                       int line_height, int base_line)
{
    fprintf(s_out, "\n};\n\nstatic const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {\n    {0},   /* id 0 is reserved */\n");
    for (int i = 0; i < s_glyphs; i++) {
        const glyph_t *g = &s_glyph[i];
        fprintf(s_out, "    {.bitmap_index = %d, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = %d, .ofs_y = %d},\n",
                g->index, g->adv, g->w, g->h, g->x, g->y);
    }
    fprintf(s_out, "};\n\nstatic const lv_font_fmt_txt_cmap_t cmaps[] = {\n");
    int id = 1;
    for (int i = 0; i < range_count; i++) {
        int n = ranges[i][1] - ranges[i][0] + 1;
        fprintf(s_out, "    {.range_start = %d, .range_length = %d, .glyph_id_start = %d, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY},\n",
                ranges[i][0], n, id);
        id += n;
    }
    fprintf(s_out, "};\n\nstatic const lv_font_fmt_txt_dsc_t font_dsc = {\n"
        "    .glyph_bitmap = glyph_bitmap,\n    .glyph_dsc = glyph_dsc,\n    .cmaps = cmaps,\n"
        "    .cmap_num = %d,\n    .bpp = 4,\n};\n\nconst lv_font_t %s = {\n"
        "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n"
        "    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,\n"
        "    .line_height = %d,\n    .base_line = %d,\n    .dsc = &font_dsc,\n};\n",
        range_count, name, line_height, base_line);
    fclose(s_out);
    printf("%s: %d glyphs, %d bytes\n", name, s_glyphs, s_nibbles / 2 + s_glyphs * 8);
}

static void text_font(const char *dir, const char *name, const void *ttf, size_t size,
                      int px, const int (*ranges)[2], int range_count)
{
    lv_font_t *f = lv_tiny_ttf_create_data(ttf, size, px);
    open_font(dir, name, "Inter Medium, SIL Open Font License 1.1: see OFL.txt");
    for (int r = 0; r < range_count; r++) {
        for (int c = ranges[r][0]; c <= ranges[r][1]; c++) {
            lv_font_glyph_dsc_t g;
            memset(&g, 0, sizeof(g));
            if (!lv_font_get_glyph_dsc(f, &g, (uint32_t)c, 0)) memset(&g, 0, sizeof(g));   /* soft hyphen */
            int start = s_nibbles / 2;
            if (g.box_w && g.box_h) {
                const lv_draw_buf_t *b = lv_font_get_glyph_bitmap(&g, NULL);
                if (!b) { fprintf(stderr, "no bitmap U+%04X\n", c); exit(1); }
                for (int y = 0; y < g.box_h; y++)
                    for (int x = 0; x < g.box_w; x++)
                        add_pixel(b->data[y * b->header.stride + x]);
                lv_font_glyph_release_draw_data(&g);
            }
            end_glyph(g.adv_w * 16, g.box_w, g.box_h, g.ofs_x, g.ofs_y, start);
        }
    }
    close_font(name, ranges, range_count, f->line_height, f->base_line);
}

static void icon_font(const char *dir)
{
    const int range[1][2] = { { ICON_BASE, ICON_BASE + ICON_COUNT - 1 } };
    open_font(dir, "ui_font_icons", "Tabler Icons outlines, MIT License: see TABLER-LICENSE.txt");
    for (int i = 0; i < ICON_COUNT; i++) {
        int start = s_nibbles / 2;
        trace(ICONS[i].path);
        for (int y = 0; y < ICON_PX; y++)
            for (int x = 0; x < ICON_PX; x++) add_pixel(stroke_at(x, y));
        end_glyph(ICON_PX * 16, ICON_PX, ICON_PX, 0, 0, start);
    }
    close_font("ui_font_icons", range, 1, ICON_PX, 0);
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: ui_fonts <Inter_500Medium.ttf> <output dir>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END);
    size_t size = (size_t)ftell(f);
    rewind(f);
    void *ttf = malloc(size);
    if (!ttf || fread(ttf, 1, size, f) != size) return 1;
    fclose(f);

    lv_init();
    static const int latin[2][2] = { { 0x20, 0x7E }, { 0xA0, 0xFF } };   /* accents in names */
    static const int ascii[1][2] = { { 0x20, 0x7E } };
    static const int level[2][2] = { { '%', '%' }, { '0', '9' } };
    text_font(argv[2], "ui_font_12", ttf, size, 12, latin, 2);
    text_font(argv[2], "ui_font_14", ttf, size, 14, latin, 2);
    text_font(argv[2], "ui_font_18", ttf, size, 18, ascii, 1);
    text_font(argv[2], "ui_font_36", ttf, size, 36, level, 2);
    icon_font(argv[2]);
    return 0;
}

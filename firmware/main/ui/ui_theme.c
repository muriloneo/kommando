/*
 * Copyright (C) 2026 Murilo Freire
 *
 * This file is part of Kommando firmware.
 *
 * Kommando firmware is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * ui_theme.c — Colours and drawing helpers for the Kommando UI.
 *
 * No platform dependencies — compiles for both firmware and simulator.
 */
#include "ui_theme.h"

/* RGB565 drops the low bits: check a changed grey on screen, it can turn green */
static const ui_palette_t DAY = {
    .bg           = LV_COLOR_MAKE(0xE8, 0xEE, 0xF4),
    .card         = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
    .text         = LV_COLOR_MAKE(0x1A, 0x27, 0x40),
    .muted        = LV_COLOR_MAKE(0x64, 0x72, 0x8A),
    .line         = LV_COLOR_MAKE(0xD0, 0xD8, 0xE4),
    .accent       = LV_COLOR_MAKE(0x34, 0x70, 0xE0),
    .on_text      = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
    .on_muted     = LV_COLOR_MAKE(0xD0, 0xE0, 0xFA),
    .bar_fill     = LV_COLOR_MAKE(0xC0, 0xD4, 0xF4),
    .puck         = LV_COLOR_MAKE(0xE4, 0xEA, 0xF4),
    .icon         = LV_COLOR_MAKE(0x5A, 0x6A, 0x84),
    .card_puck_on = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
    .card_icon_on = LV_COLOR_MAKE(0x34, 0x70, 0xE0),
    .bar_puck_on  = LV_COLOR_MAKE(0x34, 0x70, 0xE0),
    .bar_icon_on  = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
};

static const ui_palette_t NIGHT = {
    .bg           = LV_COLOR_MAKE(0x08, 0x0E, 0x1A),
    .card         = LV_COLOR_MAKE(0x14, 0x1E, 0x30),
    .text         = LV_COLOR_MAKE(0xA8, 0xB6, 0xCC),
    .muted        = LV_COLOR_MAKE(0x6A, 0x78, 0x90),
    .line         = LV_COLOR_MAKE(0x1E, 0x2A, 0x40),
    .accent       = LV_COLOR_MAKE(0x24, 0x4A, 0x90),
    .on_text      = LV_COLOR_MAKE(0xDC, 0xE6, 0xF6),
    .on_muted     = LV_COLOR_MAKE(0x9C, 0xB2, 0xD8),
    .bar_fill     = LV_COLOR_MAKE(0x1C, 0x36, 0x64),
    .puck         = LV_COLOR_MAKE(0x1E, 0x2A, 0x40),
    .icon         = LV_COLOR_MAKE(0x6A, 0x7A, 0x94),
    .card_puck_on = LV_COLOR_MAKE(0x34, 0x60, 0xAC),
    .card_icon_on = LV_COLOR_MAKE(0xDC, 0xE6, 0xF6),
    .bar_puck_on  = LV_COLOR_MAKE(0x2E, 0x54, 0x98),
    .bar_icon_on  = LV_COLOR_MAKE(0xDC, 0xE6, 0xF6),
};

static const ui_palette_t GLASS_DAY = {
    .bg           = LV_COLOR_MAKE(0xF7, 0xEF, 0xE7),
    .card         = LV_COLOR_MAKE(0xF7, 0xEF, 0xE7),
    .text         = LV_COLOR_MAKE(0x2A, 0x26, 0x21),
    .muted        = LV_COLOR_MAKE(0x5E, 0x54, 0x4A),
    .line         = LV_COLOR_MAKE(0xC9, 0xBE, 0xB0),
    .accent       = LV_COLOR_MAKE(0xF0, 0x7A, 0x1C),
    .on_text      = LV_COLOR_MAKE(0x2A, 0x26, 0x21),
    .puck         = LV_COLOR_MAKE(0xD4, 0xCA, 0xBC),
    .icon         = LV_COLOR_MAKE(0x75, 0x6A, 0x60),
    .glass        = true,
    .groove       = LV_COLOR_MAKE(0xC6, 0xBA, 0xAB),
    .groove_end   = LV_COLOR_MAKE(0xDE, 0xD5, 0xC8),
    .shine        = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
    .shine_end    = LV_COLOR_MAKE(0xE4, 0xDA, 0xCE),
    .edge         = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
    .shadow       = LV_COLOR_MAKE(0x5B, 0x4A, 0x33),
};

static const ui_palette_t GLASS_NIGHT = {
    .bg           = LV_COLOR_MAKE(0x18, 0x14, 0x10),
    .card         = LV_COLOR_MAKE(0x18, 0x14, 0x10),
    .text         = LV_COLOR_MAKE(0xDE, 0xD5, 0xC8),
    .muted        = LV_COLOR_MAKE(0xA0, 0x94, 0x84),
    .line         = LV_COLOR_MAKE(0x40, 0x38, 0x30),
    .accent       = LV_COLOR_MAKE(0xE0, 0x72, 0x1C),
    .on_text      = LV_COLOR_MAKE(0xDE, 0xD5, 0xC8),
    .puck         = LV_COLOR_MAKE(0x0C, 0x0A, 0x08),
    .icon         = LV_COLOR_MAKE(0xA0, 0x94, 0x84),
    .glass        = true,
    .groove       = LV_COLOR_MAKE(0x08, 0x06, 0x05),
    .groove_end   = LV_COLOR_MAKE(0x29, 0x24, 0x20),
    .shine        = LV_COLOR_MAKE(0x5C, 0x52, 0x46),
    .shine_end    = LV_COLOR_MAKE(0x32, 0x2C, 0x26),
    .edge         = LV_COLOR_MAKE(0x84, 0x76, 0x66),
    .shadow       = LV_COLOR_MAKE(0x00, 0x00, 0x00),
};

const ui_palette_t *ui_theme_palette(bool glass, bool night)
{
    if (glass) return night ? &GLASS_NIGHT : &GLASS_DAY;
    return night ? &NIGHT : &DAY;
}

void ui_theme_gradient(lv_obj_t *o, lv_color_t top, lv_color_t bottom)
{
    lv_obj_set_style_bg_color(o, top, LV_PART_MAIN);
    lv_obj_set_style_bg_grad_color(o, bottom, LV_PART_MAIN);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, LV_PART_MAIN);
}

void ui_theme_raise(lv_obj_t *o, const ui_palette_t *pal, int shadow)
{
    ui_theme_gradient(o, pal->shine, pal->shine_end);
    lv_obj_set_style_border_width(o, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(o, pal->edge, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(o, shadow, LV_PART_MAIN);
    lv_obj_set_style_shadow_offset_y(o, shadow / 3, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(o, pal->shadow, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(o, LV_OPA_50, LV_PART_MAIN);
}

lv_obj_t *ui_theme_box(lv_obj_t *parent, int x, int y, int w, int h,
                       lv_color_t color, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, color, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(o, radius, LV_PART_MAIN);
    return o;
}

lv_obj_t *ui_theme_label(lv_obj_t *parent, int x, int y, int w, const lv_font_t *font,
                         lv_color_t color, lv_text_align_t align, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, lv_font_get_line_height(font));
    lv_obj_set_style_text_font(l, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(l, color, LV_PART_MAIN);
    lv_obj_set_style_text_align(l, align, LV_PART_MAIN);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t *ui_theme_puck(lv_obj_t *parent, int x, int y, int size)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, size, size);
    lv_obj_set_style_radius(l, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_text_font(l, &ui_font_icons, LV_PART_MAIN);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_pad_top(l, (size - lv_font_get_line_height(&ui_font_icons)) / 2, LV_PART_MAIN);
    return l;
}

lv_obj_t *ui_theme_create_mark(lv_obj_t *parent, int size, int gap, int radius, int stroke,
                               const ui_palette_t *pal, lv_obj_t *tiles[UI_MARK_TILES])
{
    lv_obj_t *box = ui_theme_box(parent, 0, 0, 2 * size + gap, 2 * size + gap, pal->bg, 0);

    /* Clockwise from the top right tile, the one that is lit in the logo */
    static const uint8_t col[UI_MARK_TILES] = { 1, 1, 0, 0 };
    static const uint8_t row[UI_MARK_TILES] = { 0, 1, 1, 0 };
    for (int i = 0; i < UI_MARK_TILES; i++) {
        lv_obj_t *t = ui_theme_box(box, col[i] * (size + gap), row[i] * (size + gap),
                                   size, size, pal->bg, radius);
        lv_obj_set_style_border_width(t, stroke, LV_PART_MAIN);
        ui_theme_light_mark_tile(t, pal, i == 0 ? LV_OPA_COVER : LV_OPA_TRANSP);
        if (tiles) tiles[i] = t;
    }
    return box;
}

void ui_theme_light_mark_tile(lv_obj_t *tile, const ui_palette_t *pal, lv_opa_t amount)
{
    lv_color_t fill = lv_color_mix(pal->accent, pal->bg, amount);
    lv_obj_set_style_bg_color(tile, fill, LV_PART_MAIN);
    /* A lit tile is flat: its outline melts into the fill early on */
    lv_opa_t flat = (lv_opa_t)LV_MIN(amount * 4, 255);
    lv_obj_set_style_border_color(tile, lv_color_mix(fill, pal->muted, flat), LV_PART_MAIN);
}

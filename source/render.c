/*
 * render.c - 全屏渲染实现
 * 基于 graphics/simplegfx：Framebuffer API + CPU 逐像素绘制
 */
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "render.h"
#include "app.h"
#include "font5x7.h"

static Framebuffer s_fb;
static u32 *s_fbuf = NULL;
static u32 s_stride = 0;

static inline u32 clampu8(int v)
{
    return (u32)(v < 0 ? 0 : v > 255 ? 255 : v);
}

void renderInit(void)
{
    NWindow *win = nwindowGetDefault();
    framebufferCreate(&s_fb, win, FB_WIDTH, FB_HEIGHT,
                      PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&s_fb);
}

void renderExit(void)
{
    framebufferClose(&s_fb);
}

u32 *renderBegin(u32 *out_stride)
{
    s_fbuf = (u32 *)framebufferBegin(&s_fb, &s_stride);
    if (out_stride) *out_stride = s_stride;
    return s_fbuf;
}

void renderEnd(void)
{
    framebufferEnd(&s_fb);
    s_fbuf = NULL;
}

void renderClear(u32 color)
{
    if (!s_fbuf) return;
    u32 words = s_stride / sizeof(u32);
    for (u32 y = 0; y < FB_HEIGHT; y++) {
        u32 *row = s_fbuf + y * words;
        for (u32 x = 0; x < FB_WIDTH; x++) row[x] = color;
    }
}

void renderGradient(u32 top, u32 bottom)
{
    if (!s_fbuf) return;
    u32 words = s_stride / sizeof(u32);
    int tr = (top >> 0) & 0xFF, tg = (top >> 8) & 0xFF, tb = (top >> 16) & 0xFF;
    int br = (bottom >> 0) & 0xFF, bg = (bottom >> 8) & 0xFF, bb = (bottom >> 16) & 0xFF;
    for (u32 y = 0; y < FB_HEIGHT; y++) {
        int t = (int)y * 256 / FB_HEIGHT;
        u32 c = RGBA8(clampu8(tr + (br - tr) * t / 256),
                      clampu8(tg + (bg - tg) * t / 256),
                      clampu8(tb + (bb - tb) * t / 256), 0xFF);
        u32 *row = s_fbuf + y * words;
        for (u32 x = 0; x < FB_WIDTH; x++) row[x] = c;
    }
}

void renderFillRect(int x, int y, int w, int h, u32 color)
{
    if (!s_fbuf) return;
    u32 words = s_stride / sizeof(u32);
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > (int)FB_WIDTH)  w = FB_WIDTH - x;
    if (y + h > (int)FB_HEIGHT) h = FB_HEIGHT - y;
    for (int yy = 0; yy < h; yy++) {
        u32 *row = s_fbuf + (y + yy) * words + x;
        for (int xx = 0; xx < w; xx++) row[xx] = color;
    }
}

void renderFillRectAlpha(int x, int y, int w, int h, u32 argb)
{
    if (!s_fbuf) return;
    u32 words = s_stride / sizeof(u32);
    int a = (int)((argb >> 24) & 0xFF);
    int sr = (argb >> 0) & 0xFF, sg = (argb >> 8) & 0xFF, sb = (argb >> 16) & 0xFF;
    for (int yy = 0; yy < h; yy++) {
        int py = y + yy;
        if (py < 0 || py >= (int)FB_HEIGHT) continue;
        u32 *row = s_fbuf + py * words;
        for (int xx = 0; xx < w; xx++) {
            int px = x + xx;
            if (px < 0 || px >= (int)FB_WIDTH) continue;
            u32 d = row[px];
            int dr = d & 0xFF, dg = (d >> 8) & 0xFF, db = (d >> 16) & 0xFF;
            row[px] = RGBA8(clampu8((sr * a + dr * (255 - a)) / 255),
                            clampu8((sg * a + dg * (255 - a)) / 255),
                            clampu8((sb * a + db * (255 - a)) / 255), 0xFF);
        }
    }
}

void renderFrameRect(int x, int y, int w, int h, u32 color)
{
    renderFillRect(x, y, w, 2, color);
    renderFillRect(x, y + h - 2, w, 2, color);
    renderFillRect(x, y, 2, h, color);
    renderFillRect(x + w - 2, y, 2, h, color);
}

/* ---- 视频帧缩放绘制 ---- */
static void drawScaled(const u8 *src, u32 sw, u32 sh, int dx, int dy,
                       int dw, int dh)
{
    u32 words = s_stride / sizeof(u32);
    for (int ty = 0; ty < dh; ty++) {
        int sy = ty * (int)sh / dh;
        u32 *row = s_fbuf + (dy + ty) * words + dx;
        for (int tx = 0; tx < dw; tx++) {
            int sx = tx * (int)sw / dw;
            const u8 *p = src + ((u32)sy * sw + (u32)sx) * 3;
            row[tx] = RGBA8(p[0], p[1], p[2], 0xFF);
        }
    }
}

void renderVideo(const u8 *rgb, u32 sw, u32 sh, int fit)
{
    if (!s_fbuf || !rgb) return;

    int dw = FB_WIDTH, dh = FB_HEIGHT, dx = 0, dy = 0;
    if (fit == FIT_ASPECT) {
        int scale = FB_WIDTH * 100 / (int)sw;
        int hscale = FB_HEIGHT * 100 / (int)sh;
        if (hscale < scale) scale = hscale;
        dw = (int)sw * scale / 100;
        dh = (int)sh * scale / 100;
        dx = (FB_WIDTH - dw) / 2;
        dy = (FB_HEIGHT - dh) / 2;
    }
    drawScaled(rgb, sw, sh, dx, dy, dw, dh);
}

/* ---- 5x7 位图字体 ---- */
int renderTextWidth(const char *s, int scale)
{
    int w = 0;
    while (*s) { w += 6; s++; }
    return (w - 1) * scale;
}

static void drawChar(int x, int y, int scale, u32 color, char c)
{
    const u8 *glyph = &font5x7[((u8)c) * 5];
    for (int col = 0; col < 5; col++) {
        u8 bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            if (!(bits & (1u << row))) continue;
            renderFillRect(x + col * scale, y + row * scale,
                           scale, scale, color);
        }
    }
}

void renderText(int x, int y, int scale, u32 color, const char *fmt, ...)
{
    char buf[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    for (const char *p = buf; *p; p++) {
        drawChar(x, y, scale, color, *p);
        x += 6 * scale;
    }
}

int renderTextCentered(int cy, int scale, u32 color, const char *fmt, ...)
{
    char buf[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    int w = renderTextWidth(buf, scale);
    int x = (FB_WIDTH - w) / 2;
    renderText(x, cy, scale, color, "%s", buf);
    return w;
}

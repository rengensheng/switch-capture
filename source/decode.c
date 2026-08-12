/*
 * decode.c - MJPEG / YUYV 帧解码
 * MJPEG 使用 libjpeg-turbo（NEON 加速，见 Makefile -ljpeg）
 */
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <jpeglib.h>
#include "decode.h"

/* ---- libjpeg 错误处理（防止解码失败时 exit） ---- */
struct jpeg_err_mgr {
    struct jpeg_error_mgr pub;
    jmp_buf jb;
};

static void jpegErrExit(j_common_ptr cinfo)
{
    struct jpeg_err_mgr *em = (struct jpeg_err_mgr *)cinfo->err;
    longjmp(em->jb, 1);
}

static bool decodeFreeRgb(DecodedFrame *out)
{
    if (out->rgb) {
        free(out->rgb);
        out->rgb = NULL;
    }
    out->w = out->h = 0;
    return false;
}

bool decodeMJPEG(const u8 *data, u32 len, DecodedFrame *out)
{
    decodeFreeRgb(out);

    struct jpeg_decompress_struct cinfo;
    struct jpeg_err_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jpegErrExit;
    if (setjmp(jerr.jb)) {
        jpeg_destroy_decompress(&cinfo);
        return decodeFreeRgb(out);
    }

    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, data, len);
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        return decodeFreeRgb(out);
    }

    cinfo.out_color_space = JCS_RGB;
    cinfo.dct_method = JDCT_FASTEST;   /* 视频场景，速度优先 */
    jpeg_start_decompress(&cinfo);

    u32 w = cinfo.output_width;
    u32 h = cinfo.output_height;
    if (w == 0 || h == 0 || w > 4096 || h > 4096) {
        jpeg_destroy_decompress(&cinfo);
        return decodeFreeRgb(out);
    }

    u8 *rgb = (u8 *)malloc((size_t)w * h * 3);
    if (!rgb) {
        jpeg_destroy_decompress(&cinfo);
        return decodeFreeRgb(out);
    }
    out->rgb = rgb;
    out->w = w;
    out->h = h;

    while (cinfo.output_scanline < h) {
        u8 *row = rgb + cinfo.output_scanline * w * 3;
        if (jpeg_read_scanlines(&cinfo, &row, 1) != 1) break;
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return true;
}

bool decodeYUYV(const u8 *data, u32 len, u32 w, u32 h, DecodedFrame *out)
{
    if (!data || w == 0 || h == 0 || len < w * h * 2) return false;
    decodeFreeRgb(out);

    u8 *rgb = (u8 *)malloc((size_t)w * h * 3);
    if (!rgb) return false;
    out->rgb = rgb;
    out->w = w;
    out->h = h;

    for (u32 i = 0; i < w * h / 2; i++) {
        u8 y0 = data[4 * i + 0];
        u8 u  = data[4 * i + 1];
        u8 y1 = data[4 * i + 2];
        u8 v  = data[4 * i + 3];
        /* BT.601 近似 */
        int c0 = (int)y0 - 16, c1 = (int)y1 - 16;
        int cu = (int)u - 128, cv = (int)v - 128;

        int r = (298 * c0 + 409 * cv + 128) >> 8;
        int g = (298 * c0 - 100 * cu - 208 * cv + 128) >> 8;
        int b = (298 * c0 + 516 * cu + 128) >> 8;
        u8 *dst = rgb + 6 * i;
        dst[0] = (u8)(r < 0 ? 0 : r > 255 ? 255 : r);
        dst[1] = (u8)(g < 0 ? 0 : g > 255 ? 255 : g);
        dst[2] = (u8)(b < 0 ? 0 : b > 255 ? 255 : b);

        r = (298 * c1 + 409 * cv + 128) >> 8;
        g = (298 * c1 - 100 * cu - 208 * cv + 128) >> 8;
        b = (298 * c1 + 516 * cu + 128) >> 8;
        dst[3] = (u8)(r < 0 ? 0 : r > 255 ? 255 : r);
        dst[4] = (u8)(g < 0 ? 0 : g > 255 ? 255 : g);
        dst[5] = (u8)(b < 0 ? 0 : b > 255 ? 255 : b);
    }
    return true;
}

void decodeFree(DecodedFrame *out)
{
    decodeFreeRgb(out);
}
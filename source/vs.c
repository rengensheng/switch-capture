/*
 * vs.c - UVC VideoStreaming 描述符解析
 * 遍历完整配置描述符，收集 VS format/frame 信息与帧率列表
 */
#include "vs.h"

#define DT_INTERFACE 0x04

#define VS_FORMAT_UNCOMPRESSED 0x04
#define VS_FRAME_UNCOMPRESSED  0x05
#define VS_FORMAT_MJPEG        0x07
#define VS_FRAME_MJPEG         0x08

#define UVC_CLASS_VIDEO 0x0E
#define UVC_SUBCLASS_VS 0x02

#define CFG_DESC_SIZE 4096

static u32 vsGuidFourcc(const u8 *guid)
{
    return (u32)guid[0] | ((u32)guid[1] << 8) |
           ((u32)guid[2] << 16) | ((u32)guid[3] << 24);
}

static u16 vsLe16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static u32 vsLe32(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) |
                                        ((u32)p[2] << 16) | ((u32)p[3] << 24); }

/* 100ns 间隔 → fps */
static u32 vsIntervalToFps(u32 interval)
{
    u32 fps = interval ? 10000000u / interval : 0;
    return (fps > 0 && fps <= 120) ? fps : 0;
}

/* 解析 FRAME 描述符的帧间隔列表（bFrameIntervalType=0 连续，1..3 离散） */
static void vsParseFrameIntervals(const u8 *d, u8 len, UvcFrame *f)
{
    u8 itype = d[23];   /* bFrameIntervalType */
    if (itype == 0) {
        f->fps_continuous = true;
        u32 fps = vsIntervalToFps(f->frame_interval);
        if (fps) f->fps_options[f->fps_count++] = fps;
        return;
    }
    if (itype > 3) return;
    for (u8 i = 0; i < itype && 24 + 4 * (i + 1) <= len; i++) {
        u32 fps = vsIntervalToFps(vsLe32(&d[24 + 4 * i]));
        if (fps && f->fps_count < 4) f->fps_options[f->fps_count++] = fps;
    }
}

/* 解析单个 VS 描述符，收集 format/frame 信息 */
static void vsParseVsDesc(const u8 *d, u8 len, u8 type, UvcDevice *dev)
{
    switch (type) {
    case VS_FORMAT_UNCOMPRESSED:
    case VS_FORMAT_MJPEG:
        if (len < 8) break;
        dev->cur_fmt_idx = d[2];
        dev->cur_fourcc  = vsGuidFourcc(&d[4]);
        break;
    case VS_FRAME_UNCOMPRESSED:
    case VS_FRAME_MJPEG:
        if (len < 24 || dev->num_frames >= UVC_MAX_FRAMES) break;
        {
            UvcFrame *f = &dev->frames[dev->num_frames++];
            f->format_index   = dev->cur_fmt_idx;
            f->frame_index    = d[2];
            f->fourcc         = dev->cur_fourcc;
            f->width          = vsLe16(&d[3]);
            f->height         = vsLe16(&d[5]);
            f->frame_interval = vsLe32(&d[19]); /* dwDefaultFrameInterval */
            vsParseFrameIntervals(d, len, f);
        }
        break;
    default:
        break;
    }
}

void vsParseConfigDesc(const u8 *cfg, u32 len, UvcDevice *dev)
{
    const u8 *p = cfg;
    while (p + 2 <= cfg + len) {
        u8 blen = p[0], btype = p[1];
        if (blen < 2 || p + blen > cfg + len) break;

        if (btype == DT_INTERFACE && blen >= 9 &&
            p[5] == UVC_CLASS_VIDEO && p[6] == UVC_SUBCLASS_VS) {
            dev->vs_ifnum = p[2];
            const u8 *q = p + blen;
            while (q + 2 <= cfg + len) {
                u8 qlen = q[0], qtype = q[1];
                if (qlen < 2 || q + qlen > cfg + len) break;
                if (qtype == DT_INTERFACE) break;   /* 下一个接口 */
                vsParseVsDesc(q, qlen, qtype, dev);
                q += qlen;
            }
            break;  /* 只处理第一个 VS 接口 */
        }
        p += blen;
    }
}

Result vsGetConfigDesc(UsbHsClientIfSession *ifs, u8 *buf, u32 *out_len)
{
    u32 xfer = 0;
    Result rc = usbHsIfCtrlXfer(ifs, USB_ENDPOINT_IN, USB_REQUEST_GET_DESCRIPTOR,
                                (USB_DT_CONFIG << 8) | 0, 0,
                                CFG_DESC_SIZE, buf, &xfer);
    if (R_SUCCEEDED(rc)) *out_len = xfer;
    return rc;
}

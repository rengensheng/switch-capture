/*
 * stream_ctrl.c - UVC 控制传输实现
 * SET_INTERFACE / VS_PROBE_CONTROL / VS_COMMIT_CONTROL
 */
#include <string.h>
#include <malloc.h>
#include "stream_ctrl.h"

/* ---- UVC VideoStreaming 控制 ---- */
#define VS_PROBE_CONTROL  0x01
#define VS_COMMIT_CONTROL 0x02
#define SET_CUR 0x01
#define GET_CUR 0x81

/* UVC 1.5 probe/commit 结构（42 字节），回退兼容 34(UVC1.0/1.1) 与 26 字节 */
typedef struct {
    u16 bmHint;
    u8  bFormatIndex;
    u8  bFrameIndex;
    u32 dwFrameInterval;
    u16 wKeyFrameRate;
    u16 wPFrameRate;
    u16 wCompQuality;
    u16 wCompWindowSize;
    u16 wDelay;
    u32 dwMaxVideoFrameSize;
    u32 dwMaxPayloadTransferSize;
    u32 dwClockFrequency;
    u8  bmFramingInfo;
    u8  bPreferedVersion;
    u8  bMinVersion;
    u8  bMaxVersion;
    u8  bUsage;
    u8  bBitDepthLuma;
    u8  bSettings;
    u8  bNumOfParams;
    u8  bOperation;
    u8  bReserved[3];
} NX_PACKED UvcProbe;

/* 标准 SET_INTERFACE 控制请求，选择 alt setting（recipient=Interface） */
Result streamSetInterface(UvcStream *s)
{
    u8 *tmp = memalign(0x1000, 0x1000);
    if (!tmp) return 0x101;
    u32 xfer = 0;
    Result rc = usbHsIfCtrlXfer(&s->dev->ifs, 0x01, USB_REQUEST_SET_INTERFACE,
                                s->dev->alt_setting, s->dev->vs_ifnum,
                                0, tmp, &xfer);
    free(tmp);
    return rc;
}

/* 发送 VS 控制请求：按 42→34→26 回退，out_xfer 返回实际传输长度 */
static Result streamVsCtrl(UvcStream *s, u8 bmRequestType, u8 bRequest,
                           u8 cs, void *buf, u32 size, u32 *out_xfer)
{
    const u32 sizes[3] = { size, 34, 26 };
    Result rc = 0x202;
    for (int i = 0; i < 3; i++) {
        u32 sz = sizes[i];
        if (i > 0 && sz >= sizes[i - 1]) continue;
        u32 xfer = 0;
        rc = usbHsIfCtrlXfer(&s->dev->ifs, bmRequestType, bRequest,
                             (cs << 8) | 0, s->dev->vs_ifnum,
                             sz, buf, &xfer);
        if (R_SUCCEEDED(rc)) {
            if (out_xfer) *out_xfer = xfer ? xfer : sz;
            return rc;
        }
    }
    return rc;
}

Result streamNegotiate(UvcStream *s)
{
    u8 *pb = memalign(0x1000, 0x1000);
    if (!pb) return 0x101;
    memset(pb, 0, 0x1000);

    u32 plen = sizeof(UvcProbe);
    Result rc = streamVsCtrl(s, 0xA1, GET_CUR, VS_PROBE_CONTROL, pb,
                             sizeof(UvcProbe), &plen);
    if (R_FAILED(rc)) { free(pb); return rc; }

    UvcProbe *probe = (UvcProbe *)pb;
    probe->bFormatIndex    = s->frame->format_index;
    probe->bFrameIndex     = s->frame->frame_index;
    probe->dwFrameInterval = s->frame->fps ? (10000000u / s->frame->fps)
                                           : s->frame->frame_interval;

    rc = streamVsCtrl(s, 0x21, SET_CUR, VS_PROBE_CONTROL, pb, plen, NULL);
    if (R_FAILED(rc)) { free(pb); return rc; }

    rc = streamVsCtrl(s, 0x21, SET_CUR, VS_COMMIT_CONTROL, pb, plen, NULL);
    if (R_FAILED(rc)) { free(pb); return rc; }

    /* 按设备建议的帧大小调整缓冲（64KB ~ 16MB 合理范围） */
    if (probe->dwMaxVideoFrameSize >= 0x10000 &&
        probe->dwMaxVideoFrameSize <= 0x1000000)
        s->frame_buf_size = probe->dwMaxVideoFrameSize;
    free(pb);
    return 0;
}

Result streamOpenEp(UvcStream *s)
{
    Result rc = usbHsIfOpenUsbEp(&s->dev->ifs, &s->ep, 16, URB_SIZE,
                                 &s->dev->ep_desc);
    if (R_SUCCEEDED(rc)) s->ep_open = true;
    return rc;
}

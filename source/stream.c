/*
 * stream.c - UVC 视频流读取：异步传输、帧组装、生命周期
 */
#include <string.h>
#include <malloc.h>
#include "stream.h"
#include "stream_ctrl.h"

Result streamOpen(UvcStream *s, UvcDevice *dev, UvcFrame *frame)
{
    memset(s, 0, sizeof(*s));
    s->dev   = dev;
    s->frame = frame;
    s->urb_size = URB_SIZE;
    s->frame_buf_size = FRAME_BUF_SIZE;

    Result rc = streamSetInterface(s);
    if (R_SUCCEEDED(rc)) rc = streamNegotiate(s);
    if (R_SUCCEEDED(rc)) rc = streamOpenEp(s);
    if (R_FAILED(rc)) { streamClose(s); return rc; }

    for (int i = 0; i < URB_NUM; i++) {
        s->urb_buf[i] = memalign(0x1000, URB_SIZE);
        if (!s->urb_buf[i]) { streamClose(s); return 0x101; }
    }
    s->frame_buf = memalign(0x1000, s->frame_buf_size);
    if (!s->frame_buf) { streamClose(s); return 0x101; }
    return 0;
}

Result streamStart(UvcStream *s)
{
    if (!s->ep_open) return 0x101;
    for (int i = 0; i < URB_NUM; i++) {
        u32 xfer_id = 0;
        if (R_SUCCEEDED(usbHsEpPostBufferAsync(&s->ep, s->urb_buf[i],
                                               s->urb_size, i, &xfer_id)))
            s->urb_busy[i] = true;
    }
    return 0;
}

/* 将一段 payload 追加到当前帧，EOF 时标记完成 */
static void uvcAssemble(UvcStream *s, const u8 *data, u32 len)
{
    if (len < 2) return;
    u8 header_len = data[0];
    u8 header_info = data[1];
    if (header_len > len) return;

    if (header_info & 0x02) {   /* Error 位：丢弃并重置帧 */
        s->frames_error++;
        s->in_frame = false;
        s->frame_len = 0;
        return;
    }
    u32 payload = len - header_len;
    const u8 *p = data + header_len;

    if (!s->in_frame) {
        s->frame_len = 0;
        s->in_frame = true;
    }
    if (s->frame_len + payload > s->frame_buf_size) {
        s->frames_error++;
        s->in_frame = false;
        return;
    }
    memcpy(s->frame_buf + s->frame_len, p, payload);
    s->frame_len += payload;

    if (header_info & 0x01) {   /* EOF */
        s->frames_received++;
        s->in_frame = false;
        if (s->frame_len >= 64)
            s->frame_ready = true;
        else
            s->frames_error++;
    }
}

/* 处理一次传输完成的报告 */
static void streamHandleReports(UvcStream *s)
{
    UsbHsXferReport reports[URB_NUM * 4];
    u32 count = 0;
    if (R_FAILED(usbHsEpGetXferReport(&s->ep, reports,
                                      URB_NUM * 4, &count)))
        return;
    for (u32 i = 0; i < count; i++) {
        const UsbHsXferReport *r = &reports[i];
        if (r->id >= URB_NUM || !s->urb_busy[r->id]) continue;
        s->urb_busy[r->id] = false;
        if (R_SUCCEEDED(r->res) && r->transferredSize > 0) {
            s->total_bytes += r->transferredSize;
            uvcAssemble(s, s->urb_buf[r->id], r->transferredSize);
        }
    }
}

/* 补发空闲的读取请求 */
static void streamRefill(UvcStream *s)
{
    for (u32 i = 0; i < URB_NUM; i++) {
        if (s->urb_busy[i]) continue;
        u32 xfer_id = 0;
        if (R_SUCCEEDED(usbHsEpPostBufferAsync(&s->ep, s->urb_buf[i],
                                               s->urb_size, i, &xfer_id)))
            s->urb_busy[i] = true;
    }
}

/* 检查设备是否被拔出 */
static void streamCheckRemoved(UvcStream *s)
{
    if (R_FAILED(eventWait(usbHsGetInterfaceStateChangeEvent(), 0)))
        return;
    eventClear(usbHsGetInterfaceStateChangeEvent());

    UsbHsInterface ifs[4];
    s32 total = 0;
    if (R_FAILED(usbHsQueryAcquiredInterfaces(ifs, sizeof(ifs), &total)))
        return;
    for (s32 i = 0; i < total; i++) {
        if (ifs[i].inf.ID == usbHsIfGetID(&s->dev->ifs))
            return;
    }
    s->lost_device = true;
}

void streamPoll(UvcStream *s)
{
    if (!s->ep_open) return;

    if (R_SUCCEEDED(eventWait(usbHsEpGetXferEvent(&s->ep), 0))) {
        eventClear(usbHsEpGetXferEvent(&s->ep));
        streamHandleReports(s);
    }
    streamRefill(s);
    streamCheckRemoved(s);
}

void streamClose(UvcStream *s)
{
    if (s->ep_open) {
        usbHsEpClose(&s->ep);   /* 先取消在途传输，再释放缓冲 */
        s->ep_open = false;
    }
    for (int i = 0; i < URB_NUM; i++) {
        if (s->urb_buf[i]) { free(s->urb_buf[i]); s->urb_buf[i] = NULL; }
        s->urb_busy[i] = false;
    }
    if (s->frame_buf) { free(s->frame_buf); s->frame_buf = NULL; }
    s->frame_ready = false;
    s->in_frame = false;
}

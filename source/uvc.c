/*
 * uvc.c - UVC 设备发现与生命周期
 * 基于 usb/usbhs 示例：usbHs 初始化、接口过滤、acquire、控制传输
 */
#include <string.h>
#include <stdio.h>
#include <malloc.h>
#include "uvc.h"
#include "vs.h"

#define UVC_CLASS_VIDEO  0x0E
#define UVC_SUBCLASS_VS  0x02

#define CFG_DESC_SIZE 4096

static Event s_avail_event;
static bool s_uvc_ready = false;

Result uvcInit(void)
{
    Result rc = usbHsInitialize();
    if (R_FAILED(rc)) return rc;

    const UsbHsInterfaceFilter filter = {
        .Flags = UsbHsInterfaceFilterFlags_bInterfaceClass |
                 UsbHsInterfaceFilterFlags_bInterfaceSubClass,
        .bInterfaceClass  = UVC_CLASS_VIDEO,
        .bInterfaceSubClass = UVC_SUBCLASS_VS,
    };
    rc = usbHsCreateInterfaceAvailableEvent(&s_avail_event, true, 0, &filter);
    if (R_SUCCEEDED(rc)) s_uvc_ready = true;
    else usbHsExit();
    return rc;
}

void uvcExit(void)
{
    if (!s_uvc_ready) return;
    usbHsDestroyInterfaceAvailableEvent(&s_avail_event, 0);
    usbHsExit();
    s_uvc_ready = false;
}

/* 遍历 alt settings，选择输入端点带宽最大的组合，并保存完整端点描述符 */
static Result uvcPickAltAndEndpoint(UvcDevice *dev)
{
    Result rc = 0x202;  /* 未找到端点 */
    for (u8 alt = 0; alt < UVC_MAX_ALT; alt++) {
        UsbHsInterfaceInfo inf;
        memset(&inf, 0, sizeof(inf));
        rc = usbHsIfGetAlternateInterface(&dev->ifs, &inf, alt);
        if (R_FAILED(rc)) break;  /* 超出范围 */

        for (int i = 0; i < 15; i++) {
            const struct usb_endpoint_descriptor *ep =
                &inf.input_endpoint_descs[i];
            if (ep->bLength == 0 || !(ep->bEndpointAddress & USB_ENDPOINT_IN))
                continue;
            if (ep->wMaxPacketSize > dev->ep_mps) {
                dev->ep_mps      = ep->wMaxPacketSize;
                dev->ep_addr     = ep->bEndpointAddress;
                dev->alt_setting = alt;
                memcpy(&dev->ep_desc, ep, sizeof(dev->ep_desc));
                rc = 0;
            }
        }
        if (dev->ep_mps) break;
    }
    return rc;
}

static void uvcMakeName(UvcDevice *dev, const UsbHsInterface *inf)
{
    snprintf(dev->name, sizeof(dev->name), "%04X:%04X",
             inf->device_desc.idVendor, inf->device_desc.idProduct);
}

/* 查询并 acquire 第一个可用 UVC 设备 */
Result uvcScan(UvcDevice *dev)
{
    if (!s_uvc_ready) return 0x101;
    if (dev->active) return 0;   /* 已有设备 */

    eventWait(&s_avail_event, 0);  /* 非阻塞，忽略结果 */
    eventClear(&s_avail_event);

    const UsbHsInterfaceFilter filter = {
        .Flags = UsbHsInterfaceFilterFlags_bInterfaceClass |
                 UsbHsInterfaceFilterFlags_bInterfaceSubClass,
        .bInterfaceClass  = UVC_CLASS_VIDEO,
        .bInterfaceSubClass = UVC_SUBCLASS_VS,
    };
    UsbHsInterface interfaces[4];
    s32 total = 0;
    Result rc = usbHsQueryAvailableInterfaces(&filter, interfaces,
                                              sizeof(interfaces), &total);
    if (R_FAILED(rc) || total <= 0) return rc ? rc : 0x301;

    for (s32 i = 0; i < total; i++) {
        memset(dev, 0, sizeof(*dev));
        rc = usbHsAcquireUsbIf(&dev->ifs, &interfaces[i]);
        if (R_FAILED(rc)) continue;

        u8 *cfg = memalign(0x1000, CFG_DESC_SIZE);
        if (!cfg) { usbHsIfClose(&dev->ifs); return 0x101; }

        u32 cfg_len = 0;
        rc = vsGetConfigDesc(&dev->ifs, cfg, &cfg_len);
        if (R_SUCCEEDED(rc)) vsParseConfigDesc(cfg, cfg_len, dev);
        free(cfg);
        if (R_FAILED(rc) || dev->num_frames == 0) {
            usbHsIfClose(&dev->ifs);
            continue;
        }

        rc = uvcPickAltAndEndpoint(dev);
        if (R_FAILED(rc)) { usbHsIfClose(&dev->ifs); continue; }

        uvcMakeName(dev, &interfaces[i]);
        dev->active = true;
        return 0;
    }
    return 0x301;
}

void uvcClose(UvcDevice *dev)
{
    if (dev->active) {
        usbHsIfClose(&dev->ifs);
        memset(dev, 0, sizeof(*dev));
    }
}

/* 该帧是否支持目标帧率 */
static bool uvcFrameSupportsFps(const UvcFrame *f, u32 fps)
{
    if (f->fps_continuous) return true;
    for (u8 i = 0; i < f->fps_count; i++)
        if (f->fps_options[i] == fps) return true;
    return false;
}

/* 为帧挑选实际协商帧率：优先目标，其次设备默认 */
static u32 uvcPickFps(const UvcFrame *f, u32 preferred)
{
    if (preferred && uvcFrameSupportsFps(f, preferred)) return preferred;
    if (f->fps_continuous && preferred) return preferred;
    if (f->fps_count) return f->fps_options[0];
    return 0;
}

/* 挑选最优帧：优先 fourcc，分辨率尽量大，preferred_fps 优先 */
const UvcFrame *uvcPickFrame(UvcDevice *dev, u32 fourcc_pref,
                             u32 max_w, u32 max_h, u32 preferred_fps)
{
    const UvcFrame *best = NULL;
    u64 best_score = 0;

    for (u32 i = 0; i < dev->num_frames; i++) {
        UvcFrame *f = &dev->frames[i];
        if (fourcc_pref && f->fourcc != fourcc_pref) continue;
        if (max_w && f->width > max_w) continue;
        if (max_h && f->height > max_h) continue;
        if (f->width == 0 || f->height == 0) continue;

        bool fps_ok = (preferred_fps == 0) || uvcFrameSupportsFps(f, preferred_fps);
        u64 score = (u64)f->width * f->height;
        if (f->fourcc == FCC_MJPG) score += 0x100000000ull;
        if (fps_ok) score += 0x800000000ull;   /* 支持目标帧率的优先 */
        if (!best || score > best_score) {
            best = f;
            best_score = score;
        }
    }
    if (best) ((UvcFrame *)best)->fps = uvcPickFps(best, preferred_fps);
    return best;
}

const char *uvcFourccName(u32 fourcc)
{
    switch (fourcc) {
    case FCC_MJPG: return "MJPEG";
    case FCC_YUY2: return "YUY2";
    case FCC_YUYV: return "YUYV";
    case FCC_NV12: return "NV12";
    case FCC_I420: return "I420";
    default:       return "?";
    }
}

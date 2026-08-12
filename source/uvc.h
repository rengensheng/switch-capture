/*
 * uvc.h - UVC (USB Video Class) 采集设备接口
 * 负责：设备发现、VS 接口描述符解析、采集格式协商
 */
#pragma once
#include <switch.h>

#define UVC_MAX_FRAMES 24   /* 最多记录的候选分辨率 */
#define UVC_MAX_ALT    8    /* 最多检查的 alt setting 数 */

/* 四字符码（内存小端读取 "MJPG" 等） */
#define FCC_MJPG 0x47504A4Du
#define FCC_YUY2 0x32595559u
#define FCC_YUYV 0x56595559u
#define FCC_NV12 0x3231564Eu
#define FCC_I420 0x30343249u

/* 一个可协商的采集格式：VS format + frame 组合 */
typedef struct {
    u8   format_index;
    u8   frame_index;
    u32  fourcc;
    u16  width;
    u16  height;
    u32  frame_interval;  /* 默认帧间隔 100ns，0 = 未知 */
    u32  fps_options[4];  /* 设备支持的帧率（整数 fps） */
    u8   fps_count;
    bool fps_continuous;  /* 帧间隔连续可调（可请求任意帧率） */
    u32  fps;             /* 协商目标帧率（由 uvcPickFrame 设定） */
} UvcFrame;

/* 已获取(acquire)的 UVC 设备 */
typedef struct {
    UsbHsClientIfSession ifs;
    bool active;
    u8   vs_ifnum;        /* VideoStreaming 接口号 */
    u8   alt_setting;     /* 选中的 alt setting */
    u8   ep_addr;         /* 输入端点地址 */
    u32  ep_mps;          /* 端点最大包长 */
    struct usb_endpoint_descriptor ep_desc;  /* 选中的输入端点完整描述符 */
    u32  num_frames;
    UvcFrame frames[UVC_MAX_FRAMES];
    char name[64];        /* "VID:PID" 形式 */
    /* 描述符解析内部状态 */
    u8   cur_fmt_idx;
    u32  cur_fourcc;
} UvcDevice;

Result uvcInit(void);
void   uvcExit(void);

/* 轮询查找一个可用的 UVC 采集设备，成功时已 acquire 并填充 dev */
Result uvcScan(UvcDevice *dev);
/* 释放设备（含内部状态） */
void   uvcClose(UvcDevice *dev);

/* 挑选最优帧：优先 fourcc；分辨率尽量大；preferred_fps 非 0 时优先支持该帧率。
 * 选中后 f->fps 被设为实际协商帧率。返回 NULL 表示无可用帧。 */
const UvcFrame *uvcPickFrame(UvcDevice *dev, u32 fourcc_pref,
                             u32 max_w, u32 max_h, u32 preferred_fps);
const char *uvcFourccName(u32 fourcc);

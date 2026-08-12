/*
 * stream.h - UVC 视频流会话
 * 负责：端点打开、格式协商(probe/commit)、异步读取、帧组装
 */
#pragma once
#include <switch.h>
#include "uvc.h"

#define URB_NUM     4      /* 并发读取缓冲数 */
#define URB_SIZE    0x8000 /* 单次读取大小 (32KB) */
#define FRAME_BUF_SIZE (4 * 1024 * 1024) /* 单帧默认最大 4MB */

typedef struct {
    UvcDevice  *dev;
    UvcFrame   *frame;
    UsbHsClientEpSession ep;
    bool ep_open;

    u8   *urb_buf[URB_NUM];
    bool urb_busy[URB_NUM];
    u32  urb_size;

    u8   *frame_buf;    /* 帧组装缓冲 */
    u32  frame_buf_size;
    u32  frame_len;
    bool in_frame;
    bool frame_ready;   /* 新帧已组装完成 */

    u64  total_bytes;
    u32  frames_received;
    u32  frames_error;
    bool lost_device;   /* USB 设备被拔出 */
} UvcStream;

/* 打开流：SET_INTERFACE + probe/commit + 打开端点 + 分配缓冲 */
Result streamOpen(UvcStream *s, UvcDevice *dev, UvcFrame *frame);
/* 启动异步读取 */
Result streamStart(UvcStream *s);
/* 每帧调用：处理传输完成事件、组装帧、补发读取请求 */
void streamPoll(UvcStream *s);
/* 停止并释放 */
void streamClose(UvcStream *s);

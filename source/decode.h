/*
 * decode.h - 视频帧解码接口（输出 RGB888）
 */
#pragma once
#include <switch.h>

typedef struct {
    u8  *rgb;   /* w*h*3 字节 */
    u32 w, h;
} DecodedFrame;

/* 解码 MJPEG（JPEG 帧）到 RGB888；成功返回 true */
bool decodeMJPEG(const u8 *data, u32 len, DecodedFrame *out);
/* 解码 YUYV 到 RGB888（需已知宽高） */
bool decodeYUYV(const u8 *data, u32 len, u32 w, u32 h, DecodedFrame *out);
/* 释放解码输出 */
void decodeFree(DecodedFrame *out);

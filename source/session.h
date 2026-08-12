/*
 * session.h - 应用会话：状态机、输入、统计
 */
#pragma once
#include <switch.h>
#include "app.h"
#include "uvc.h"
#include "stream.h"
#include "decode.h"

typedef struct {
    App  app;
    UvcDevice    dev;
    UvcStream    stream;
    DecodedFrame df;      /* 最新解码帧（RGB888） */
    PadState pad;
    u64  scan_cooldown;   /* 扫描节流 */
    u64  last_fps_tick;
    u32  fps_counter;
    u32  cur_frame_idx;   /* 当前帧在 dev.frames 中的索引 */
    u32  downgrade_cnt;   /* 连续低帧率计数（自动降级） */
} Session;

void sessionInit(Session *s);
/* 推进一帧逻辑；返回 false 表示请求退出 */
bool sessionUpdate(Session *s);
void sessionExit(Session *s);

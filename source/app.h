/*
 * app.h - 全局常量、颜色与应用状态
 * Switch UVC Capture Player
 */
#pragma once
#include <switch.h>

#define APP_TITLE    "UVC CAPTURE PLAYER"
#define APP_VERSION  "1.0.0"
#define FB_WIDTH     1280
#define FB_HEIGHT    720

/* 画面适配模式 */
#define FIT_ASPECT   0  /* 等比缩放居中 */
#define FIT_STRETCH  1  /* 拉伸全屏 */

/* 应用状态 */
#define APP_STATE_SCAN      0  /* 等待/搜索采集卡 */
#define APP_STATE_STREAMING 1  /* 播放画面中 */
#define APP_STATE_ERROR     2  /* 出错，可重试 */

typedef struct {
    int  state;
    int  fit_mode;
    bool show_hud;
    /* 实时统计 */
    u32  fps;
    u32  frames_decoded;
    u32  frames_dropped;
    u64  bytes_total;
    u64  tick;                 /* 帧计数器，供动画使用 */
    /* 设备 / 格式信息 */
    char device_name[64];
    char format_name[8];
    u32  fourcc;               /* 当前视频格式 */
    u32  src_w, src_h;
    u32  frame_interval;       /* 100ns 单位，0 = 未知 */
    u32  target_fps;           /* 协商目标帧率，0 = 未知 */
    char error_msg[160];
} App;

/* 调色板：u32 = R | G<<8 | B<<16 | A<<24 (RGBA8888) */
#define COL_BG       0xFF0B1420u
#define COL_GRAD_TOP 0xFF0A1526u
#define COL_GRAD_BOT 0xFF17283Eu
#define COL_PANEL    0xE6000000u
#define COL_TEXT     0xFFFFFFFFu
#define COL_DIM      0xFF93A4B4u
#define COL_ACCENT   0xFF00E5FFu
#define COL_WARN     0xFFFFC107u
#define COL_ERROR    0xFFFF5252u
#define COL_OK       0xFF69F0AEu
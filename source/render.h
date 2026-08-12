/*
 * render.h - 全屏渲染接口（libnx Framebuffer，CPU 绘制）
 */
#pragma once
#include <switch.h>

void renderInit(void);
void renderExit(void);

/* 开始/结束一帧；begin 返回线性 framebuffer 指针与行宽(字节) */
u32 *renderBegin(u32 *out_stride);
void renderEnd(void);

/* 整屏填充 */
void renderClear(u32 color);
/* 垂直渐变填充（自上而下 top->bottom） */
void renderGradient(u32 top, u32 bottom);

/* 绘制视频帧（RGB888），fit: FIT_ASPECT / FIT_STRETCH */
void renderVideo(const u8 *rgb, u32 sw, u32 sh, int fit);

/* 基础图形 */
void renderFillRect(int x, int y, int w, int h, u32 color);
void renderFillRectAlpha(int x, int y, int w, int h, u32 argb);
void renderFrameRect(int x, int y, int w, int h, u32 color);

/* 文本（内置 5x7 位图字体，scale 为整数倍放大） */
void renderText(int x, int y, int scale, u32 color, const char *fmt, ...);
/* 居中文本；返回实际宽度 */
int  renderTextCentered(int cy, int scale, u32 color, const char *fmt, ...);
/* 文本宽度估计（像素） */
int  renderTextWidth(const char *s, int scale);

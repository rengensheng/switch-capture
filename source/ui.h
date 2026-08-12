/*
 * ui.h - 界面绘制接口（等待页 / HUD / 错误页）
 */
#pragma once
#include "app.h"

/* 等待采集卡页面（带旋转动画） */
void uiDrawScan(const App *app, bool has_device);
/* 播放页 HUD（叠加在视频之上） */
void uiDrawStreaming(const App *app);
/* 错误页 */
void uiDrawError(const App *app);

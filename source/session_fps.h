/*
 * session_fps.h - 帧率管理：L/R 切换、低帧率自动降级
 */
#pragma once
#include "session.h"

/* 60fps 解码跟不上时自动降级到同分辨率 30fps（在 fps 统计更新后调用） */
void sessionMaybeDowngrade(Session *s);
/* L/R：在同一格式内轮换分辨率/帧率组合 */
void sessionCycleFrame(Session *s, int dir);

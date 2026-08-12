/*
 * session.c - 会话状态机：扫描 -> 播放 -> 错误恢复
 * 帧率管理（L/R 切换、自动降级）见 session_fps.c
 */
#include <string.h>
#include <stdio.h>
#include "session.h"
#include "session_fps.h"

#define TICK_RATE      19200000ull   /* 0.3s @ 64MHz */
#define SCAN_INTERVAL  30            /* 每 30 帧扫描一次 */

static void sessionStartScan(Session *s)
{
    s->app.state = APP_STATE_SCAN;
    s->scan_cooldown = 0;
}

static void sessionStopStream(Session *s)
{
    streamClose(&s->stream);
    decodeFree(&s->df);
}

/* 用指定帧启动视频流并刷新界面信息 */
static Result sessionStartWithFrame(Session *s, UvcFrame *f)
{
    Result rc = streamOpen(&s->stream, &s->dev, f);
    if (R_SUCCEEDED(rc)) rc = streamStart(&s->stream);
    if (R_FAILED(rc)) return rc;

    s->cur_frame_idx = (u32)(f - s->dev.frames);
    s->app.frames_decoded = 0;
    s->app.frames_dropped = 0;
    s->app.bytes_total = 0;
    s->app.fourcc = f->fourcc;
    s->app.target_fps = f->fps ? f->fps : 30;
    snprintf(s->app.format_name, sizeof(s->app.format_name), "%s",
             uvcFourccName(f->fourcc));
    s->app.src_w = f->width;
    s->app.src_h = f->height;
    s->app.frame_interval = f->fps ? 10000000u / f->fps : f->frame_interval;
    s->app.state = APP_STATE_STREAMING;
    return 0;
}

/* 启动视频流：优先 MJPEG 720p 60fps，其次任意 */
static Result sessionStartStream(Session *s)
{
    UvcFrame *f = (UvcFrame *)uvcPickFrame(&s->dev, FCC_MJPG, 1280, 720, 60);
    if (!f) f = (UvcFrame *)uvcPickFrame(&s->dev, 0, 0, 0, 0);
    if (!f) return 0x302;
    return sessionStartWithFrame(s, f);
}

static void sessionHandleScan(Session *s)
{
    if (++s->scan_cooldown < SCAN_INTERVAL) return;
    s->scan_cooldown = 0;

    if (R_SUCCEEDED(uvcScan(&s->dev))) {
        snprintf(s->app.device_name, sizeof(s->app.device_name), "%s",
                 s->dev.name);
        Result rc = sessionStartStream(s);
        if (R_FAILED(rc)) {
            uvcClose(&s->dev);
            snprintf(s->app.error_msg, sizeof(s->app.error_msg),
                     "无法启动视频流 (0x%x)", rc & 0xFFFF);
            s->app.state = APP_STATE_ERROR;
        }
    }
}

/* 解码一帧并更新统计 */
static void sessionHandleFrame(Session *s)
{
    bool ok;
    if (s->app.fourcc == FCC_MJPG)
        ok = decodeMJPEG(s->stream.frame_buf, s->stream.frame_len, &s->df);
    else
        ok = decodeYUYV(s->stream.frame_buf, s->stream.frame_len,
                        s->app.src_w, s->app.src_h, &s->df);

    if (ok) {
        s->app.frames_decoded++;
        s->fps_counter++;
    } else {
        s->app.frames_dropped++;
    }
}

static void sessionHandleStreaming(Session *s)
{
    streamPoll(&s->stream);

    if (s->stream.lost_device) {
        sessionStopStream(s);
        uvcClose(&s->dev);
        snprintf(s->app.error_msg, sizeof(s->app.error_msg),
                 "USB 设备已拔出");
        s->app.state = APP_STATE_ERROR;
        return;
    }
    if (s->stream.frame_ready) {
        s->stream.frame_ready = false;
        s->app.bytes_total = s->stream.total_bytes;
        sessionHandleFrame(s);
    }

    u64 now = armGetSystemTick();
    if (now - s->last_fps_tick >= TICK_RATE) {
        s->app.fps = s->fps_counter * 10 / 3;
        s->fps_counter = 0;
        s->last_fps_tick = now;
        sessionMaybeDowngrade(s);
    }
}

void sessionInit(Session *s)
{
    memset(s, 0, sizeof(*s));
    s->app.state = APP_STATE_SCAN;
    s->app.fit_mode = FIT_ASPECT;
    s->app.show_hud = true;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&s->pad);
    s->last_fps_tick = armGetSystemTick();
}

bool sessionUpdate(Session *s)
{
    padUpdate(&s->pad);
    u64 kDown = padGetButtonsDown(&s->pad);
    s->app.tick++;

    if (kDown & HidNpadButton_Plus) return false;
    if (kDown & HidNpadButton_X) s->app.fit_mode = !s->app.fit_mode;
    if (kDown & HidNpadButton_Y) s->app.show_hud = !s->app.show_hud;
    if (kDown & HidNpadButton_L) sessionCycleFrame(s, -1);
    if (kDown & HidNpadButton_R) sessionCycleFrame(s, +1);

    switch (s->app.state) {
    case APP_STATE_SCAN:
        sessionHandleScan(s);
        break;
    case APP_STATE_STREAMING:
        sessionHandleStreaming(s);
        break;
    case APP_STATE_ERROR:
        if (kDown & HidNpadButton_B) {
            sessionStopStream(s);
            uvcClose(&s->dev);
            sessionStartScan(s);
        }
        break;
    }
    return true;
}

void sessionExit(Session *s)
{
    sessionStopStream(s);
    uvcClose(&s->dev);
}

/*
 * session_fps.c - 帧率管理：L/R 切换、低帧率自动降级
 */
#include "session_fps.h"

#define DOWNGRADE_MAX 120   /* 连续低帧率帧数后降级 */

/* 帧是否支持指定 fps */
static bool frameSupportsFps(const UvcFrame *f, u32 fps)
{
    if (f->fps_continuous) return true;
    for (u8 i = 0; i < f->fps_count; i++)
        if (f->fps_options[i] == fps) return true;
    return false;
}

/* 用指定帧重新打开视频流并刷新界面信息（供本模块复用） */
static Result sessionRestartWithFrame(Session *s, UvcFrame *f)
{
    streamClose(&s->stream);
    decodeFree(&s->df);

    Result rc = streamOpen(&s->stream, &s->dev, f);
    if (R_SUCCEEDED(rc)) rc = streamStart(&s->stream);
    if (R_FAILED(rc)) return rc;

    s->cur_frame_idx = (u32)(f - s->dev.frames);
    s->app.frames_decoded = 0;
    s->app.frames_dropped = 0;
    s->app.bytes_total = 0;
    s->app.fourcc = f->fourcc;
    s->app.target_fps = f->fps ? f->fps : 30;
    s->app.src_w = f->width;
    s->app.src_h = f->height;
    s->app.frame_interval = f->fps ? 10000000u / f->fps : f->frame_interval;
    return 0;
}

void sessionMaybeDowngrade(Session *s)
{
    if (s->app.target_fps < 50) return;
    if (s->app.fps >= 40) { s->downgrade_cnt = 0; return; }
    if (++s->downgrade_cnt < DOWNGRADE_MAX) return;
    s->downgrade_cnt = 0;

    UvcFrame *cur = &s->dev.frames[s->cur_frame_idx];
    for (u32 i = 0; i < s->dev.num_frames; i++) {
        UvcFrame *f = &s->dev.frames[i];
        if (f->fourcc != cur->fourcc) continue;
        if (f->width != cur->width || f->height != cur->height) continue;
        if (!frameSupportsFps(f, 30)) continue;
        f->fps = 30;
        if (R_SUCCEEDED(sessionRestartWithFrame(s, f))) return;
    }
}

void sessionCycleFrame(Session *s, int dir)
{
    if (s->app.state != APP_STATE_STREAMING) return;
    if (s->dev.num_frames < 2) return;

    u32 cur = s->cur_frame_idx;
    u32 fourcc = s->dev.frames[cur].fourcc;
    for (u32 step = 1; step <= s->dev.num_frames; step++) {
        u32 n = (cur + (u32)(dir * (int)step) + s->dev.num_frames)
                % s->dev.num_frames;
        if (s->dev.frames[n].fourcc != fourcc) continue;
        if (R_SUCCEEDED(sessionRestartWithFrame(s, &s->dev.frames[n])))
            return;
        sessionRestartWithFrame(s, &s->dev.frames[cur]);  /* 回退当前 */
        return;
    }
}

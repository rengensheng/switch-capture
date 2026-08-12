/*
 * ui.c - 界面绘制：等待页动画、播放 HUD、错误页
 */
#include <string.h>
#include <stdio.h>
#include "ui.h"
#include "render.h"

/* 8 方向单位向量（定点 256 倍） */
static const int SPIN_COS[8] = { 256, 181, 0, -181, -256, -181, 0, 181 };
static const int SPIN_SIN[8] = { 0, 181, 256, 181, 0, -181, -256, -181 };

/* 旋转指示器：8 个点绕 (cx,cy) 匀速转动，t 为帧号 */
static void drawSpinner(int cx, int cy, int radius, u64 t)
{
    int step = (int)(t / 3) & 7;
    for (int i = 0; i < 8; i++) {
        int idx = (i + step) & 7;
        int px = cx + radius * SPIN_COS[idx] / 320;
        int py = cy + radius * SPIN_SIN[idx] / 320;
        int size = 8 + (i & 1) * 4;
        renderFillRect(px - size / 2, py - size / 2, size, size,
                       i == 0 ? COL_ACCENT : COL_DIM);
    }
}

/* 呼吸：三角波，返回 120..216 变化的 alpha */
static int breathe(u64 t)
{
    int phase = (int)(t % 64);
    int v = phase < 32 ? phase : 64 - phase;
    return 120 + v * 3;
}

void uiDrawScan(const App *app, bool has_device)
{
    renderGradient(COL_GRAD_TOP, COL_GRAD_BOT);
    int cy = FB_HEIGHT / 2;

    /* 标题区 */
    renderTextCentered(cy - 150, 3, COL_ACCENT, APP_TITLE);
    renderTextCentered(cy - 96, 1, COL_DIM, "USB VIDEO CLASS CAPTURE PLAYER");

    /* 中央旋转指示器 + 状态文字（带呼吸光带） */
    drawSpinner(FB_WIDTH / 2, cy - 20, 48, app->tick);
    renderTextCentered(cy + 60, 2,
                       has_device ? COL_OK : COL_TEXT,
                       has_device ? "设备已就绪，正在启动..." : "等待采集卡接入...");
    renderFillRectAlpha(FB_WIDTH / 2 - 130, cy + 112, 260, 4,
                        RGBA8(0, 229, 255, (u32)breathe(app->tick)));

    /* 连接指引 */
    renderTextCentered(cy + 158, 1, COL_DIM,
                       "请将 HDMI 采集卡插入 Switch 底座 USB 接口");
    renderTextCentered(cy + 184, 1, COL_DIM,
                       "支持 MJPEG / YUYV 格式的 UVC 设备");

    /* 装饰框线 */
    renderFrameRect(40, 40, FB_WIDTH - 80, FB_HEIGHT - 80, COL_DIM);

    /* 底部按键提示 */
    renderTextCentered(FB_HEIGHT - 56, 1, COL_DIM, "PLUS  退出");
}

void uiDrawStreaming(const App *app)
{
    if (!app->show_hud) return;

    /* 顶部渐变遮罩 + 标题栏 */
    for (int y = 0; y < 64; y++)
        renderFillRectAlpha(0, y, FB_WIDTH, 1,
                            RGBA8(0, 0, 0, (u32)(210 - y * 3)));
    renderText(24, 18, 1, COL_ACCENT, "%s", APP_TITLE);
    renderText(186, 18, 1, COL_DIM, "|  %s  %s",
               app->device_name, app->format_name);

    /* 右上角 LIVE 呼吸指示灯 */
    int live = breathe(app->tick);
    renderFillRectAlpha(FB_WIDTH - 148, 19, 18, 18,
                        RGBA8(255, 82, 82, (u32)live));
    renderFillRect(FB_WIDTH - 142, 25, 6, 6, COL_ERROR);
    renderText(FB_WIDTH - 124, 18, 1, COL_ERROR, "LIVE");

    /* 底部信息面板 */
    int panel_y = FB_HEIGHT - 92;
    renderFillRectAlpha(0, panel_y, FB_WIDTH, 92,
                        RGBA8(10, 16, 26, 240));
    renderFillRect(0, panel_y, FB_WIDTH, 3, COL_ACCENT);

    u32 t = app->target_fps ? app->target_fps : 60;
    u32 fps_col = app->fps >= t * 3 / 4 ? COL_OK :
                  app->fps >= t / 2     ? COL_WARN : COL_ERROR;
    renderText(28, panel_y + 14, 2, fps_col, "%d FPS", app->fps);
    if (app->target_fps)
        renderText(140, panel_y + 20, 1, COL_DIM, "目标 %d", app->target_fps);
    renderText(28, panel_y + 48, 1, COL_DIM,
               "%-5s  %ux%u", app->format_name, app->src_w, app->src_h);

    int x = 320;
    renderText(x, panel_y + 14, 1, COL_TEXT, "帧数   %u", app->frames_decoded);
    renderText(x, panel_y + 34, 1, COL_TEXT, "丢帧   %u", app->frames_dropped);
    renderText(x, panel_y + 54, 1, COL_TEXT, "数据   %llu KB",
               (unsigned long long)(app->bytes_total / 1024));

    int x2 = 560;
    renderText(x2, panel_y + 14, 1, COL_TEXT, "模式   %s",
               app->fit_mode == FIT_STRETCH ? "全屏拉伸" : "等比缩放");
    if (app->frame_interval)
        renderText(x2, panel_y + 34, 1, COL_TEXT, "帧间隔 %u.%02u ms",
                   app->frame_interval / 10000,
                   (app->frame_interval / 100) % 100);

    /* 按键提示 */
    renderText(FB_WIDTH - 430, panel_y + 54, 1, COL_DIM,
               "X 模式  Y 信息  L/R 分辨率  PLUS 退出");
}

void uiDrawError(const App *app)
{
    renderGradient(COL_GRAD_TOP, COL_GRAD_BOT);
    int cy = FB_HEIGHT / 2;

    renderTextCentered(cy - 110, 3, COL_ERROR, "!!!");
    renderTextCentered(cy - 60, 2, COL_ERROR, "连接中断");
    renderTextCentered(cy - 10, 1, COL_TEXT, "%s", app->error_msg);
    renderTextCentered(cy + 40, 1, COL_DIM, "请检查采集卡与 USB 连接");
    renderTextCentered(FB_HEIGHT - 64, 1, COL_DIM, "B  返回搜索    PLUS  退出");
}
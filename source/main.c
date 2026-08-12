/*
 * main.c - Switch UVC 采集卡全屏播放器 入口
 * 组合：usbhs(UVC 采集) + simplegfx(全屏渲染)
 */
#include <switch.h>
#include "app.h"
#include "session.h"
#include "render.h"
#include "ui.h"

int main(int argc, char *argv[])
{
    Session sess;
    sessionInit(&sess);

    renderInit();
    uvcInit();

    while (appletMainLoop()) {
        if (!sessionUpdate(&sess)) break;

        u32 stride;
        renderBegin(&stride);

        switch (sess.app.state) {
        case APP_STATE_SCAN:
            uiDrawScan(&sess.app, sess.dev.active);
            break;
        case APP_STATE_STREAMING:
            renderVideo(sess.df.rgb, sess.df.w, sess.df.h, sess.app.fit_mode);
            uiDrawStreaming(&sess.app);
            break;
        case APP_STATE_ERROR:
            uiDrawError(&sess.app);
            break;
        }

        renderEnd();
    }

    sessionExit(&sess);
    uvcExit();
    renderExit();
    return 0;
}

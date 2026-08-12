/*
 * stream_ctrl.h - UVC 控制传输：SET_INTERFACE / probe / commit
 */
#pragma once
#include <switch.h>
#include "stream.h"

/* 选择 alt setting（标准 SET_INTERFACE 请求） */
Result streamSetInterface(UvcStream *s);
/* probe/commit：与设备协商格式并提交，成功时可能调整 s->frame_buf_size */
Result streamNegotiate(UvcStream *s);
/* 打开输入端点（透传设备原始描述符） */
Result streamOpenEp(UvcStream *s);

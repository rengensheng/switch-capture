/*
 * vs.h - UVC VideoStreaming 描述符解析
 */
#pragma once
#include <switch.h>
#include "uvc.h"

/* 解析完整配置描述符，填充 dev->frames / dev->vs_ifnum */
void vsParseConfigDesc(const u8 *cfg, u32 len, UvcDevice *dev);
/* 通过控制传输获取完整配置描述符 */
Result vsGetConfigDesc(UsbHsClientIfSession *ifs, u8 *buf, u32 *out_len);

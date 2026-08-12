# Switch UVC Capture Player

在 Nintendo Switch 上运行的 homebrew 应用：**通过 USB 连接 HDMI 采集卡（UVC 设备），获取视频画面并全屏投放显示**，**支持 60fps**。

基于 devkitA64 + libnx 构建，源码结构参考 `switch-examples-master`：
- `usb/usbhs` — USB 主机模式：设备发现、接口 acquire、控制传输、端点异步读取
- `graphics/simplegfx` — Framebuffer API 全屏软件渲染

## 功能

- ✅ 自动发现 UVC 采集设备（USB Video Class，VideoStreaming 接口）
- ✅ 解析 VS 描述符：自动枚举格式/分辨率/**完整帧率列表**（MJPEG、YUYV/YUY2）
- ✅ **60fps 协商**：优先 MJPEG 720p@60，probe 精确请求帧间隔；解码用 **libjpeg-turbo（NEON 加速）**
- ✅ UVC probe/commit 协商（42/34/26 字节自动兼容）
- ✅ 异步多缓冲读取视频流，UVC 帧头解析（SOF/EOF/Error 位）
- ✅ 全屏投放：等比缩放（信箱） / 拉伸全屏两种模式
- ✅ 精美界面：等待页动画、呼吸光效、实时 HUD（实际 FPS / 目标 FPS / 丢帧 / 数据量）
- ✅ **L/R 切换分辨率/帧率**；**60fps 跑不动时自动降级到 30fps**（同分辨率）
- ✅ 断连检测与错误恢复

## 按键

| 按键 | 功能 |
|------|------|
| `PLUS` | 退出应用 |
| `X` | 切换 等比缩放 / 全屏拉伸 |
| `Y` | 显示 / 隐藏信息 HUD |
| `L` / `R` | 循环切换分辨率/帧率（同一格式内） |
| `B`（错误页） | 返回重新搜索设备 |

## 硬件要求

- Nintendo Switch（自制固件 + hbmenu，**底座模式**）
- 免驱 USB 采集卡：支持 UVC 协议、**Bulk 传输** 的采集卡兼容性最好
  （如 MS2109/MS2130 等常见 HDMI 采集棒）；支持 60fps 的卡请选 60 帧模式
- 采集卡插入 **底座 USB 口**，HDMI 输入接信号源

## 编译

需要 devkitPro（devkitA64 + libnx）+ **libjpeg-turbo**：

```bash
export DEVKITPRO=/opt/devkitpro
export DEVKITA64=/opt/devkitpro/devkitA64
# 首次需安装 JPEG 加速库（devkitPro pacman）
/opt/devkitpro/pacman/bin/pacman -S switch-libjpeg-turbo
make
```

产物：`switch-capture.nro`，拷贝到 Switch 的 `switch/` 目录即可。

## 60fps 说明

- 采集帧率在连接时自动协商：优先请求 **MJPEG 720p @ 60fps**（`dwFrameInterval=166666`）
- 解码使用 libjpeg-turbo 的 NEON 优化 + `JDCT_FASTEST`，720p JPEG 单帧约 8~15ms
- 若主机性能不足（HUD 实际 FPS 长期低于目标的 3/4），会自动降级到同分辨率 30fps，
  也可用 `L/R` 手动切换其它分辨率/帧率组合
- YUYV 等无压缩格式带宽大，60fps 下建议优先 MJPEG

## 项目结构

```
switch-capture/
├── Makefile
├── README.md
├── include/
│   └── font5x7.h       # 5x7 位图字体（Adafruit GFX，公有领域）
└── source/
    ├── main.c          # 入口与主循环
    ├── app.h           # 常量 / 颜色 / 应用状态
    ├── session.c/h     # 会话状态机（扫描→播放→错误恢复）
    ├── session_fps.c/h # 帧率管理：L/R 切换、低帧率自动降级
    ├── uvc.c/h         # UVC 设备发现、acquire、格式/帧率选择
    ├── vs.c/h          # VideoStreaming 描述符解析（含帧率列表）
    ├── stream.c/h      # 流读取：异步传输、帧组装、断连检测
    ├── stream_ctrl.c/h # UVC 控制传输：SET_INTERFACE、probe/commit
    ├── decode.c/h      # MJPEG(libjpeg-turbo) / YUYV 解码
    ├── render.c/h      # Framebuffer 渲染、缩放、字体
    └── ui.c/h          # 界面：等待页 / HUD / 错误页
```

## 说明

- UVC 控制传输使用标准协议（VS_PROBE_CONTROL / VS_COMMIT_CONTROL）
- 视频读取使用 `usbHsEpPostBufferAsync` 多缓冲流水线（单次读取=单 URB，无数据丢失）
- 纯 CPU 渲染：720p60 MJPEG 在 Switch 上通常可达 50–60 FPS（取决于采集卡码率）
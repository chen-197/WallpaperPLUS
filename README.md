# Wallpaper PLUS

`Wallpaper PLUS` 是一个面向 Linux 桌面的壁纸项目，当前主要针对 KDE Plasma 场景工作。

当前项目只把 KDE Plasma 作为正式支持目标；未来会逐步补齐更多桌面环境与显示协议路径。

项目采用前后端分离架构：

- `wallpaperplusd`：后端守护进程，负责启动壁纸宿主、同步配置、处理暂停逻辑。
- `wallpaperplus-config`：配置器，负责选择媒体、生成代理视频、调整视觉参数并通过本地 IPC 下发配置。

当前最稳定的工作路径是 Plasma 壁纸插件模式：`wallpaperplusd` 会把 `org.wallpaperplus` 安装到当前用户的 Plasma 壁纸目录，并通过 D-Bus 把配置写入 `plasmashell`。

## 功能

- 本地图片和视频壁纸
- Plasma 壁纸插件自动安装与切换
- 视频代理转码
  将高码率或兼容性差的视频转成低功耗 H.264 MP4，减少直接播放原始素材的风险
- 默认启用硬件解码优先级
  当前会根据 GPU 厂商默认设置 `QT_FFMPEG_DECODING_HW_DEVICE_TYPES`，也可通过环境变量手动覆盖
- 最大化窗口暂停视频
  检测到桌面被最大化窗口覆盖时暂停播放，恢复后继续播放，尽量避免闪屏
- 系统状态叠加
  可在壁纸上显示 CPU / GPU / RAM / 磁盘信息
- 主题化视觉参数
  包括 `content mode`、填充方式、强调色、动效强度、遮罩强度、时钟开关
## 目录结构

- `src/backend/`
  后端入口与本地 IPC 服务
- `src/frontend/`
  Qt Widgets 配置器
- `src/platform/plasma/`
  Plasma 壁纸 QML
- `src/platform/kwin/`
  KWin 全屏/最大化监控脚本
- `src/platform/`
  Plasma 控制器与 KWin 集成
- `src/shared/`
  配置模型、配置存储、GPU/硬解设置、系统状态采样

## 依赖

构建依赖：

- Qt 6
  `core`, `gui`, `qml`, `quick`, `widgets`, `network`, `multimedia`, `dbus`
- `qmake6`
- `make`
- `pkg-config`
- `KF6WindowSystem`
- `ffmpeg`
- `ffprobe`

运行环境：

- KDE Plasma 6
  当前优先支持
- `plasmashell`
- `qdbus6`
- `ffmpeg` / `ffprobe`

## 构建

```bash
cd WallpaperPLUS
qmake6 WallpaperPLUS.pro
make -j"$(nproc)"
```

生成的可执行文件：

- `bin/wallpaperplusd`
- `bin/wallpaperplus-config`

## 使用

先启动后端：

```bash
./bin/wallpaperplusd
```

再启动配置器：

```bash
./bin/wallpaperplus-config
```

在 Plasma 会话中，后端会优先尝试：

1. 安装并启用 `org.wallpaperplus` 壁纸插件
2. 把配置写入当前桌面
3. 安装 KWin 监控脚本，用于控制最大化/全屏时的视频暂停

当前没有非 Plasma 后备实现。

## 配置文件

配置器与后端各自维护一份 JSON 配置：

- `~/.config/wallpaperplus-config/wallpaperplus.json`
- `~/.config/wallpaperplusd/wallpaperplus.json`

常见字段：

- `mediaSource`
- `proxyMediaSource`
- `preferVideoProxy`
- `contentMode`
- `fillMode`
- `accentColor`
- `motionIntensity`
- `overlayOpacity`
- `showClock`
- `showDebugOverlay`
- `showSystemStats`

## 视频代理

当启用“视频优先使用低功耗代理”时，配置器会：

1. 读取原始视频
2. 用 `ffmpeg` 转成 H.264 / `yuv420p` / 30fps 的 MP4
3. 存到：

```bash
~/.cache/wallpaperplus-config/video-proxy/
```

当前代理生成规则：

- `libx264`
- `fps=30`
- 无音频
- `-preset superfast`
- `-tune fastdecode`
- `-bf 0`

配置器会检查代理是否可被 `ffprobe` 正常读取。0 字节或损坏代理会被自动删除并重新生成。

当前项目对“低功耗代理切换”的处理偏保守：

- 配置切换本身会被保存并下发
- 但在部分 Plasma 会话里，代理开关切换后的画面恢复仍然不够稳定
- 当前建议是在切换 `preferVideoProxy` 后手动执行一次 `Reload Plasma Shell`

## Plasma 行为

当前 Plasma 壁纸 QML 具备这些行为：

- 视频启用时显示 `VideoOutput`
- 图片启用时显示 `Image`
- 没有媒体时显示内置渐变背景
- 最大化窗口覆盖桌面时暂停视频
- 暂停时保留最后一帧，不主动清空播放源
- 恢复后继续播放
- 视频模式下默认关闭额外 Aurora 氛围动画层，以减少桌面常驻合成开销

## 性能策略

当前实现已经做了几项面向常驻桌面的性能收敛：

- 只有播放源变化时才重建 Plasma 壁纸实例
- 普通样式和开关更新只走轻量配置下发
- 视频模式下不再叠加常驻氛围 glow 动画
- 系统资源面板只有采样结果变化时才重新写入 Plasma 配置
- 配置器会跳过完全重复的 `Apply`
- 配置器会显式标识“待应用改动”，避免预览变化被误认为已触发后台更新

## 诊断参数

`wallpaperplusd` 支持几个诊断开关：

```bash
./bin/wallpaperplusd --disable-video
./bin/wallpaperplusd --disable-animations
./bin/wallpaperplusd --solid-background
./bin/wallpaperplusd --solid-background --solid-color '#09111f'
```

适合排查：

- 是视频解码问题还是 QML 场景问题
- 是连续重绘问题还是媒体输出问题
- 是素材问题还是宿主问题

## 已知问题

- Plasma 内部的 Qt Multimedia / FFmpeg / VAAPI 路径可能出现 `vaExportSurfaceHandle failed`
  这类问题通常不是配置器逻辑错误，而是 `plasmashell` 自身的视频帧导出失败
- KWin 监控脚本在某些环境下可能没有成功装载
## 当前建议

- KDE Plasma 下优先使用 Plasma 插件模式
- 视频素材优先启用代理模式
- 低功耗代理开关切换后，建议手动执行一次 `Reload Plasma Shell`
- 如果出现“视频文件无法打开”，先检查代理文件是否损坏：

```bash
ffprobe ~/.cache/wallpaperplus-config/video-proxy/<file>.mp4
```

- 如果出现“已播放但不出画面”，优先检查 `journalctl --user` 中是否有：

```text
vaExportSurfaceHandle failed
```

- 如果需要覆盖默认硬解策略，可显式设置：

```bash
export WALLPAPERPLUS_HW_DEVICE_TYPES=vaapi,cuda
```

或留空该变量以回到项目默认行为。

更完整的排查步骤见 `TROUBLESHOOTING.md`。

## 后续可做

- 把 KWin 全屏/最大化检测从“近似规则”收紧成更精确的屏幕覆盖判定
- 给 Plasma 插件增加独立配置页
- 扩展到更多桌面环境
- 加入更明确的日志级别与诊断模式

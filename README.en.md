# Wallpaper PLUS

`Wallpaper PLUS` is a Linux wallpaper project currently optimized for KDE Plasma.

At the moment, KDE Plasma is the only officially supported desktop target. Support for more desktop environments and display paths is planned for future versions.

The project is split into two processes:

- `wallpaperplusd`: backend daemon responsible for wallpaper hosting, config sync, and playback suspension logic
- `wallpaperplus-config`: configuration tool responsible for media selection, proxy generation, visual tuning, and IPC config delivery

The most stable path right now is Plasma wallpaper plugin mode. `wallpaperplusd` installs `org.wallpaperplus` into the current user's Plasma wallpaper directory and updates `plasmashell` over D-Bus.

## Features

- Local image and video wallpapers
- Automatic Plasma wallpaper plugin install and activation
- Video proxy transcoding to H.264 MP4
- Hardware decode enabled by default
  The project currently derives a default `QT_FFMPEG_DECODING_HW_DEVICE_TYPES` order from the active GPU vendor, while still allowing manual overrides
- Pause on maximized windows while keeping the last frame visible
- System stats overlay
- Theme controls for mode, fill mode, accent color, motion, overlay, and clock

## Layout

- `src/backend/`: backend entrypoint and IPC service
- `src/frontend/`: Qt Widgets configuration app
- `src/platform/plasma/`: Plasma wallpaper QML
- `src/platform/kwin/`: KWin fullscreen/maximized monitor script
- `src/platform/`: Plasma controller and KWin integration
- `src/shared/`: config model, config storage, GPU decode setup, system stats

## Dependencies

Build:

- Qt 6
- `qmake6`
- `make`
- `pkg-config`
- `KF6WindowSystem`
- `ffmpeg`
- `ffprobe`

Runtime:

- KDE Plasma 6
- `plasmashell`
- `qdbus6`
- `ffmpeg` / `ffprobe`

## Build

```bash
cd WallpaperPLUS
qmake6 WallpaperPLUS.pro
make -j"$(nproc)"
```

Outputs:

- `bin/wallpaperplusd`
- `bin/wallpaperplus-config`

## Run

Start the backend:

```bash
./bin/wallpaperplusd
```

Start the config app:

```bash
./bin/wallpaperplus-config
```

In Plasma sessions the backend will try to:

1. install and enable `org.wallpaperplus`
2. write wallpaper config into the current desktops
3. install the KWin monitor script used for playback suspension

There is currently no non-Plasma fallback implementation.

## Config Files

- `~/.config/wallpaperplus-config/wallpaperplus.json`
- `~/.config/wallpaperplusd/wallpaperplus.json`

Main fields:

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

## Video Proxy

When proxy mode is enabled, the config app:

1. reads the original video
2. transcodes it to H.264 / `yuv420p` / 30fps MP4
3. stores it in:

```bash
~/.cache/wallpaperplus-config/video-proxy/
```

Current proxy profile:

- `libx264`
- `fps=30`
- no audio
- `-preset superfast`
- `-tune fastdecode`
- `-bf 0`

The app validates generated proxies with `ffprobe`. Zero-byte or broken proxies are removed and regenerated automatically.

Current proxy switching behavior is intentionally conservative:

- proxy preference changes are saved and applied
- but some Plasma sessions still do not recover reliably after toggling `preferVideoProxy`
- for now, the recommended path is to run `Reload Plasma Shell` after changing the proxy toggle

## Plasma Behavior

- `VideoOutput` is used for video wallpapers
- `Image` is used for still wallpapers
- a built-in gradient is shown when no media is configured
- video pauses when a maximized window covers the desktop
- pausing keeps the last frame instead of clearing playback
- playback resumes when the desktop becomes visible again
- video mode disables the extra Aurora glow layers to reduce steady-state compositing cost

## Performance Notes

The current implementation already includes a few steady-state optimizations:

- Plasma wallpaper recreation only happens when the effective media source changes
- style and toggle updates use lightweight config pushes instead of full wallpaper recreation
- video mode no longer runs the ambient glow animation layers
- system stats are only pushed when sampled values actually change
- repeated identical `Apply` actions are skipped
- the config UI explicitly marks pending changes so preview updates are not confused with backend updates

## Diagnostic Flags

```bash
./bin/wallpaperplusd --disable-video
./bin/wallpaperplusd --disable-animations
./bin/wallpaperplusd --solid-background
./bin/wallpaperplusd --solid-background --solid-color '#09111f'
```

Useful for isolating:

- decode failures vs QML scene failures
- redraw issues vs media output issues
- asset problems vs host problems

## Known Issues

- Plasma's Qt Multimedia / FFmpeg / VAAPI path may fail with `vaExportSurfaceHandle failed`
- the KWin monitor script may fail to load in some environments
See TROUBLESHOOTING.md for focused debugging steps.

## Current Recommendations

- prefer Plasma plugin mode on KDE Plasma
- prefer proxy mode for heavier or less compatible videos
- after toggling the low-power proxy option, manually run `Reload Plasma Shell`
- if needed, override the default hardware-decode preference with:

```bash
export WALLPAPERPLUS_HW_DEVICE_TYPES=vaapi,cuda
```

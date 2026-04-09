# Troubleshooting

## 1. Video File Cannot Be Opened

Symptoms:

- Plasma logs show `Could not open media`
- FFmpeg reports `Invalid data found when processing input`
- the wallpaper switches to a proxy file and then fails

Check the configured proxy:

```bash
ls -lh ~/.cache/wallpaperplus-config/video-proxy
ffprobe ~/.cache/wallpaperplus-config/video-proxy/<file>.mp4
```

Common cause:

- a broken or zero-byte proxy file was generated and then reused

Fix:

```bash
rm -f ~/.cache/wallpaperplus-config/video-proxy/<file>.mp4
```

Then apply the config again so a fresh proxy is generated.

## 2. Video Starts But Nothing Is Visible

Symptoms:

- logs show `playbackState=1`
- logs show `mediaStatus=5`
- the desktop still does not display video

Check `journalctl --user`:

```bash
journalctl --user --since '10 minutes ago' --no-pager | rg 'WallpaperPLUS|vaExportSurfaceHandle|Could not open media'
```

If you see:

```text
vaExportSurfaceHandle failed
```

the issue is usually inside `plasmashell`'s Qt / FFmpeg / VAAPI pipeline rather than the Wallpaper PLUS playback state logic.

If needed, override the default hardware decode order explicitly:

```bash
export WALLPAPERPLUS_HW_DEVICE_TYPES=vaapi,cuda
```

Then restart `wallpaperplusd` or reload Plasma shell so the new environment is applied.

## 3. Maximized Window Does Not Pause Playback

Expected current behavior:

- maximized window covering the desktop pauses video
- paused video keeps the last frame visible
- restoring the desktop resumes playback

Files involved:

- WallpaperPlusPlasmaMain.qml
- main.js

If this stops working, verify that the installed copies under:

- `~/.local/share/plasma/wallpapers/org.wallpaperplus/`
- `~/.local/share/kwin/scripts/wallpaperplusfullscreenmonitor/`

match the source tree.

## 4. Plasma Plugin Loads But Does Not Reflect New Source Changes

The source tree and the installed Plasma plugin can drift apart.

Relevant installed paths:

- `~/.local/share/plasma/wallpapers/org.wallpaperplus/contents/ui/main.qml`
- `~/.local/share/plasma/wallpapers/org.wallpaperplus/metadata.json`

Reload the live wallpaper:

```bash
qdbus6 org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript \
'const allDesktops = desktops(); for (const desktop of allDesktops) { if (desktop.wallpaperPlugin === "org.wallpaperplus") { desktop.reloadConfig(); } }'
```

Or restart Plasma shell:

```bash
systemctl --user restart plasma-plasmashell.service
```

If the changed source is the result of toggling low-power proxy mode, prefer restarting Plasma shell instead of relying on a live switch.

## 5. KWin Monitor Script Does Not Load

Symptoms:

- logs show `No plugin with the specified id: "wallpaperplusfullscreenmonitor"`

Installed script path:

- `~/.local/share/kwin/scripts/wallpaperplusfullscreenmonitor/`

The current app tries to install and reload this script, but some setups still reject it.

## 6. Reboot / Restart Leaves Old Backend State Around

The config app's "reload Plasma shell" path now terminates `wallpaperplusd` before restarting `plasmashell`.

Relevant code:

- configwindow.cpp

If needed, kill the backend manually:

```bash
pkill -x wallpaperplusd
```

Then start it again:

```bash
./bin/wallpaperplusd
```

Recent versions keep retrying Plasma wallpaper activation after shell restart, but a manual backend restart is still a useful recovery path when the session was left in a bad state.

## 7. Useful Commands

Inspect recent user-session logs:

```bash
journalctl --user --since '10 minutes ago' --no-pager | rg 'WallpaperPLUS|wallpaperplus|vaExportSurfaceHandle|Could not open media'
```

Validate a proxy file:

```bash
ffprobe -v error -show_format -show_streams ~/.cache/wallpaperplus-config/video-proxy/<file>.mp4
```

Run backend in diagnostic mode:

```bash
./bin/wallpaperplusd --disable-video
./bin/wallpaperplusd --disable-animations
./bin/wallpaperplusd --solid-background
```

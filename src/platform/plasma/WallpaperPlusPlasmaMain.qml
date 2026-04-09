import QtQuick
import QtMultimedia
import org.kde.plasma.plasmoid
import org.kde.plasma.wallpapers.image as PlasmaWallpaper
import org.kde.kwindowsystem

WallpaperItem {
    id: root

    readonly property string directMediaSource: root.configuration.MediaSource || ""
    readonly property string proxyMediaSource: root.configuration.ProxyMediaSource || ""
    readonly property bool preferVideoProxy: root.configuration.PreferVideoProxy === true
    readonly property string mediaSource: effectiveConfiguredSource()
    readonly property string mediaKind: detectMediaKind(mediaSource)
    property string playbackStatusText: ""
    readonly property bool debugOverlayVisible: root.configuration.ShowDebugOverlay === true
    readonly property bool systemStatsVisible: root.configuration.ShowSystemStats === true
    readonly property string contentMode: root.configuration.ContentMode || "hybrid"
    readonly property string fillMode: root.configuration.FillMode || "crop"
    readonly property string accentColor: root.configuration.AccentColor || "#38bdf8"
    readonly property int motionIntensity: root.configuration.MotionIntensity || 60
    readonly property int overlayOpacity: root.configuration.OverlayOpacity || 35
    readonly property bool showClock: root.configuration.ShowClock !== false
    readonly property string cpuStat: root.configuration.CpuStat || "CPU --"
    readonly property string gpuStat: root.configuration.GpuStat || "GPU --"
    readonly property string ramStat: root.configuration.RamStat || "RAM --"
    readonly property string diskStat: root.configuration.DiskStat || "Disk --"
    readonly property rect desktopRect: Window.window
        ? Qt.rect(Window.window.x, Window.window.y, Window.window.width, Window.window.height)
        : Qt.rect(0, 0, 0, 0)
    readonly property bool suspendVideoPlayback: root.configuration.SuspendVideoPlayback === true
    readonly property bool monitorSuspended: activeWindowMonitor.count > 0 && !KWindowSystem.showingDesktop

    readonly property bool hasMedia: mediaSource.length > 0
    readonly property bool hasImage: hasMedia && mediaKind === "image"
    readonly property bool hasVideo: hasMedia && mediaKind === "video"
    readonly property bool stillEnabled: contentMode === "still"
    readonly property bool videoEnabled: hasVideo && contentMode !== "ambient"
    readonly property bool videoPlaybackAllowed: videoEnabled && !suspendVideoPlayback && !monitorSuspended
    readonly property bool imageEnabled: hasImage && !videoEnabled
    readonly property bool ambientEnabled: contentMode === "ambient" || (contentMode === "hybrid" && imageEnabled)
    readonly property real motionFactor: Math.max(0.25, motionIntensity / 100.0)
    readonly property real overlayFactor: Math.max(0.0, Math.min(1.0, overlayOpacity / 100.0))
    readonly property real sceneOverlayStrength: (videoEnabled || stillEnabled) ? 0.0 : (0.55 + overlayFactor * 0.35)

    function detectMediaKind(path) {
        const lower = (path || "").toLowerCase();
        if (!lower.length) return "none";
        if (lower.match(/\.(jpg|jpeg|png|webp|bmp|gif|avif|svg)(\?.*)?$/)) return "image";
        if (lower.match(/\.(mp4|webm|mkv|avi|mov|m4v|wmv|mpg|mpeg)(\?.*)?$/)) return "video";
        return "video";
    }

    function normalizeSource(path) {
        if (!path || !path.length) return "";
        if (path.indexOf("://") >= 0) return path;
        if (path.startsWith("/")) return "file://" + encodeURI(path);
        return path;
    }

    function effectiveConfiguredSource() {
        const selected = preferVideoProxy && proxyMediaSource.length
            ? proxyMediaSource
            : directMediaSource
        return normalizeSource(selected)
    }

    function prettySource(path) {
        if (!path || !path.length) return "";
        try {
            return decodeURI(path);
        } catch (error) {
            return path;
        }
    }

    function logPlaybackState(reason) {
        console.log(
            "[WallpaperPLUS]",
            reason,
            "mediaSource=" + prettySource(mediaSource),
            "mediaKind=" + mediaKind,
            "contentMode=" + contentMode,
            "videoEnabled=" + videoEnabled,
            "suspendVideoPlayback=" + suspendVideoPlayback,
            "monitorSuspended=" + monitorSuspended,
            "monitorCount=" + activeWindowMonitor.count,
            "videoPlaybackAllowed=" + videoPlaybackAllowed,
            "playbackState=" + player.playbackState,
            "mediaStatus=" + player.mediaStatus,
            "error=" + player.error,
            "errorString=" + player.errorString
        )
    }

    PlasmaWallpaper.MaximizedWindowMonitor {
        id: activeWindowMonitor
        regionGeometry: root.desktopRect
    }

    MediaPlayer {
        id: player
        source: root.videoEnabled ? root.mediaSource : ""
        loops: MediaPlayer.Infinite
        autoPlay: false
        audioOutput: AudioOutput { volume: 0; muted: true }
        videoOutput: videoOutput
        onSourceChanged: root.logPlaybackState("sourceChanged")
        onPlaybackStateChanged: root.logPlaybackState("playbackStateChanged")
        onMediaStatusChanged: {
            root.logPlaybackState("mediaStatusChanged")
            if ((player.mediaStatus === MediaPlayer.LoadedMedia
                    || player.mediaStatus === MediaPlayer.BufferedMedia)
                    && root.videoPlaybackAllowed
                    && player.playbackState !== MediaPlayer.PlayingState) {
                player.play()
            }
        }
        onErrorOccurred: function(error, errorString) {
            root.playbackStatusText = errorString && errorString.length
                ? errorString
                : ("Video error: " + error)
            root.logPlaybackState("errorOccurred")
        }
    }

    VideoOutput {
        id: videoOutput
        anchors.fill: parent
        fillMode: root.fillMode === "contain"
            ? VideoOutput.PreserveAspectFit
            : (root.fillMode === "stretch" ? VideoOutput.Stretch : VideoOutput.PreserveAspectCrop)
        visible: root.videoEnabled
    }

    function syncVideoPlaybackState() {
        if (!videoEnabled) {
            player.stop()
            return
        }

        if (videoPlaybackAllowed) {
            player.play()
            return
        }

        player.pause()
    }

    onMediaSourceChanged: {
        logPlaybackState("mediaSourceChanged")
        syncVideoPlaybackState()
    }
    onVideoEnabledChanged: {
        logPlaybackState("videoEnabledChanged")
        syncVideoPlaybackState()
    }
    onSuspendVideoPlaybackChanged: {
        logPlaybackState("suspendVideoPlaybackChanged")
        syncVideoPlaybackState()
    }
    onMonitorSuspendedChanged: {
        logPlaybackState("monitorSuspendedChanged")
        syncVideoPlaybackState()
    }
    onVideoPlaybackAllowedChanged: {
        logPlaybackState("videoPlaybackAllowedChanged")
        syncVideoPlaybackState()
    }
    Component.onCompleted: {
        logPlaybackState("componentCompleted")
        syncVideoPlaybackState()
    }

    Image {
        anchors.fill: parent
        source: root.imageEnabled ? root.mediaSource : ""
        fillMode: root.fillMode === "contain"
            ? Image.PreserveAspectFit
            : (root.fillMode === "stretch" ? Image.Stretch : Image.PreserveAspectCrop)
        smooth: true
        asynchronous: true
        cache: true
        visible: root.imageEnabled
    }

    Rectangle {
        anchors.fill: parent
        visible: !root.videoEnabled && !root.imageEnabled
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#0f1729" }
            GradientStop { position: 0.4; color: "#13233f" }
            GradientStop { position: 1.0; color: "#04101a" }
        }
    }

    Rectangle {
        id: ambientPrimaryGlow
        width: parent.width * 0.7
        height: width
        radius: width / 2
        color: root.accentColor
        opacity: root.videoEnabled ? 0.05 * root.overlayFactor : (root.imageEnabled ? 0.09 * root.overlayFactor : 0.16 * root.overlayFactor)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        x: pulsePhase * 60 * root.motionFactor
        y: -pulsePhase * 34 * root.motionFactor
        visible: root.ambientEnabled

        SequentialAnimation on scale {
            running: root.ambientEnabled
            loops: Animation.Infinite
            NumberAnimation { from: 0.92; to: 1.08; duration: 6000 / root.motionFactor; easing.type: Easing.InOutQuad }
            NumberAnimation { from: 1.08; to: 0.92; duration: 6000 / root.motionFactor; easing.type: Easing.InOutQuad }
        }
    }

    Rectangle {
        id: ambientSecondaryGlow
        width: parent.width * 0.42
        height: width
        radius: width / 2
        color: Qt.lighter(root.accentColor, 1.35)
        opacity: root.videoEnabled ? 0.03 * root.overlayFactor : (root.imageEnabled ? 0.06 * root.overlayFactor : 0.10 * root.overlayFactor)
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: parent.width * 0.08
        anchors.bottomMargin: parent.height * 0.06
        visible: root.ambientEnabled

        SequentialAnimation on rotation {
            running: root.ambientEnabled
            loops: Animation.Infinite
            NumberAnimation { from: 0; to: 16; duration: 9000 / root.motionFactor; easing.type: Easing.InOutSine }
            NumberAnimation { from: 16; to: -12; duration: 9000 / root.motionFactor; easing.type: Easing.InOutSine }
            NumberAnimation { from: -12; to: 0; duration: 9000 / root.motionFactor; easing.type: Easing.InOutSine }
        }
    }

    property real pulsePhase: 0

    NumberAnimation on pulsePhase {
        running: root.ambientEnabled
        loops: Animation.Infinite
        from: -1
        to: 1
        duration: 10000 / root.motionFactor
        easing.type: Easing.InOutSine
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.tint("#030712", Qt.rgba(0, 0, 0, root.videoEnabled ? 0.0 : 0.28))
        opacity: root.sceneOverlayStrength
        visible: root.sceneOverlayStrength > 0
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 24
        height: playbackStatusText.length ? implicitHeight : 0
        radius: 12
        color: "#99111b"
        border.color: "#f87171"
        visible: playbackStatusText.length > 0
        implicitHeight: statusText.implicitHeight + 22

        Text {
            id: statusText
            anchors.fill: parent
            anchors.margins: 11
            text: playbackStatusText
            color: "#fee2e2"
            wrapMode: Text.Wrap
            font.pixelSize: 14
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 24
        width: Math.min(parent.width * 0.6, 760)
        height: debugOverlayVisible ? implicitHeight : 0
        radius: 12
        color: "#aa020617"
        border.color: "#334155"
        visible: debugOverlayVisible
        implicitHeight: debugText.implicitHeight + 20

        Text {
            id: debugText
            anchors.fill: parent
            anchors.margins: 10
            color: "#cbd5e1"
            wrapMode: Text.WrapAnywhere
            font.pixelSize: 13
            text: "kind=" + mediaKind
                + "\nvideoEnabled=" + videoEnabled
                + "\nsource=" + prettySource(mediaSource)
                + "\nhwPref=" + (root.configuration.HwDecodePref || "unset")
                + "\nplaybackState=" + player.playbackState
                + "\nmediaStatus=" + player.mediaStatus
                + "\nerror=" + player.error
                + "\nerrorString=" + player.errorString
        }
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 24
        width: Math.min(parent.width * 0.34, 380)
        height: systemStatsVisible ? implicitHeight : 0
        radius: 16
        color: "#aa020617"
        border.color: "#334155"
        visible: systemStatsVisible
        implicitHeight: statsColumn.implicitHeight + 24

        Column {
            id: statsColumn
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            Text {
                text: "SYSTEM"
                color: "#7dd3fc"
                font.pixelSize: 12
                font.bold: true
            }

            Text {
                text: cpuStat + "\n" + gpuStat + "\n" + ramStat + "\n" + diskStat
                color: "#e2e8f0"
                wrapMode: Text.Wrap
                font.pixelSize: 14
            }
        }
    }
}

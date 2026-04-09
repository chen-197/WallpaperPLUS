const ignoredPid = Number(readConfig("IgnoredPid", 0));

function publishState() {
    let fullscreen = false;

    if (workspace.activeWindow) {
        const activeWindow = workspace.activeWindow;
        fullscreen = activeWindow.fullScreen === true
            && !(ignoredPid > 0 && activeWindow.pid === ignoredPid);
    }

    callDBus(
        "org.wallpaperplusd",
        "/FullscreenMonitor",
        "org.wallpaperplus.FullscreenMonitor",
        "setFullscreenActive",
        fullscreen
    );
}

workspace.windowActivated.connect(publishState);
workspace.windowFullScreenChanged.connect(publishState);
workspace.windowRemoved.connect(publishState);

publishState();

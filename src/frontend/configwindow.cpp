#include "configwindow.h"

#include "../shared/ipcprotocol.h"
#include "../shared/hwdecodeconfig.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocalSocket>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStyle>
#include <QStyleOption>
#include <QThread>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

ConfigWindow::ConfigWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Wallpaper PLUS Studio"));
    resize(1200, 760);
    setMinimumSize(920, 620);
    setAutoFillBackground(false);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(18, 18, 18, 18);
    root->setSpacing(16);
    root->addWidget(createSidebar(), 0);

    auto *mainColumn = new QVBoxLayout;
    mainColumn->setSpacing(16);
    mainColumn->addWidget(createPreviewPanel(), 5);
    m_controlScroll = new QScrollArea(this);
    m_controlScroll->setWidget(createControlPanel());
    m_controlScroll->setWidgetResizable(true);
    m_controlScroll->setFrameShape(QFrame::NoFrame);
    m_controlScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_controlScroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; }"));
    mainColumn->addWidget(m_controlScroll, 4);
    root->addLayout(mainColumn, 1);

    setStyleSheet(QStringLiteral(
        "QWidget { color: #e5eef8; font-family: 'Noto Sans CJK SC'; }"
        "QFrame[panel='true'] { background: rgba(8, 16, 30, 220); border: 1px solid rgba(255,255,255,0.08); border-radius: 28px; }"
        "QLabel[eyebrow='true'] { color: #7dd3fc; font-size: 12px; letter-spacing: 2px; }"
        "QLabel[title='true'] { color: white; font-size: 30px; font-weight: 700; }"
        "QLabel[muted='true'] { color: #93a4bb; }"
        "QPushButton { background: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.10); border-radius: 14px; padding: 12px 18px; }"
        "QPushButton:hover { background: rgba(255,255,255,0.14); }"
        "QPushButton[primary='true'] { background: #f97316; color: #fff7ed; border: none; font-weight: 700; }"
        "QPushButton[primary='true']:hover { background: #fb923c; }"
        "QPushButton[preset='true'] { min-width: 24px; min-height: 24px; max-width: 24px; max-height: 24px; border-radius: 12px; border: 2px solid rgba(255,255,255,0.35); }"
        "QLineEdit, QComboBox { background: rgba(255,255,255,0.05); border: 1px solid rgba(255,255,255,0.10); border-radius: 14px; padding: 12px 14px; }"
        "QComboBox::drop-down { border: none; width: 28px; }"
        "QSlider::groove:horizontal { height: 6px; background: rgba(255,255,255,0.10); border-radius: 3px; }"
        "QSlider::handle:horizontal { width: 18px; margin: -6px 0; background: #f97316; border-radius: 9px; }"
        "QCheckBox { spacing: 10px; }"
        "QCheckBox::indicator { width: 20px; height: 20px; border-radius: 6px; border: 1px solid rgba(255,255,255,0.22); background: rgba(255,255,255,0.06); }"
        "QCheckBox::indicator:checked { background: #f97316; border-color: #f97316; }"
        "QFrame[modeCard='true'] { background: rgba(255,255,255,0.03); border: 1px solid rgba(255,255,255,0.08); border-radius: 20px; }"
        "QFrame[previewPanel='true'] { background: rgba(10,16,28,210); border: 1px solid rgba(255,255,255,0.06); border-radius: 34px; }"
        "QScrollBar:vertical { width: 10px; background: transparent; }"
        "QScrollBar::handle:vertical { background: rgba(255,255,255,0.18); border-radius: 5px; min-height: 30px; }"));

    const WallpaperConfig config = m_store.load();
    m_appliedConfig = config;
    loadConfig(config);
    setStatus(QStringLiteral("配置台已连接到本地配置文件：") + ConfigStore::configFilePath());
    syncPreview();
}

bool ConfigWindow::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == m_motionSlider || watched == m_overlaySlider)
        && event->type() == QEvent::Wheel) {
        event->ignore();
        return true;
    }

    return QWidget::eventFilter(watched, event);
}

void ConfigWindow::chooseMedia()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择图片或视频"),
        QString(),
        QStringLiteral("Media Files (*.jpg *.jpeg *.png *.webp *.bmp *.gif *.avif *.svg *.mp4 *.webm *.mkv *.avi *.mov *.m4v *.wmv *.mpg *.mpeg);;Image Files (*.jpg *.jpeg *.png *.webp *.bmp *.gif *.avif *.svg);;Video Files (*.mp4 *.webm *.mkv *.avi *.mov *.m4v *.wmv *.mpg *.mpeg);;All Files (*)"));

    if (!path.isEmpty()) {
        m_mediaEdit->setText(path);
        syncPreview();
    }
}

void ConfigWindow::applyConfig()
{
    if (m_actionInProgress) {
        setStatus(QStringLiteral("已有操作正在进行，请等待当前 Apply 或 Shell 重载完成"), true);
        return;
    }

    m_actionInProgress = true;
    if (m_applyButton) {
        m_applyButton->setEnabled(false);
    }
    if (m_reloadShellButton) {
        m_reloadShellButton->setEnabled(false);
    }

    const WallpaperConfig previousConfig = m_appliedConfig;
    WallpaperConfig config = draftConfigForComparison();

    if (config == previousConfig) {
        setStatus(QStringLiteral("配置未变化，已跳过重复 Apply"));
        m_actionInProgress = false;
        refreshApplyButtonState();
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    if (!ensureVideoProxy(config)) {
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    if (!m_store.save(config)) {
        setStatus(QStringLiteral("保存配置失败"), true);
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    if (!sendConfig(config)) {
        setStatus(QStringLiteral("已保存配置，但 wallpaperplusd 未运行或未响应"), true);
        m_actionInProgress = false;
        refreshApplyButtonState();
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    m_appliedConfig = config;

    if (previousConfig.preferVideoProxy != config.preferVideoProxy) {
        setStatus(QStringLiteral("配置已保存；低功耗代理切换后建议手动执行 Reload Plasma Shell 以确保恢复"), true);
    } else {
        setStatus(QStringLiteral("配置已应用到当前壁纸，不涉及 Plasma Shell 重启"));
    }
    m_actionInProgress = false;
    refreshApplyButtonState();
    if (m_reloadShellButton) {
        m_reloadShellButton->setEnabled(true);
    }
}

void ConfigWindow::reloadPlasmaShell()
{
    if (m_actionInProgress) {
        setStatus(QStringLiteral("已有操作正在进行，请等待当前 Apply 或 Shell 重载完成"), true);
        return;
    }

    if (!isKdeSession()) {
        setStatus(QStringLiteral("当前不是 KDE/Plasma 会话，无需重载 Plasma Shell"), true);
        return;
    }

    m_actionInProgress = true;
    if (m_applyButton) {
        m_applyButton->setEnabled(false);
    }
    if (m_reloadShellButton) {
        m_reloadShellButton->setEnabled(false);
    }

    configureQtFfmpegHardwareDecoding();

    HwDecodeConfig::applyUnifiedGpuEnvironment();
    const QString hwTypes = HwDecodeConfig::preferredDecodingHwDeviceTypes();
    QStringList setEnvironmentArgs = {
        QStringLiteral("--user"),
        QStringLiteral("set-environment"),
        QStringLiteral("WALLPAPERPLUS_GPU_VENDOR=%1").arg(qEnvironmentVariable("WALLPAPERPLUS_GPU_VENDOR")),
        QStringLiteral("WALLPAPERPLUS_GPU_DRM_CARD=%1").arg(qEnvironmentVariable("WALLPAPERPLUS_GPU_DRM_CARD")),
        QStringLiteral("WALLPAPERPLUS_GPU_PCI_ADDRESS=%1").arg(qEnvironmentVariable("WALLPAPERPLUS_GPU_PCI_ADDRESS")),
        QStringLiteral("WALLPAPERPLUS_GPU_DRI_PRIME=%1").arg(qEnvironmentVariable("WALLPAPERPLUS_GPU_DRI_PRIME"))
    };

    const QString nvPrime = qEnvironmentVariable("__NV_PRIME_RENDER_OFFLOAD");
    const QString glxVendor = qEnvironmentVariable("__GLX_VENDOR_LIBRARY_NAME");
    const QString driPrime = qEnvironmentVariable("DRI_PRIME");
    if (!nvPrime.isEmpty()) {
        setEnvironmentArgs.push_back(QStringLiteral("__NV_PRIME_RENDER_OFFLOAD=%1").arg(nvPrime));
    }
    if (!glxVendor.isEmpty()) {
        setEnvironmentArgs.push_back(QStringLiteral("__GLX_VENDOR_LIBRARY_NAME=%1").arg(glxVendor));
    }
    if (!driPrime.isEmpty()) {
        setEnvironmentArgs.push_back(QStringLiteral("DRI_PRIME=%1").arg(driPrime));
    }

    if (!hwTypes.isEmpty()) {
        setEnvironmentArgs.push_back(QStringLiteral("QT_FFMPEG_DECODING_HW_DEVICE_TYPES=%1").arg(hwTypes));
    } else if (!QProcess::startDetached(QStringLiteral("systemctl"),
                                        {QStringLiteral("--user"),
                                         QStringLiteral("unset-environment"),
                                         QStringLiteral("QT_FFMPEG_DECODING_HW_DEVICE_TYPES")})) {
        setStatus(QStringLiteral("清理 FFmpeg 硬解环境失败"), true);
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    if (!QProcess::startDetached(QStringLiteral("systemctl"),
                                 setEnvironmentArgs)) {
        setStatus(QStringLiteral("写入 FFmpeg 硬解环境失败"), true);
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    WallpaperConfig config = m_appliedConfig;
    if (!ensureVideoProxy(config) || !m_store.save(config)) {
        setStatus(QStringLiteral("重载前准备已保存配置失败"), true);
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    if (!stopBackendProcesses()) {
        setStatus(QStringLiteral("关闭 wallpaperplusd 失败"), true);
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    if (!QProcess::startDetached(QStringLiteral("systemctl"),
                                 {QStringLiteral("--user"),
                                  QStringLiteral("restart"),
                                  QStringLiteral("plasma-plasmashell.service")})) {
        setStatus(QStringLiteral("重载 Plasma Shell 失败"), true);
        m_actionInProgress = false;
        if (m_applyButton) {
            m_applyButton->setEnabled(true);
        }
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
        return;
    }

    QTimer::singleShot(2000, this, [this, config]() {
        if (!ensureBackendRunning()) {
            setStatus(QStringLiteral("Plasma Shell 已重载，但 wallpaperplusd 未成功恢复"), true);
            m_actionInProgress = false;
            if (m_applyButton) {
                m_applyButton->setEnabled(true);
            }
            if (m_reloadShellButton) {
                m_reloadShellButton->setEnabled(true);
            }
            return;
        }

        if (!sendConfig(config)) {
            setStatus(QStringLiteral("Plasma Shell 已重载，但配置未重新下发成功"), true);
            m_actionInProgress = false;
            if (m_applyButton) {
                m_applyButton->setEnabled(true);
            }
            if (m_reloadShellButton) {
                m_reloadShellButton->setEnabled(true);
            }
            return;
        }

        m_appliedConfig = config;
        setStatus(QStringLiteral("已重载 Plasma Shell，并恢复最近一次已应用的壁纸配置"));
        m_actionInProgress = false;
        refreshApplyButtonState();
        if (m_reloadShellButton) {
            m_reloadShellButton->setEnabled(true);
        }
    });
}

void ConfigWindow::handlePresetClicked()
{
    auto *button = qobject_cast<QPushButton *>(sender());
    if (!button) {
        return;
    }

    setAccentColor(QColor(button->property("accentColor").toString()));
    syncPreview();
}

void ConfigWindow::syncPreview()
{
    const WallpaperConfig config = draftConfigForComparison();
    const QString mediaText = config.mediaSource.trimmed().isEmpty()
        ? QStringLiteral("Ambient scene / no media selected")
        : QFileInfo(config.mediaSource).fileName();

    m_previewModeLabel->setText(config.contentMode == QStringLiteral("video")
        ? QStringLiteral("CINEMA MODE")
        : (config.contentMode == QStringLiteral("still")
            ? QStringLiteral("STILL MODE")
        : (config.contentMode == QStringLiteral("ambient")
            ? QStringLiteral("AURORA MODE")
            : QStringLiteral("HYBRID MODE"))));
    m_previewMediaLabel->setText(mediaText);
    m_previewMetaLabel->setText(QStringLiteral("Fill %1   Motion %2   Overlay %3")
        .arg(config.fillMode)
        .arg(config.motionIntensity)
        .arg(config.overlayOpacity));

    const QString accent = m_accentColor.name();
    m_previewSurface->setStyleSheet(QStringLiteral(
        "QFrame {"
        "border-radius: 26px;"
        "border: 1px solid rgba(255,255,255,0.06);"
        "background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "stop:0 #07111f, stop:0.45 %1, stop:1 #04070f); }")
        .arg(accent));

    refreshApplyButtonState();
}

QWidget *ConfigWindow::createSidebar()
{
    auto *panel = new QFrame(this);
    panel->setProperty("panel", true);
    panel->setMinimumWidth(250);
    panel->setMaximumWidth(280);
    panel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    auto *shadow = new QGraphicsDropShadowEffect(panel);
    shadow->setBlurRadius(48);
    shadow->setOffset(0, 18);
    shadow->setColor(QColor(0, 0, 0, 130));
    panel->setGraphicsEffect(shadow);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(14);

    auto *eyebrow = new QLabel(QStringLiteral("WALLPAPER PLUS STUDIO"), panel);
    eyebrow->setProperty("eyebrow", true);

    auto *title = new QLabel(QStringLiteral("像调色台一样配置你的桌面"), panel);
    title->setProperty("title", true);
    title->setWordWrap(true);

    auto *hint = new QLabel(QStringLiteral("前端负责选内容、调氛围、切模式；后端服务持续渲染壁纸。"), panel);
    hint->setProperty("muted", true);
    hint->setWordWrap(true);

    m_statusLabel = new QLabel(panel);
    m_statusLabel->setWordWrap(true);

    auto *applyNow = new QPushButton(QStringLiteral("Apply To Wallpaper"), panel);
    applyNow->setProperty("primary", true);
    m_applyButton = applyNow;
    auto *reloadShell = new QPushButton(QStringLiteral("Reload Plasma Shell"), panel);
    m_reloadShellButton = reloadShell;
    reloadShell->setVisible(isKdeSession());

    auto *configPath = new QLabel(QStringLiteral("Backend: wallpaperplusd\nIPC: wallpaperplus.control"), panel);
    configPath->setProperty("muted", true);
    configPath->setWordWrap(true);

    layout->addWidget(eyebrow);
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addSpacing(12);
    layout->addWidget(m_statusLabel);
    layout->addStretch(1);
    layout->addWidget(configPath);
    layout->addWidget(reloadShell);
    layout->addWidget(applyNow);

    connect(applyNow, &QPushButton::clicked, this, &ConfigWindow::applyConfig);
    connect(reloadShell, &QPushButton::clicked, this, &ConfigWindow::reloadPlasmaShell);
    return panel;
}

QWidget *ConfigWindow::createPreviewPanel()
{
    auto *panel = new QFrame(this);
    panel->setProperty("previewPanel", true);
    panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(26, 22, 26, 24);
    layout->setSpacing(14);

    auto *topRow = new QHBoxLayout;
    auto *eyebrow = new QLabel(QStringLiteral("LIVE DIRECTION"), panel);
    eyebrow->setProperty("eyebrow", true);
    auto *tag = new QLabel(QStringLiteral("Realtime style preview"), panel);
    tag->setProperty("muted", true);
    topRow->addWidget(eyebrow);
    topRow->addStretch(1);
    topRow->addWidget(tag);

    m_previewSurface = new QFrame(panel);
    m_previewSurface->setMinimumHeight(220);
    m_previewSurface->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *surfaceLayout = new QVBoxLayout(m_previewSurface);
    surfaceLayout->setContentsMargins(28, 26, 28, 26);

    m_previewModeLabel = new QLabel(m_previewSurface);
    m_previewModeLabel->setStyleSheet("color:#7dd3fc;font-size:12px;letter-spacing:2px;");
    m_previewMediaLabel = new QLabel(m_previewSurface);
    m_previewMediaLabel->setStyleSheet("color:white;font-size:34px;font-weight:700;");
    m_previewMediaLabel->setWordWrap(true);
    m_previewMetaLabel = new QLabel(m_previewSurface);
    m_previewMetaLabel->setStyleSheet("color:#cbd5e1;font-size:14px;");

    auto *glass = new QLabel(QStringLiteral("Wallpaper PLUS"), m_previewSurface);
    glass->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    glass->setStyleSheet("color:rgba(255,255,255,0.85);font-size:30px;font-weight:700;");

    surfaceLayout->addWidget(m_previewModeLabel);
    surfaceLayout->addSpacing(8);
    surfaceLayout->addWidget(m_previewMediaLabel);
    surfaceLayout->addStretch(1);
    surfaceLayout->addWidget(m_previewMetaLabel);
    surfaceLayout->addWidget(glass);

    layout->addLayout(topRow);
    layout->addWidget(m_previewSurface);
    return panel;
}

QWidget *ConfigWindow::createControlPanel()
{
    auto *panel = new QFrame(this);
    panel->setProperty("panel", true);
    panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(18);

    auto *mediaTitle = new QLabel(QStringLiteral("内容源"), panel);
    mediaTitle->setStyleSheet("font-size:20px;font-weight:700;color:white;");

    auto *mediaRow = new QHBoxLayout;
    m_mediaEdit = new QLineEdit(panel);
    m_mediaEdit->setPlaceholderText(QStringLiteral("拖入或选择本地图片/视频，也可以直接粘贴媒体 URL"));
    auto *browseButton = new QPushButton(QStringLiteral("Select Media"), panel);
    mediaRow->addWidget(m_mediaEdit, 1);
    mediaRow->addWidget(browseButton);

    auto *modeHeader = new QLabel(QStringLiteral("场景模式"), panel);
    modeHeader->setStyleSheet("font-size:20px;font-weight:700;color:white;");

    auto *modeRow = new QHBoxLayout;
    modeRow->setSpacing(10);
    m_modeGroup = new QButtonGroup(this);
    modeRow->addWidget(createModeCard(QStringLiteral("Hybrid"),
                                      QStringLiteral("视频与氛围图层叠加，最接近 Wallpaper Engine 的沉浸感。"),
                                      QStringLiteral("hybrid"),
                                      true));
    modeRow->addWidget(createModeCard(QStringLiteral("Still"),
                                      QStringLiteral("只显示图片或视频本体，不叠加 Aurora 动画，适合真正静态的桌面。"),
                                      QStringLiteral("still"),
                                      false));
    modeRow->addWidget(createModeCard(QStringLiteral("Cinema"),
                                      QStringLiteral("纯视频主导，适合实拍与循环片段。"),
                                      QStringLiteral("video"),
                                      false));
    modeRow->addWidget(createModeCard(QStringLiteral("Aurora"),
                                      QStringLiteral("无视频也能成立，强调光影和慢速漂浮动效。"),
                                      QStringLiteral("ambient"),
                                      false));

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(20);
    grid->setVerticalSpacing(18);

    auto *fillLabel = new QLabel(QStringLiteral("铺满方式"), panel);
    m_fillModeCombo = new QComboBox(panel);
    m_fillModeCombo->addItem(QStringLiteral("Preserve Crop"), QStringLiteral("crop"));
    m_fillModeCombo->addItem(QStringLiteral("Preserve Contain"), QStringLiteral("contain"));
    m_fillModeCombo->addItem(QStringLiteral("Stretch"), QStringLiteral("stretch"));

    auto *motionLabel = new QLabel(QStringLiteral("动效强度"), panel);
    m_motionSlider = new QSlider(Qt::Horizontal, panel);
    m_motionSlider->setRange(10, 100);
    m_motionSlider->installEventFilter(this);

    auto *overlayLabel = new QLabel(QStringLiteral("氛围蒙层"), panel);
    m_overlaySlider = new QSlider(Qt::Horizontal, panel);
    m_overlaySlider->setRange(0, 100);
    m_overlaySlider->installEventFilter(this);

    auto *accentLabel = new QLabel(QStringLiteral("主题色"), panel);
    auto *accentRow = new QHBoxLayout;
    const QStringList accents = {
        QStringLiteral("#38bdf8"),
        QStringLiteral("#fb7185"),
        QStringLiteral("#f97316"),
        QStringLiteral("#22c55e"),
        QStringLiteral("#a78bfa")
    };
    for (const QString &accent : accents) {
        auto *button = new QPushButton(panel);
        button->setProperty("preset", true);
        button->setProperty("accentColor", accent);
        button->setStyleSheet(QStringLiteral(
            "QPushButton[preset='true'] { background:%1; min-width:24px; min-height:24px; max-width:24px; max-height:24px; border-radius:12px; border:2px solid rgba(255,255,255,0.40);}").arg(accent));
        accentRow->addWidget(button);
        connect(button, &QPushButton::clicked, this, &ConfigWindow::handlePresetClicked);
    }
    accentRow->addStretch(1);

    m_clockCheck = new QCheckBox(QStringLiteral("在壁纸右上角显示时钟模块"), panel);
    m_debugOverlayCheck = new QCheckBox(QStringLiteral("显示调试信息面板"), panel);
    m_systemStatsCheck = new QCheckBox(QStringLiteral("显示系统资源面板（CPU / GPU / RAM / Disk）"), panel);
    m_preferVideoProxyCheck = new QCheckBox(QStringLiteral("视频优先使用低功耗代理"), panel);

    grid->addWidget(fillLabel, 0, 0);
    grid->addWidget(m_fillModeCombo, 0, 1);
    grid->addWidget(motionLabel, 1, 0);
    grid->addWidget(m_motionSlider, 1, 1);
    grid->addWidget(overlayLabel, 2, 0);
    grid->addWidget(m_overlaySlider, 2, 1);
    grid->addWidget(accentLabel, 3, 0);
    grid->addLayout(accentRow, 3, 1);

    layout->addWidget(mediaTitle);
    layout->addLayout(mediaRow);
    layout->addWidget(modeHeader);
    layout->addLayout(modeRow);
    layout->addLayout(grid);
    layout->addWidget(m_clockCheck);
    layout->addWidget(m_debugOverlayCheck);
    layout->addWidget(m_systemStatsCheck);
    layout->addWidget(m_preferVideoProxyCheck);
    layout->addStretch(1);

    connect(browseButton, &QPushButton::clicked, this, &ConfigWindow::chooseMedia);
    connect(m_mediaEdit, &QLineEdit::textChanged, this, &ConfigWindow::syncPreview);
    connect(m_fillModeCombo, &QComboBox::currentIndexChanged, this, &ConfigWindow::syncPreview);
    connect(m_motionSlider, &QSlider::valueChanged, this, &ConfigWindow::syncPreview);
    connect(m_overlaySlider, &QSlider::valueChanged, this, &ConfigWindow::syncPreview);
    connect(m_clockCheck, &QCheckBox::checkStateChanged, this, &ConfigWindow::syncPreview);
    connect(m_debugOverlayCheck, &QCheckBox::checkStateChanged, this, &ConfigWindow::syncPreview);
    connect(m_systemStatsCheck, &QCheckBox::checkStateChanged, this, &ConfigWindow::syncPreview);
    connect(m_preferVideoProxyCheck, &QCheckBox::checkStateChanged, this, &ConfigWindow::syncPreview);
    connect(m_modeGroup, &QButtonGroup::buttonClicked, this, &ConfigWindow::syncPreview);

    return panel;
}

QWidget *ConfigWindow::createModeCard(const QString &title,
                                      const QString &description,
                                      const QString &value,
                                      bool checked)
{
    auto *card = new QFrame(this);
    card->setProperty("modeCard", true);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(10);

    auto *button = new QPushButton(title, card);
    button->setCheckable(true);
    button->setChecked(checked);
    button->setProperty("modeValue", value);
    button->setStyleSheet(
        "QPushButton { text-align:left; background: transparent; border:none; color:white; font-size:19px; font-weight:700; padding:0; }"
        "QPushButton:checked { color:#7dd3fc; }");

    auto *desc = new QLabel(description, card);
    desc->setProperty("muted", true);
    desc->setWordWrap(true);

    layout->addWidget(button);
    layout->addWidget(desc);
    layout->addStretch(1);

    m_modeGroup->addButton(button);
    return card;
}

void ConfigWindow::loadConfig(const WallpaperConfig &config)
{
    m_mediaEdit->setText(config.mediaSource);

    for (auto *button : m_modeGroup->buttons()) {
        if (button->property("modeValue").toString() == config.contentMode) {
            button->setChecked(true);
            break;
        }
    }

    const int fillIndex = m_fillModeCombo->findData(config.fillMode);
    if (fillIndex >= 0) {
        m_fillModeCombo->setCurrentIndex(fillIndex);
    }

    m_motionSlider->setValue(config.motionIntensity);
    m_overlaySlider->setValue(config.overlayOpacity);
    m_clockCheck->setChecked(config.showClock);
    m_debugOverlayCheck->setChecked(config.showDebugOverlay);
    m_systemStatsCheck->setChecked(config.showSystemStats);
    m_preferVideoProxyCheck->setChecked(config.preferVideoProxy);
    setAccentColor(QColor(config.accentColor));
    refreshApplyButtonState();
}

WallpaperConfig ConfigWindow::draftConfigForComparison() const
{
    WallpaperConfig config = buildConfig();
    if (!config.preferVideoProxy) {
        config.proxyMediaSource.clear();
    } else if (config.mediaSource == m_appliedConfig.mediaSource
               && m_appliedConfig.preferVideoProxy
               && !m_appliedConfig.proxyMediaSource.isEmpty()) {
        config.proxyMediaSource = m_appliedConfig.proxyMediaSource;
    }
    return config;
}

void ConfigWindow::refreshApplyButtonState()
{
    if (!m_applyButton) {
        return;
    }

    const bool dirty = draftConfigForComparison() != m_appliedConfig;
    m_applyButton->setEnabled(!m_actionInProgress && dirty);
    m_applyButton->setText(dirty
        ? QStringLiteral("Apply Pending Changes")
        : QStringLiteral("Apply To Wallpaper"));
}

WallpaperConfig ConfigWindow::buildConfig() const
{
    WallpaperConfig config;
    config.mediaSource = m_mediaEdit->text().trimmed();

    if (const auto *button = m_modeGroup->checkedButton()) {
        config.contentMode = button->property("modeValue").toString();
    }

    config.fillMode = m_fillModeCombo->currentData().toString();
    config.motionIntensity = m_motionSlider->value();
    config.overlayOpacity = m_overlaySlider->value();
    config.showClock = m_clockCheck->isChecked();
    config.showDebugOverlay = m_debugOverlayCheck->isChecked();
    config.showSystemStats = m_systemStatsCheck->isChecked();
    config.preferVideoProxy = m_preferVideoProxyCheck->isChecked();
    config.accentColor = m_accentColor.name();
    return config;
}

bool ConfigWindow::ensureVideoProxy(WallpaperConfig &config)
{
    config.proxyMediaSource.clear();

    if (!config.preferVideoProxy || !isVideoSource(config.mediaSource)) {
        return true;
    }

    const QFileInfo sourceInfo(config.mediaSource);
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        return true;
    }

    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
        + QStringLiteral("/video-proxy");
    QDir().mkpath(cacheRoot);

    const QByteArray cacheKey = (sourceInfo.absoluteFilePath()
                                 + QStringLiteral("|")
                                 + QString::number(sourceInfo.size())
                                 + QStringLiteral("|")
                                 + QString::number(sourceInfo.lastModified().toSecsSinceEpoch())
                                 + QStringLiteral("|proxy-fps30-only")).toUtf8();
    const QString hash = QString::fromUtf8(QCryptographicHash::hash(cacheKey, QCryptographicHash::Sha1).toHex());
    const QString proxyPath = cacheRoot + QStringLiteral("/") + hash + QStringLiteral(".mp4");

    const QFileInfo proxyInfo(proxyPath);
    if (!isUsableVideoProxy(proxyPath)
        || proxyInfo.lastModified() < sourceInfo.lastModified()) {
        setStatus(QStringLiteral("正在生成低功耗代理视频，请稍候..."));
        QFile::remove(proxyPath);

        QProcess ffmpeg;
        ffmpeg.setProgram(QStringLiteral("ffmpeg"));
        ffmpeg.setArguments({
            QStringLiteral("-y"),
            QStringLiteral("-i"), sourceInfo.absoluteFilePath(),
            QStringLiteral("-vf"), QStringLiteral("fps=30"),
            QStringLiteral("-an"),
            QStringLiteral("-c:v"), QStringLiteral("libx264"),
            QStringLiteral("-preset"), QStringLiteral("superfast"),
            QStringLiteral("-tune"), QStringLiteral("fastdecode"),
            QStringLiteral("-profile:v"), QStringLiteral("high"),
            QStringLiteral("-g"), QStringLiteral("60"),
            QStringLiteral("-bf"), QStringLiteral("0"),
            QStringLiteral("-crf"), QStringLiteral("23"),
            QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
            proxyPath
        });
        ffmpeg.start();
        if (!ffmpeg.waitForFinished(-1) || ffmpeg.exitStatus() != QProcess::NormalExit || ffmpeg.exitCode() != 0) {
            QFile::remove(proxyPath);
            setStatus(QStringLiteral("代理视频生成失败，继续使用原始视频"), true);
            return true;
        }

        if (!isUsableVideoProxy(proxyPath)) {
            QFile::remove(proxyPath);
            setStatus(QStringLiteral("代理视频损坏，继续使用原始视频"), true);
            return true;
        }
    }

    config.proxyMediaSource = proxyPath;
    setStatus(QStringLiteral("已生成并启用低功耗代理视频：") + QFileInfo(proxyPath).fileName());
    return true;
}

bool ConfigWindow::isUsableVideoProxy(const QString &path) const
{
    const QFileInfo proxyInfo(path);
    if (!proxyInfo.exists() || !proxyInfo.isFile() || proxyInfo.size() <= 0) {
        return false;
    }

    QProcess ffprobe;
    ffprobe.start(QStringLiteral("ffprobe"), {
        QStringLiteral("-v"), QStringLiteral("error"),
        QStringLiteral("-show_entries"), QStringLiteral("format=duration"),
        QStringLiteral("-of"), QStringLiteral("default=noprint_wrappers=1:nokey=1"),
        path
    });

    if (!ffprobe.waitForFinished(4000)
        || ffprobe.exitStatus() != QProcess::NormalExit
        || ffprobe.exitCode() != 0) {
        return false;
    }

    return !QString::fromUtf8(ffprobe.readAllStandardOutput()).trimmed().isEmpty();
}

bool ConfigWindow::isVideoSource(const QString &path) const
{
    const QString lower = QFileInfo(path.trimmed()).suffix().toLower();
    static const QStringList videoSuffixes = {
        QStringLiteral("mp4"), QStringLiteral("webm"), QStringLiteral("mkv"), QStringLiteral("avi"),
        QStringLiteral("mov"), QStringLiteral("m4v"), QStringLiteral("wmv"), QStringLiteral("mpg"),
        QStringLiteral("mpeg")
    };
    return videoSuffixes.contains(lower);
}

static bool isPlasmaUnfriendlyDirectVideo(const QString &path)
{
    const QString lower = QFileInfo(path.trimmed()).suffix().toLower();
    return lower == QStringLiteral("webm")
        || lower == QStringLiteral("mkv")
        || lower == QStringLiteral("avi")
        || lower == QStringLiteral("wmv");
}

bool ConfigWindow::sendConfig(const WallpaperConfig &config)
{
    if (!ensureBackendRunning()) {
        return false;
    }

    QLocalSocket socket;
    socket.connectToServer(IpcProtocol::serverName);
    if (!socket.waitForConnected(700)) {
        return false;
    }

    QJsonObject request;
    request.insert(QStringLiteral("command"), QStringLiteral("applyConfig"));
    request.insert(QStringLiteral("config"), config.toJson());
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact));

    if (!socket.waitForBytesWritten(400) || !socket.waitForReadyRead(800)) {
        return false;
    }

    const QJsonDocument response = QJsonDocument::fromJson(socket.readAll());
    const bool ok = response.object().value(QStringLiteral("ok")).toBool();
    if (ok && !config.preferVideoProxy && isPlasmaUnfriendlyDirectVideo(config.mediaSource)) {
        setStatus(QStringLiteral("配置已应用，但当前原视频容器在 Plasma 中可能不稳定，若黑屏请启用低功耗代理或改用 MP4/H.264"), true);
    }
    return ok;
}

void ConfigWindow::setStatus(const QString &message, bool error)
{
    m_statusLabel->setText(message);
    m_statusLabel->setStyleSheet(error ? QStringLiteral("color:#b91c1c;")
                                       : QStringLiteral("color:#166534;"));
}

bool ConfigWindow::ensureBackendRunning()
{
    if (canReachBackend(180)) {
        return true;
    }

    if (!startBackendDetached()) {
        return false;
    }

    for (int attempt = 0; attempt < 12; ++attempt) {
        QThread::msleep(250);
        if (canReachBackend(220)) {
            setStatus(QStringLiteral("wallpaperplusd 已由前端自动拉起"));
            return true;
        }
    }

    return false;
}

bool ConfigWindow::canReachBackend(int timeoutMs) const
{
    QLocalSocket socket;
    socket.connectToServer(IpcProtocol::serverName);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }

    QJsonObject request;
    request.insert(QStringLiteral("command"), QStringLiteral("ping"));
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact));

    if (!socket.waitForBytesWritten(timeoutMs) || !socket.waitForReadyRead(timeoutMs)) {
        return false;
    }

    const QJsonDocument response = QJsonDocument::fromJson(socket.readAll());
    return response.object().value(QStringLiteral("ok")).toBool();
}

bool ConfigWindow::startBackendDetached() const
{
    HwDecodeConfig::applyUnifiedGpuEnvironment();
    configureQtFfmpegHardwareDecoding();
    const QString backendPath = QCoreApplication::applicationDirPath() + QStringLiteral("/wallpaperplusd");
    return QProcess::startDetached(backendPath, {});
}

bool ConfigWindow::stopBackendProcesses() const
{
    QProcess pkill;
    pkill.start(QStringLiteral("pkill"), {QStringLiteral("-x"), QStringLiteral("wallpaperplusd")});
    if (!pkill.waitForFinished(1200)) {
        pkill.kill();
        pkill.waitForFinished(200);
        return false;
    }

    return pkill.exitStatus() == QProcess::NormalExit
        && (pkill.exitCode() == 0 || pkill.exitCode() == 1);
}

void ConfigWindow::configureQtFfmpegHardwareDecoding() const
{
    HwDecodeConfig::applyUnifiedGpuEnvironment();
    HwDecodeConfig::applyPreferredDecodingHwDeviceTypes();
}

bool ConfigWindow::isKdeSession() const
{
    const QString currentDesktop = QProcessEnvironment::systemEnvironment().value(QStringLiteral("XDG_CURRENT_DESKTOP")).toLower();
    const QString desktopSession = QProcessEnvironment::systemEnvironment().value(QStringLiteral("DESKTOP_SESSION")).toLower();
    const bool kdeFullSession = QProcessEnvironment::systemEnvironment().value(QStringLiteral("KDE_FULL_SESSION")) == QStringLiteral("true")
        || QProcessEnvironment::systemEnvironment().value(QStringLiteral("KDE_FULL_SESSION")) == QStringLiteral("1");

    return kdeFullSession
        || currentDesktop.contains(QStringLiteral("kde"))
        || currentDesktop.contains(QStringLiteral("plasma"))
        || desktopSession.contains(QStringLiteral("kde"))
        || desktopSession.contains(QStringLiteral("plasma"));
}

void ConfigWindow::setAccentColor(const QColor &color)
{
    if (!color.isValid()) {
        return;
    }

    m_accentColor = color;
}

void ConfigWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    QLinearGradient gradient(rect().topLeft(), rect().bottomRight());
    gradient.setColorAt(0.0, QColor("#050816"));
    gradient.setColorAt(0.38, QColor("#10203c"));
    gradient.setColorAt(1.0, QColor("#04070d"));
    painter.fillRect(rect(), gradient);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(56, 189, 248, 28));
    painter.drawEllipse(width() - 420, -120, 460, 460);
    painter.setBrush(QColor(249, 115, 22, 36));
    painter.drawEllipse(-160, height() - 320, 420, 420);

    QStyleOption option;
    option.initFrom(this);
    style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, this);
}

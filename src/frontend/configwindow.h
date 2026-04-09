#pragma once

#include "../shared/configstore.h"

#include <QColor>
#include <QWidget>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFrame;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSlider;

class ConfigWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ConfigWindow(QWidget *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private slots:
    void chooseMedia();
    void applyConfig();
    void reloadPlasmaShell();
    void handlePresetClicked();
    void syncPreview();

private:
    QWidget *createSidebar();
    QWidget *createPreviewPanel();
    QWidget *createControlPanel();
    QWidget *createModeCard(const QString &title,
                            const QString &description,
                            const QString &value,
                            bool checked);
    WallpaperConfig draftConfigForComparison() const;
    void loadConfig(const WallpaperConfig &config);
    void refreshApplyButtonState();
    WallpaperConfig buildConfig() const;
    bool sendConfig(const WallpaperConfig &config);
    bool ensureBackendRunning();
    bool canReachBackend(int timeoutMs) const;
    bool startBackendDetached() const;
    bool stopBackendProcesses() const;
    void configureQtFfmpegHardwareDecoding() const;
    bool ensureVideoProxy(WallpaperConfig &config);
    bool isUsableVideoProxy(const QString &path) const;
    bool isVideoSource(const QString &path) const;
    bool isKdeSession() const;
    void setStatus(const QString &message, bool error = false);
    void setAccentColor(const QColor &color);

    ConfigStore m_store;
    QButtonGroup *m_modeGroup = nullptr;
    QLineEdit *m_mediaEdit = nullptr;
    QComboBox *m_fillModeCombo = nullptr;
    QSlider *m_motionSlider = nullptr;
    QSlider *m_overlaySlider = nullptr;
    QCheckBox *m_clockCheck = nullptr;
    QCheckBox *m_debugOverlayCheck = nullptr;
    QCheckBox *m_systemStatsCheck = nullptr;
    QCheckBox *m_preferVideoProxyCheck = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_previewModeLabel = nullptr;
    QLabel *m_previewMediaLabel = nullptr;
    QLabel *m_previewMetaLabel = nullptr;
    QFrame *m_previewSurface = nullptr;
    QPushButton *m_applyButton = nullptr;
    QPushButton *m_reloadShellButton = nullptr;
    QScrollArea *m_controlScroll = nullptr;
    QColor m_accentColor = QColor("#38bdf8");
    WallpaperConfig m_appliedConfig;
    bool m_actionInProgress = false;
};

/*
 * WeAct Studio DAP Flasher
 *
 * Main window
 *
 * Copyright (C) 2026 WeAct Studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QList>
#include <QMainWindow>
#include <QString>

#include <QDragEnterEvent>
#include <QDropEvent>

#include "algorithmpicker.h"
#include "dap/probes.h"
#include "flash/algocatalog.h"
#include "flash/flashalgo.h"
#include "targetsession.h"
#include "wrappedlabel.h"

class QAction;
class QActionGroup;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QMenu;
class QProgressBar;
class QMessageBox;
class QPushButton;
class QTextEdit;
class QThread;
class QTimer;

class FlashWorker;

/**
 * Main window of the flasher.
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

public Q_SLOTS:
    void showAbout();

private Q_SLOTS:
    void onRefreshProbes();
    void onProbeChanged(int index);
    void onBrowseAlgorithm();
    void onAlgorithmChanged();    void onBrowseFirmware();
    void onFirmwarePathChanged();
    void onStartFlash();
    void onCancelFlash();
    void onAutoProgramTick();
    void onHaltTarget();
    void onRunTarget();
    void onResetTarget();
    void onClearLog();

    void onProgressUpdated(int percent, const QString &status);
    void onWorkerLog(const QString &message, bool isError);
    void onFlashFinished(bool success, const QString &message);

    void onThemeActionTriggered(QAction *action);
    void onThemeChanged();
    void onLanguageActionTriggered(QAction *action);
    void onLanguageChanged();

private:
    void setupUi();
    void createMenus();
    void retranslateUi();
    void loadSettings();
    void saveSettings();

    void refreshProbeList();

    /* Asks for a fresh identify of the probe on screen. Never blocks: the
     * work goes to identifyTargetAsync(). */
    void identifyTarget();

    /* Quiet counterpart of identifyTarget(), used after a programming run to
     * re-read a core state the run invalidated. It reconnects for real, but
     * writes nothing to the log - see targetIdentifyQuiet() for why. */
    void refreshTargetStatus();

    /* Runs the identify off the GUI thread.
     *
     * A target whose own program holds the SWD interface makes attachSwd()
     * walk its whole recovery ladder - resets, retries and a power-up poll
     * with a five second budget - and on the GUI thread that freezes the
     * window before it has painted anything, which is the white flash at
     * start-up. The list is filled synchronously; only the identify moves to
     * a thread, and its result comes back through a queued call.
     *
     * Two sessions must never run on one probe at the same time, so a request
     * that arrives while one is in flight is queued and started when that one
     * finishes: it then reads whatever probe is selected by that time. */
    void identifyTargetAsync();
    void onTargetIdentified(const TargetInfo &info, const QString &error,
                            const QString &probeKey);

    /* One probe, one session. Every action that opens its own session asks
     * this first: the identify thread holds the interface while it runs, so a
     * second open would come back as a busy probe for no good reason. Returns
     * true - after saying so - when the caller has to give up. */
    bool warnIfIdentifying();

    /* The algorithm list is filled from a cache so that the start-up does not
     * have to walk the CMSIS packs; refreshAlgorithmList() rescans in the
     * background and updates the list when it is done. */
    void refreshAlgorithmList();
    void onCatalogScanned(const AlgoCatalog &catalog);
    void populateAlgorithmPicker(const QString &selectedPath);
    void addRecentAlgorithm(const QString &path);
    void loadAlgorithmCatalogue();

    /**
     * Load the algorithm the picker points at into algorithm_.
     *
     * @param announce  log the load, which is what the user wants when they
     *                  picked an algorithm. The picker is also rebuilt behind
     *                  the scenes (a language change, or setBusy() at the end
     *                  of a run) and that reload must stay out of the log: it
     *                  is not a new selection and "Algorithm loaded" printed
     *                  after every programming run reads like a new session
     *                  had started.
     */
    void reloadAlgorithm(bool announce);

    void updateProbeStatusText();
    void updateAlgorithmInfo();
    void updateFirmwareInfo();
    void updateProgressText();

    void setBusy(bool busy);
    void appendLog(const QString &message, bool isError = false);

    /* Starts the run that "program on connect" armed, once the identify of the
     * probe that just arrived has released it. */
    void autoStartIfReady();

    /* The running tally of the current "program on connect" session. A jig
     * counts boards, so the two numbers are kept apart instead of being
     * folded into one: a board that failed is a board to pull off the line,
     * and the operator has to see how many of those there were. */
    void updateAutoCount();

    /* The answer of the background poll, applied on the GUI thread. Same
     * split as onTargetIdentified(): the probe work happens in a thread, the
     * window is only touched here. */
    /* A presence poll may be inside the probe; opening it a second time would
     * fail. The poll is short, so the actions that need the probe wait for it
     * instead of refusing. */
    void waitForAutoProbe();

    /* The box that says how the run ended. It is not modal: a jig finishes one
     * board after another, and a box that has to be clicked away would either
     * hold the next board or stack up. It is closed by the next run instead. */
    void showCompletionNotice(bool success, const QString &message);
    void closeCompletionNotice();

    void onAutoProbeResult(const QList<DapProbeInfo> &found,
                           const QList<DapProbeInfo> &known,
                           const QString &probeKey, bool probeOpened, bool present);

    /* The flash body of onStartFlash(). @p automatic suppresses the modal
     * boxes: a run nobody is watching has to report into the log, not into a
     * dialog that blocks the window until somebody clicks it away. */
    void startFlash(bool automatic);

    struct LogEntry
    {
        QString time;
        QString text;
        bool isError;
    };
    void appendLogLine(const LogEntry &entry);
    void renderLog();
    QString logTextColor() const;
    QString logErrorColor() const;
    QString statusColor(int kind) const;   /* 0=ok 1=warning 2=error 3=neutral */

    const DapProbeInfo *currentProbe() const;
    quint32 binBaseAddress() const;
    quint32 ramBaseAddress() const;
    quint32 clockFrequency() const;
    ResetMode resetMode() const;
    bool readHexWidget(QLineEdit *edit, quint32 fallback, quint32 &value) const;

    /* Device section */
    QComboBox *probeCombo_;
    QPushButton *refreshButton_;
    QCheckBox *beepCheck_;
    QCheckBox *autoFlashCheck_;
    QLabel *autoCountLabel_;
    QPushButton *resetCountButton_;
    QMessageBox *noticeBox_;
    QTimer *autoTimer_;
    WrappedLabel *probeStatusLabel_;
    QLabel *probeStatusTitleLabel_;
    QLabel *targetCoreLabel_;
    QLabel *targetCoreTitleLabel_;

    /* Algorithm section */
    AlgorithmPicker *algoPicker_;
    QPushButton *algoBrowseButton_;
    WrappedLabel *algoInfoLabel_;
    QLabel *algoInfoTitleLabel_;

    /* Firmware section */
    QLineEdit *fileEdit_;
    QPushButton *fileBrowseButton_;
    WrappedLabel *firmwareInfoLabel_;
    QLabel *firmwareInfoTitleLabel_;
    QLineEdit *baseAddressEdit_;
    QLabel *baseAddressLabel_;

    /* Options */
    QComboBox *clockCombo_;
    QLineEdit *ramBaseEdit_;
    QCheckBox *eraseChipCheck_;
    QCheckBox *verifyCheck_;
    QCheckBox *resetRunCheck_;
    QComboBox *resetModeCombo_;
    QLabel *clockLabel_;
    QLabel *ramBaseLabel_;
    QLabel *resetModeLabel_;

    /* Progress and log */
    QProgressBar *progressBar_;
    QLabel *progressLabel_;
    QTextEdit *logView_;
    QLabel *logTitleLabel_;

    /* Buttons */
    QPushButton *startButton_;
    QPushButton *haltButton_;
    QPushButton *runButton_;
    QPushButton *resetButton_;
    QPushButton *exitButton_;

    /* Menus */
    QMenu *fileMenu_;
    QMenu *toolMenu_;
    QMenu *viewMenu_;
    QMenu *langMenu_;
    QMenu *helpMenu_;
    QAction *openAction_;
    QAction *openAlgoAction_;
    QAction *exitAction_;
    QAction *refreshAction_;
    QAction *reloadAlgoAction_;
    QAction *showAllHidAction_;
    QAction *clearLogAction_;
    QAction *aboutAction_;
    QActionGroup *langActionGroup_;
    QList<QAction *> langActions_;
    QActionGroup *themeActionGroup_;
    QList<QAction *> themeActions_;

    /* Group boxes and captions */
    QGroupBox *probeGroup_;
    QGroupBox *algoGroup_;
    QGroupBox *firmwareGroup_;
    QGroupBox *optionGroup_;
    QLabel *probeListLabel_;
    QLabel *filePathLabel_;

    /* State */
    QList<DapProbeInfo> probes_;
    AlgoCatalog algoCatalog_;
    QStringList recentAlgoPaths_;
    FlashAlgo algorithm_;
    QString algorithmError_;
    TargetInfo target_;
    bool targetIdentified_;

    FlashWorker *worker_;
    QThread *workerThread_;
    QThread *algoScanThread_;
    QThread *identifyThread_;
    bool identifyPending_;
    QThread *autoThread_;
    bool flashing_;
    bool cancelled_;

    /* "Program on connect". The trigger is the target, not the probe: in a
     * production jig the probe stays plugged in and the board is what is
     * swapped. autoTargetPresent_ is the state of the previous poll, so a new
     * board is the absent -> present edge; autoProbeKey_ restarts that
     * baseline when the probe itself changes, and autoCooldown_ skips the
     * polls right after a run, whose own final reset makes the target
     * disappear for a moment. autoRunPending_ carries the start over to
     * autoStartIfReady(), which waits for an identify that may be in flight. */
    QString autoProbeKey_;
    bool autoPrimed_;
    bool autoTargetPresent_;
    int autoCooldown_;
    bool autoRunPending_;
    bool autoRunActive_;

    /* Cleared when the option is switched on, so one session is one batch. */
    int autoOk_;
    int autoFailed_;

    enum class ProgressState { Idle, Running, Succeeded, Failed };
    ProgressState progressState_;

    QList<LogEntry> logEntries_;
};

#endif /* MAINWINDOW_H */

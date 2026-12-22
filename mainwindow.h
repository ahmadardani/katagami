#ifndef KATAGAMI_MAINWINDOW_H
#define KATAGAMI_MAINWINDOW_H

#include "alignview.h"
#include "parser.h"
#include "settingsdialog.h"
#include "thememanager.h"

#include <QList>
#include <QMainWindow>

class AlignDialog;
class EditorBox;
class QAction;
class QCloseEvent;
class QLabel;
class QPushButton;
class QSplitter;
class QTimer;
class QWidget;
class SelectiveReplaceDialog;
class SplitViewDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void openSourceFile();
    void openTranslationFile();
    void saveFinalHtml();
    void deleteAll();
    void extractSourceText();
    void mergeTranslation();
    void openAlignDialog(bool focusIssues = false);
    void openSplitViewDialog();
    void openSelectiveReplaceDialog();
    void openSettingsDialog();
    void showAboutDialog();
    void setSyncLinesEnabled(bool enabled);
    void jumpToFirstIssue();
    void onEditorCursorLineChanged(EditorBox *sourceBox, int oneBasedLine);
    void onAlignTranslationModified(const QString &joinedTranslation);
    void onAlignJumpToEditor(int oneBasedLine);
    void onAlignCountsUpdated(const AlignCounts &counts);
    void onSplitViewSourceModified(const QString &text);
    void onSplitViewTranslationModified(const QString &text);
    void onSplitViewCursorLineChanged(int oneBasedLine);
    void recomputeCountsFromEditors();

private:
    void setupMenus();
    void setupUi();
    void setupStatusBar();
    void applyEditorPreferences();
    void applyCurrentTheme();
    void updateWarningBar(const QString &message, bool visible);
    void updateStatusBarCounters(const AlignCounts &counts);
    void refreshAlignDialogIfOpen();
    void refreshSplitViewIfOpen();
    void syncAllEditorsToLine(int oneBasedLine, EditorBox *origin);
    void clearAllActiveSyncLines();
    void loadLayoutState();
    void saveLayoutState();
    bool loadTextFileInto(EditorBox *targetBox, const QString &dialogTitle, const QString &filter);
    QList<EditorBox *> allEditors() const;

    AppSettings settings_;
    ThemeColors activeTheme_;
    QList<Katagami::LineTemplate> templates_;
    AlignCounts lastCounts_;
    int firstIssueLine_ = -1;
    bool isSyncingLines_ = false;
    bool isSyncingFromAlign_ = false;
    bool isSyncingFromSplit_ = false;
    QTimer *countsDebounceTimer_ = nullptr;

    // Menu actions kept for icon theming & check-state sync
    QAction *actExtract_ = nullptr;
    QAction *actMerge_ = nullptr;
    QAction *actSyncLines_ = nullptr;
    QAction *actDeleteAll_ = nullptr;
    QAction *actSplitView_ = nullptr;

    // Hidden unless merge actually reports warnings
    QWidget *warningBarWidget_ = nullptr;
    QLabel *lblWarningText_ = nullptr;
    QPushButton *btnWarningAlign_ = nullptr;
    QPushButton *btnWarningJump_ = nullptr;
    QPushButton *btnWarningDismiss_ = nullptr;

    // Pure 2x2 editor grid filling the whole window below the menu bar
    QSplitter *rowsSplitter_ = nullptr;
    QSplitter *topRowSplitter_ = nullptr;
    QSplitter *bottomRowSplitter_ = nullptr;
    EditorBox *txtSourceHtml_ = nullptr;
    EditorBox *txtExtractedSource_ = nullptr;
    EditorBox *txtTranslation_ = nullptr;
    EditorBox *txtFinalHtml_ = nullptr;

    // Secondary tool windows (non-modal, opened on demand from Tools menu)
    AlignDialog *alignDialog_ = nullptr;
    SplitViewDialog *splitViewDialog_ = nullptr;
    SelectiveReplaceDialog *selectiveReplaceDialog_ = nullptr;

    // Minimal status bar counters
    QLabel *lblStatusCounts_ = nullptr;
    QLabel *lblStatusIssues_ = nullptr;
};

#endif // KATAGAMI_MAINWINDOW_H

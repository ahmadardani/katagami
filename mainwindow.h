#ifndef KATAGAMI_MAINWINDOW_H
#define KATAGAMI_MAINWINDOW_H

#include "alignview.h"
#include "parser.h"
#include "settingsdialog.h"
#include "thememanager.h"

#include <QByteArray>
#include <QList>
#include <QMainWindow>

class AlignDialog;
class EditorBox;
class QAction;
class QCheckBox;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QSplitter;
class QStackedWidget;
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
    void deleteAll();
    void deleteAllB();
    void resetWorkspace();
    void extractSourceText();
    void extractSourceTextB();
    void mergeTranslation();
    void mergeTranslationB();
    void openAlignDialog(bool focusIssues = false);
    void openAlignDialogB(bool focusIssues = false);
    void openSplitViewDialog();
    void openSplitViewDialogB();
    void openSelectiveReplaceDialog();
    void openSettingsDialog();
    void showAboutDialog();
    void setSyncLinesEnabled(bool enabled);
    void setSyncBEnabled(bool enabled);
    void setCompactMode(bool enabled);
    void adjustGlobalFontSize(int deltaPt);
    void jumpToFirstIssue();
    void jumpToFirstIssueB();
    void onSourceHtmlCleared(bool isSetA);
    void onEditorCursorLineChanged(EditorBox *sourceBox, int oneBasedLine);
    void onEditorBCursorLineChanged(EditorBox *sourceBox, int oneBasedLine);
    void onAlignTranslationModified(const QString &joinedTranslation);
    void onAlignTranslationBModified(const QString &joinedTranslation);
    void onAlignJumpToEditor(int oneBasedLine);
    void onAlignJumpToEditorB(int oneBasedLine);
    void onAlignCountsUpdated(const AlignCounts &counts);
    void onAlignCountsBUpdated(const AlignCounts &counts);
    void onSplitViewSourceModified(const QString &text);
    void onSplitViewTranslationModified(const QString &text);
    void onSplitViewCursorLineChanged(int oneBasedLine);
    void onSplitViewBSourceModified(const QString &text);
    void onSplitViewBTranslationModified(const QString &text);
    void onSplitViewBCursorLineChanged(int oneBasedLine);
    void recomputeCountsFromEditors();
    void recomputeSetBCounts();
    void runCompactSelectiveReplace();
    void clearCompactSelectiveReplace();
    void onCompactSrHighlightToggled(bool checked);
    void onCompactSrSyncToggled(bool checked);

private:
    void setupMenus();
    void setupUi();
    void setupCompactPage();
    void setupStatusBar();
    void applyEditorPreferences();
    void applyCurrentTheme();
    void updateWarningBar(const QString &message, bool visible);
    void updateStatusBarCounters(const AlignCounts &counts);
    void updateSetBCounters(const AlignCounts &counts);
    void refreshAlignDialogIfOpen();
    void refreshAlignDialogBIfOpen();
    void refreshSplitViewIfOpen();
    void refreshSplitViewBIfOpen();
    void applyCompactMode(bool enabled, bool isStartupRestore);
    void syncCompactHeaderHeights();
    void syncAllEditorsToLine(int oneBasedLine, EditorBox *origin);
    void syncSetBEditorsToLine(int oneBasedLine, EditorBox *origin);
    void syncCompactSrToLine(EditorBox *sourceBox, int oneBasedLine);
    void clearAllActiveSyncLines();
    void clearSetBActiveSyncLines();
    void extractForSet(EditorBox *sourceHtmlBox,
                       EditorBox *extractedBox,
                       EditorBox *finalHtmlBox,
                       QList<Katagami::LineTemplate> &templatesOut,
                       int &firstIssueLineOut,
                       bool isSetA);
    void mergeForSet(EditorBox *translationBox,
                     EditorBox *finalHtmlBox,
                     const QList<Katagami::LineTemplate> &templatesIn,
                     int &firstIssueLineOut,
                     bool isSetA);
    void loadCompactSrPreferences();
    void saveCompactSrPreferences(bool notifyDialog = true);
    void applyCompactSrHighlights();
    void loadLayoutState();
    void saveLayoutState();
    void captureStandardSplitters();
    void restoreStandardSplitters();
    void captureCompactSplitters();
    void restoreCompactSplitters();
    QList<EditorBox *> setAEditors() const;
    QList<EditorBox *> setBEditors() const;
    QList<EditorBox *> compactSrEditors() const;
    QList<EditorBox *> allEditors() const;

    AppSettings settings_;
    ThemeColors activeTheme_;

    // Set A state (reparented between Standard 2x2 and Compact Column 1)
    QList<Katagami::LineTemplate> templates_;
    AlignCounts lastCounts_;
    int firstIssueLine_ = -1;
    bool setAHasWarning_ = false;
    bool isSyncingLines_ = false;
    bool isSyncingFromAlign_ = false;
    bool isSyncingFromSplit_ = false;
    QTimer *countsDebounceTimer_ = nullptr;

    // Set B state (independent workspace inside Compact Column 3)
    QList<Katagami::LineTemplate> templatesB_;
    AlignCounts lastCountsB_;
    int firstIssueLineB_ = -1;
    bool syncSetBEnabled_ = true;
    bool isSyncingLinesB_ = false;
    bool isSyncingFromAlignB_ = false;
    bool isSyncingFromSplitB_ = false;
    QTimer *countsDebounceTimerB_ = nullptr;

    // Embedded Selective Replace state (Compact Column 2)
    QList<int> compactSrReplacedLines_;
    QList<int> compactSrMissingRefLines_;
    bool compactSrLoading_ = false;
    bool compactSrSyncing_ = false;

    // Mode & layout snapshots
    bool compactMode_ = false;
    bool wasMaximizedBeforeCompact_ = false;
    QByteArray preCompactNormalGeometry_;
    QByteArray savedStandardRowsSplitter_;
    QByteArray savedStandardTopSplitter_;
    QByteArray savedStandardBottomSplitter_;
    QByteArray savedCompactColumnsSplitter_;
    QByteArray savedCompactSetASplitter_;
    QByteArray savedCompactSrSplitter_;
    QByteArray savedCompactSetBSplitter_;

    // Menu actions kept for icon theming & check-state sync
    QAction *actExtract_ = nullptr;
    QAction *actMerge_ = nullptr;
    QAction *actSyncLines_ = nullptr;
    QAction *actDeleteAll_ = nullptr;
    QAction *actDeleteAllB_ = nullptr;
    QAction *actResetWorkspace_ = nullptr;
    QAction *actSplitView_ = nullptr;
    QAction *actCompactMode_ = nullptr;
    QWidget *menuCornerWidget_ = nullptr;
    QPushButton *btnResetWorkspace_ = nullptr;

    // Hidden unless Set A merge reports warnings
    QWidget *warningBarWidget_ = nullptr;
    QLabel *lblWarningText_ = nullptr;
    QPushButton *btnWarningAlign_ = nullptr;
    QPushButton *btnWarningJump_ = nullptr;
    QPushButton *btnWarningDismiss_ = nullptr;

    // Workspace stack: Standard 2x2 grid (0) vs Compact 3-column 11-panel view (1)
    QStackedWidget *workspaceStack_ = nullptr;

    // Standard 2x2 editor grid (Set A)
    QSplitter *rowsSplitter_ = nullptr;
    QSplitter *topRowSplitter_ = nullptr;
    QSplitter *bottomRowSplitter_ = nullptr;
    EditorBox *txtSourceHtml_ = nullptr;
    EditorBox *txtExtractedSource_ = nullptr;
    EditorBox *txtTranslation_ = nullptr;
    EditorBox *txtFinalHtml_ = nullptr;

    // Compact Mode (3 columns, 11 panels)
    QWidget *compactPage_ = nullptr;
    QSplitter *compactColumnsSplitter_ = nullptr;
    QSplitter *compactSetASplitter_ = nullptr;
    QSplitter *compactSrSplitter_ = nullptr;
    QSplitter *compactSetBSplitter_ = nullptr;

    QWidget *headerSetA_ = nullptr;
    QWidget *srBar_ = nullptr;
    QWidget *headerSetB_ = nullptr;
    QCheckBox *chkCompactSyncA_ = nullptr;
    QLabel *lblCompactSetACounts_ = nullptr;
    QPushButton *btnSetAAlign_ = nullptr;
    QPushButton *btnSetAJump_ = nullptr;

    QLineEdit *editCompactSrMarker_ = nullptr;
    QCheckBox *chkCompactSrMatchCase_ = nullptr;
    QCheckBox *chkCompactSrHighlight_ = nullptr;
    QCheckBox *chkCompactSrSync_ = nullptr;
    QPushButton *btnCompactSrReplace_ = nullptr;
    QPushButton *btnCompactSrClear_ = nullptr;
    QLabel *lblCompactSrStatus_ = nullptr;
    EditorBox *srBase_ = nullptr;
    EditorBox *srReference_ = nullptr;
    EditorBox *srResult_ = nullptr;

    QCheckBox *chkSyncB_ = nullptr;
    QLabel *lblSetBCounts_ = nullptr;
    QPushButton *btnSetBAlign_ = nullptr;
    QPushButton *btnSetBJump_ = nullptr;
    EditorBox *txtSourceHtmlB_ = nullptr;
    EditorBox *txtExtractedSourceB_ = nullptr;
    EditorBox *txtTranslationB_ = nullptr;
    EditorBox *txtFinalHtmlB_ = nullptr;

    // Secondary tool windows (non-modal)
    AlignDialog *alignDialog_ = nullptr;
    AlignDialog *alignDialogB_ = nullptr;
    SplitViewDialog *splitViewDialog_ = nullptr;
    SplitViewDialog *splitViewDialogB_ = nullptr;
    SelectiveReplaceDialog *selectiveReplaceDialog_ = nullptr;

    // Minimal status bar counters (Set A)
    QLabel *lblStatusCounts_ = nullptr;
    QLabel *lblStatusIssues_ = nullptr;
};

#endif // KATAGAMI_MAINWINDOW_H

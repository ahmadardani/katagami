#include "mainwindow.h"
#include "aligndialog.h"
#include "editorbox.h"
#include "selectivereplacedialog.h"
#include "splitviewdialog.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <utility>

namespace {

// Returns zero lines for an empty string instead of QString::split's single empty element.
QStringList splitEditorLines(const QString &raw)
{
    if (raw.isEmpty())
        return {};
    return raw.split(QLatin1Char('\n'));
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      settings_(AppSettings::load()),
      countsDebounceTimer_(new QTimer(this)),
      countsDebounceTimerB_(new QTimer(this))
{
    setWindowTitle(QStringLiteral("Katagami"));
    resize(1120, 720);

    countsDebounceTimer_->setSingleShot(true);
    countsDebounceTimer_->setInterval(150);
    connect(countsDebounceTimer_, &QTimer::timeout,
            this, &MainWindow::recomputeCountsFromEditors);

    countsDebounceTimerB_->setSingleShot(true);
    countsDebounceTimerB_->setInterval(150);
    connect(countsDebounceTimerB_, &QTimer::timeout,
            this, &MainWindow::recomputeSetBCounts);

    setupMenus();
    setupUi();
    setupStatusBar();
    loadCompactSrPreferences();
    applyEditorPreferences();
    applyCurrentTheme();
    loadLayoutState();

    updateStatusBarCounters(AlignCounts());
    updateSetBCounters(AlignCounts());
    statusBar()->showMessage(tr("Ready"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveLayoutState();
    saveCompactSrPreferences(false);
    if (alignDialog_)
        alignDialog_->close();
    if (alignDialogB_)
        alignDialogB_->close();
    if (splitViewDialog_)
        splitViewDialog_->close();
    if (splitViewDialogB_)
        splitViewDialogB_->close();
    if (selectiveReplaceDialog_)
        selectiveReplaceDialog_->close();
    QMainWindow::closeEvent(event);
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease) {
        if (obj == lblStatusCounts_) {
            openAlignDialog(false);
            return true;
        }
        if (obj == lblStatusIssues_) {
            openAlignDialog(lastCounts_.issueCount > 0);
            return true;
        }
        if (obj == lblCompactSetACounts_) {
            openAlignDialog(lastCounts_.issueCount > 0);
            return true;
        }
        if (obj == lblSetBCounts_) {
            openAlignDialogB(lastCountsB_.issueCount > 0);
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

QList<EditorBox *> MainWindow::setAEditors() const
{
    return {txtSourceHtml_, txtExtractedSource_, txtTranslation_, txtFinalHtml_};
}

QList<EditorBox *> MainWindow::setBEditors() const
{
    return {txtSourceHtmlB_, txtExtractedSourceB_, txtTranslationB_, txtFinalHtmlB_};
}

QList<EditorBox *> MainWindow::compactSrEditors() const
{
    return {srBase_, srReference_, srResult_};
}

QList<EditorBox *> MainWindow::allEditors() const
{
    QList<EditorBox *> editors = setAEditors();
    editors.append(compactSrEditors());
    editors.append(setBEditors());
    return editors;
}

void MainWindow::setupMenus()
{
    // Classic menu bar (no toolbar): File | Edit | Tools | Help
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    QAction *actSettings = fileMenu->addAction(tr("Settings..."), this, &MainWindow::openSettingsDialog);
    actSettings->setShortcut(QKeySequence(QStringLiteral("Ctrl+S")));

    fileMenu->addSeparator();

    QAction *actExit = fileMenu->addAction(tr("Exit"), this, &QWidget::close);
    actExit->setShortcut(QKeySequence(QStringLiteral("Ctrl+Q")));

    // ---- Edit ----
    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));

    actExtract_ = editMenu->addAction(tr("Extract (Set A)"), this, &MainWindow::extractSourceText);
    actExtract_->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));

    actMerge_ = editMenu->addAction(tr("Merge (Set A)"), this, &MainWindow::mergeTranslation);
    actMerge_->setShortcut(QKeySequence(QStringLiteral("Ctrl+M")));

    editMenu->addSeparator();

    actSyncLines_ = editMenu->addAction(tr("Sync Active Line (Set A)"));
    actSyncLines_->setCheckable(true);
    actSyncLines_->setChecked(settings_.syncLinesEnabled);
    actSyncLines_->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
    connect(actSyncLines_, &QAction::triggered, this, &MainWindow::setSyncLinesEnabled);

    editMenu->addSeparator();

    actDeleteAll_ = editMenu->addAction(tr("Delete All (Set A)"), this, &MainWindow::deleteAll);
    actDeleteAllB_ = editMenu->addAction(tr("Delete All (Set B)"), this, &MainWindow::deleteAllB);
    actResetWorkspace_ = editMenu->addAction(tr("Reset Workspace..."), this, &MainWindow::resetWorkspace);
    actResetWorkspace_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Delete")));

    // ---- Tools ----
    QMenu *toolsMenu = menuBar()->addMenu(tr("&Tools"));

    QAction *actAlign = toolsMenu->addAction(
        tr("Align View (Set A)..."), this, [this]() { openAlignDialog(false); });
    actAlign->setShortcut(QKeySequence(QStringLiteral("Ctrl+1")));

    actSplitView_ = toolsMenu->addAction(tr("Split View (Set A)..."), this, &MainWindow::openSplitViewDialog);
    actSplitView_->setShortcut(QKeySequence(QStringLiteral("Ctrl+2")));

    QAction *actSelective = toolsMenu->addAction(
        tr("Selective Replace..."), this, &MainWindow::openSelectiveReplaceDialog);
    actSelective->setShortcut(QKeySequence(QStringLiteral("Ctrl+3")));

    toolsMenu->addSeparator();

    actCompactMode_ = toolsMenu->addAction(tr("Compact Mode"));
    actCompactMode_->setCheckable(true);
    actCompactMode_->setChecked(false);
    actCompactMode_->setShortcut(QKeySequence(QStringLiteral("Ctrl+4")));
    connect(actCompactMode_, &QAction::toggled, this, &MainWindow::setCompactMode);

    // ---- Help ----
    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("About"), this, &MainWindow::showAboutDialog);

    // Top-right menu bar corner action (shown in Compact Mode only to add zero vertical height).
    menuCornerWidget_ = new QWidget(menuBar());
    menuCornerWidget_->setObjectName(QStringLiteral("menuCornerWidget"));
    auto *cornerLayout = new QHBoxLayout(menuCornerWidget_);
    cornerLayout->setContentsMargins(0, 0, 4, 0);
    cornerLayout->setSpacing(4);

    btnResetWorkspace_ = new QPushButton(tr("Reset Workspace"), menuCornerWidget_);
    btnResetWorkspace_->setObjectName(QStringLiteral("headerButton"));
    btnResetWorkspace_->setCursor(Qt::PointingHandCursor);
    btnResetWorkspace_->setToolTip(
        tr("Clear all 11 panels across Set A, Selective Replace, and Set B (keeps saved Marker)"));
    QFont cornerFont = btnResetWorkspace_->font();
    if (cornerFont.pointSize() > 0)
        cornerFont.setPointSize(std::max(8, cornerFont.pointSize() - 1));
    else
        cornerFont.setPixelSize(11);
    btnResetWorkspace_->setFont(cornerFont);
    connect(btnResetWorkspace_, &QPushButton::clicked, this, &MainWindow::resetWorkspace);

    cornerLayout->addWidget(btnResetWorkspace_);
    menuBar()->setCornerWidget(menuCornerWidget_, Qt::TopRightCorner);
    menuCornerWidget_->hide();
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ---- Slim dismissible warning bar (Standard Mode only; hidden unless Set A Merge finds issues) ----
    warningBarWidget_ = new QWidget(central);
    warningBarWidget_->setObjectName(QStringLiteral("warningBarWidget"));
    warningBarWidget_->setAttribute(Qt::WA_StyledBackground, true);
    auto *warningLayout = new QHBoxLayout(warningBarWidget_);
    warningLayout->setContentsMargins(8, 3, 8, 3);
    warningLayout->setSpacing(6);

    auto *lblWarnIcon = new QLabel(QStringLiteral("\u26A0"), warningBarWidget_);
    QFont iconFont = lblWarnIcon->font();
    iconFont.setBold(true);
    lblWarnIcon->setFont(iconFont);

    lblWarningText_ = new QLabel(warningBarWidget_);
    lblWarningText_->setWordWrap(true);

    btnWarningAlign_ = new QPushButton(tr("Align"), warningBarWidget_);
    btnWarningAlign_->setCursor(Qt::PointingHandCursor);

    btnWarningJump_ = new QPushButton(tr("Jump"), warningBarWidget_);
    btnWarningJump_->setObjectName(QStringLiteral("warningActionButton"));
    btnWarningJump_->setCursor(Qt::PointingHandCursor);

    btnWarningDismiss_ = new QPushButton(QStringLiteral("\u00D7"), warningBarWidget_);
    btnWarningDismiss_->setFixedWidth(22);
    btnWarningDismiss_->setCursor(Qt::PointingHandCursor);
    btnWarningDismiss_->setToolTip(tr("Dismiss"));

    warningLayout->addWidget(lblWarnIcon);
    warningLayout->addWidget(lblWarningText_, 1);
    warningLayout->addWidget(btnWarningAlign_);
    warningLayout->addWidget(btnWarningJump_);
    warningLayout->addWidget(btnWarningDismiss_);
    warningBarWidget_->hide();

    // ---- Workspace Stack: Standard 2x2 Grid (0) vs Compact Mode 3-col 11-panel (1) ----
    workspaceStack_ = new QStackedWidget(central);

    rowsSplitter_ = new QSplitter(Qt::Vertical, workspaceStack_);
    rowsSplitter_->setChildrenCollapsible(false);

    topRowSplitter_ = new QSplitter(Qt::Horizontal, rowsSplitter_);
    topRowSplitter_->setChildrenCollapsible(false);
    txtSourceHtml_ = new EditorBox(tr("1. Source HTML"), topRowSplitter_);
    txtSourceHtml_->setPrimaryAction(
        tr("Extract"),
        tr("Extract text from Source HTML into panel 2 (Ctrl+E)"),
        ActionIcon::Extract);
    txtExtractedSource_ = new EditorBox(tr("2. Extracted Source"), topRowSplitter_);
    txtExtractedSource_->setPrimaryAction(
        tr("Split View"),
        tr("Open panels 2 and 3 side by side in a focused window (Ctrl+2)"),
        ActionIcon::SplitView);
    topRowSplitter_->addWidget(txtSourceHtml_);
    topRowSplitter_->addWidget(txtExtractedSource_);

    bottomRowSplitter_ = new QSplitter(Qt::Horizontal, rowsSplitter_);
    bottomRowSplitter_->setChildrenCollapsible(false);
    txtTranslation_ = new EditorBox(tr("3. Translation"), bottomRowSplitter_);
    txtTranslation_->setPrimaryAction(
        tr("Merge"),
        tr("Merge Translation into Final HTML panel 4 (Ctrl+M)"),
        ActionIcon::Merge);
    txtFinalHtml_ = new EditorBox(tr("4. Final HTML"), bottomRowSplitter_);
    txtFinalHtml_->setPrimaryAction(
        tr("Delete All"),
        tr("Clear all four Set A panels and reset extraction"),
        ActionIcon::DeleteAll);
    bottomRowSplitter_->addWidget(txtTranslation_);
    bottomRowSplitter_->addWidget(txtFinalHtml_);

    rowsSplitter_->addWidget(topRowSplitter_);
    rowsSplitter_->addWidget(bottomRowSplitter_);
    rowsSplitter_->setSizes({340, 340});
    topRowSplitter_->setSizes({560, 560});
    bottomRowSplitter_->setSizes({560, 560});

    workspaceStack_->addWidget(rowsSplitter_);
    setupCompactPage();
    workspaceStack_->addWidget(compactPage_);
    workspaceStack_->setCurrentWidget(rowsSplitter_);

    rootLayout->addWidget(warningBarWidget_);
    rootLayout->addWidget(workspaceStack_, 1);
    setCentralWidget(central);

    // ---- Set A panel action connections ----
    connect(txtSourceHtml_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::extractSourceText);
    connect(txtSourceHtml_, &EditorBox::clearedByButton,
            this, [this]() { onSourceHtmlCleared(true); });
    connect(txtExtractedSource_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::openSplitViewDialog);
    connect(txtTranslation_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::mergeTranslation);
    connect(txtFinalHtml_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::deleteAll);

    connect(btnWarningAlign_, &QPushButton::clicked, this, [this]() { openAlignDialog(true); });
    connect(btnWarningJump_, &QPushButton::clicked, this, &MainWindow::jumpToFirstIssue);
    connect(btnWarningDismiss_, &QPushButton::clicked, this, [this]() {
        setAHasWarning_ = false;
        warningBarWidget_->hide();
    });

    // ---- Set A editor listeners ----
    for (EditorBox *box : setAEditors()) {
        connect(box, &EditorBox::cursorLineChanged, this, [this, box](int line) {
            onEditorCursorLineChanged(box, line);
        });
        connect(box, &EditorBox::contentChanged, this, [this, box]() {
            if (!isSyncingFromAlign_ && !isSyncingFromSplit_) {
                countsDebounceTimer_->start();
                if (box == txtExtractedSource_ || box == txtTranslation_)
                    refreshSplitViewIfOpen();
            }
        });
    }

    // ---- Global Ctrl + Mouse Wheel font zoom across all 11 editors ----
    for (EditorBox *box : allEditors()) {
        connect(box, &EditorBox::fontZoomDeltaRequested,
                this, &MainWindow::adjustGlobalFontSize);
    }
}

void MainWindow::setupCompactPage()
{
    compactPage_ = new QWidget(workspaceStack_);
    auto *pageLayout = new QVBoxLayout(compactPage_);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(0);

    compactColumnsSplitter_ = new QSplitter(Qt::Horizontal, compactPage_);
    compactColumnsSplitter_->setChildrenCollapsible(false);

    // ==== Column 1: Set A (reparented from Standard Mode on entry) ====
    auto *colSetA = new QWidget(compactColumnsSplitter_);
    auto *colSetALayout = new QVBoxLayout(colSetA);
    colSetALayout->setContentsMargins(0, 0, 0, 0);
    colSetALayout->setSpacing(0);

    headerSetA_ = new QWidget(colSetA);
    headerSetA_->setObjectName(QStringLiteral("selectiveReplaceBar"));
    headerSetA_->setAttribute(Qt::WA_StyledBackground, true);
    auto *headerSetALayout = new QVBoxLayout(headerSetA_);
    headerSetALayout->setContentsMargins(6, 3, 6, 3);
    headerSetALayout->setSpacing(3);

    auto *setARow1 = new QHBoxLayout();
    setARow1->setSpacing(4);
    auto *lblSetATitle = new QLabel(tr("Set A"), headerSetA_);
    lblSetATitle->setObjectName(QStringLiteral("panelHeaderTitle"));

    chkCompactSyncA_ = new QCheckBox(tr("Sync"), headerSetA_);
    chkCompactSyncA_->setChecked(settings_.syncLinesEnabled);
    chkCompactSyncA_->setToolTip(tr("Synchronize active line across Set A panels only"));
    connect(chkCompactSyncA_, &QCheckBox::toggled, this, &MainWindow::setSyncLinesEnabled);

    btnSetAAlign_ = new QPushButton(tr("Align"), headerSetA_);
    btnSetAAlign_->setObjectName(QStringLiteral("headerButton"));
    btnSetAAlign_->setCursor(Qt::PointingHandCursor);
    btnSetAAlign_->setToolTip(tr("Open Align View for Set A"));

    btnSetAJump_ = new QPushButton(tr("Jump"), headerSetA_);
    btnSetAJump_->setObjectName(QStringLiteral("warningActionButton"));
    btnSetAJump_->setCursor(Qt::PointingHandCursor);
    btnSetAJump_->setToolTip(tr("Jump to first merge warning in Set A"));
    btnSetAJump_->hide();

    setARow1->addWidget(lblSetATitle);
    setARow1->addStretch(1);
    setARow1->addWidget(chkCompactSyncA_);
    setARow1->addWidget(btnSetAAlign_);
    setARow1->addWidget(btnSetAJump_);

    auto *setARow2 = new QHBoxLayout();
    setARow2->setSpacing(4);
    lblCompactSetACounts_ = new QLabel(tr("Src: 0 | Trn: 0 | Issues: 0"), headerSetA_);
    lblCompactSetACounts_->setObjectName(QStringLiteral("panelHeaderMeta"));
    lblCompactSetACounts_->setMinimumWidth(0);
    lblCompactSetACounts_->setCursor(Qt::PointingHandCursor);
    lblCompactSetACounts_->setToolTip(tr("Click to open Align View for Set A"));
    lblCompactSetACounts_->installEventFilter(this);
    setARow2->addWidget(lblCompactSetACounts_, 1);

    headerSetALayout->addLayout(setARow1);
    headerSetALayout->addLayout(setARow2);

    compactSetASplitter_ = new QSplitter(Qt::Vertical, colSetA);
    compactSetASplitter_->setChildrenCollapsible(false);

    colSetALayout->addWidget(headerSetA_);
    colSetALayout->addWidget(compactSetASplitter_, 1);

    // ==== Column 2: Embedded Selective Replace (3 panels) ====
    auto *colSr = new QWidget(compactColumnsSplitter_);
    auto *colSrLayout = new QVBoxLayout(colSr);
    colSrLayout->setContentsMargins(0, 0, 0, 0);
    colSrLayout->setSpacing(0);

    srBar_ = new QWidget(colSr);
    srBar_->setObjectName(QStringLiteral("selectiveReplaceBar"));
    srBar_->setAttribute(Qt::WA_StyledBackground, true);
    auto *srBarLayout = new QVBoxLayout(srBar_);
    srBarLayout->setContentsMargins(6, 3, 6, 3);
    srBarLayout->setSpacing(3);

    auto *srRow1 = new QHBoxLayout();
    srRow1->setSpacing(4);
    auto *lblSrMarker = new QLabel(tr("Marker:"), srBar_);
    editCompactSrMarker_ = new QLineEdit(srBar_);
    editCompactSrMarker_->setPlaceholderText(tr("Marker (e.g. [Placeholder])"));
    editCompactSrMarker_->setClearButtonEnabled(true);
    editCompactSrMarker_->setMinimumWidth(50);

    btnCompactSrReplace_ = new QPushButton(tr("Replace"), srBar_);
    btnCompactSrReplace_->setObjectName(QStringLiteral("headerButton"));
    btnCompactSrReplace_->setCursor(Qt::PointingHandCursor);
    btnCompactSrReplace_->setToolTip(
        tr("Replace each Base line containing Marker with the same line number from Reference"));

    btnCompactSrClear_ = new QPushButton(tr("Clear All"), srBar_);
    btnCompactSrClear_->setObjectName(QStringLiteral("headerButton"));
    btnCompactSrClear_->setCursor(Qt::PointingHandCursor);
    btnCompactSrClear_->setToolTip(
        tr("Clear Base, Reference, and Result while keeping the saved Marker"));

    srRow1->addWidget(lblSrMarker);
    srRow1->addWidget(editCompactSrMarker_, 1);
    srRow1->addWidget(btnCompactSrReplace_);
    srRow1->addWidget(btnCompactSrClear_);

    auto *srRow2 = new QHBoxLayout();
    srRow2->setSpacing(6);
    chkCompactSrMatchCase_ = new QCheckBox(tr("Match case"), srBar_);
    chkCompactSrHighlight_ = new QCheckBox(tr("Highlight"), srBar_);
    chkCompactSrHighlight_->setChecked(true);
    chkCompactSrHighlight_->setToolTip(tr("Highlight replaced lines in Base and Result"));
    chkCompactSrSync_ = new QCheckBox(tr("Sync"), srBar_);
    chkCompactSrSync_->setChecked(true);
    chkCompactSrSync_->setToolTip(tr("Synchronize active line across Base, Reference, and Result only"));

    lblCompactSrStatus_ = new QLabel(tr("Ready"), srBar_);
    lblCompactSrStatus_->setObjectName(QStringLiteral("panelHeaderMeta"));
    lblCompactSrStatus_->setMinimumWidth(0);
    lblCompactSrStatus_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    srRow2->addWidget(chkCompactSrMatchCase_);
    srRow2->addWidget(chkCompactSrHighlight_);
    srRow2->addWidget(chkCompactSrSync_);
    srRow2->addWidget(lblCompactSrStatus_, 1);

    srBarLayout->addLayout(srRow1);
    srBarLayout->addLayout(srRow2);

    compactSrSplitter_ = new QSplitter(Qt::Vertical, colSr);
    compactSrSplitter_->setChildrenCollapsible(false);

    srBase_ = new EditorBox(tr("1. Base Text (Target)"), compactSrSplitter_);
    srReference_ = new EditorBox(tr("2. Reference Text (Source)"), compactSrSplitter_);
    srResult_ = new EditorBox(tr("3. Result"), compactSrSplitter_);
    compactSrSplitter_->addWidget(srBase_);
    compactSrSplitter_->addWidget(srReference_);
    compactSrSplitter_->addWidget(srResult_);

    colSrLayout->addWidget(srBar_);
    colSrLayout->addWidget(compactSrSplitter_, 1);

    // ==== Column 3: Set B (independent mirror of Set A with templatesB_) ====
    auto *colSetB = new QWidget(compactColumnsSplitter_);
    auto *colSetBLayout = new QVBoxLayout(colSetB);
    colSetBLayout->setContentsMargins(0, 0, 0, 0);
    colSetBLayout->setSpacing(0);

    headerSetB_ = new QWidget(colSetB);
    headerSetB_->setObjectName(QStringLiteral("selectiveReplaceBar"));
    headerSetB_->setAttribute(Qt::WA_StyledBackground, true);
    auto *headerSetBLayout = new QVBoxLayout(headerSetB_);
    headerSetBLayout->setContentsMargins(6, 3, 6, 3);
    headerSetBLayout->setSpacing(3);

    auto *setBRow1 = new QHBoxLayout();
    setBRow1->setSpacing(4);
    auto *lblSetBTitle = new QLabel(tr("Set B"), headerSetB_);
    lblSetBTitle->setObjectName(QStringLiteral("panelHeaderTitle"));

    chkSyncB_ = new QCheckBox(tr("Sync"), headerSetB_);
    chkSyncB_->setChecked(true);
    chkSyncB_->setToolTip(tr("Synchronize active line across Set B panels only"));

    btnSetBAlign_ = new QPushButton(tr("Align"), headerSetB_);
    btnSetBAlign_->setObjectName(QStringLiteral("headerButton"));
    btnSetBAlign_->setCursor(Qt::PointingHandCursor);
    btnSetBAlign_->setToolTip(tr("Open Align View for Set B"));

    btnSetBJump_ = new QPushButton(tr("Jump"), headerSetB_);
    btnSetBJump_->setObjectName(QStringLiteral("warningActionButton"));
    btnSetBJump_->setCursor(Qt::PointingHandCursor);
    btnSetBJump_->setToolTip(tr("Jump to first merge warning in Set B"));
    btnSetBJump_->hide();

    setBRow1->addWidget(lblSetBTitle);
    setBRow1->addStretch(1);
    setBRow1->addWidget(chkSyncB_);
    setBRow1->addWidget(btnSetBAlign_);
    setBRow1->addWidget(btnSetBJump_);

    auto *setBRow2 = new QHBoxLayout();
    setBRow2->setSpacing(4);
    lblSetBCounts_ = new QLabel(tr("Src: 0 | Trn: 0 | Issues: 0"), headerSetB_);
    lblSetBCounts_->setObjectName(QStringLiteral("panelHeaderMeta"));
    lblSetBCounts_->setMinimumWidth(0);
    lblSetBCounts_->setCursor(Qt::PointingHandCursor);
    lblSetBCounts_->setToolTip(tr("Click to open Align View for Set B"));
    lblSetBCounts_->installEventFilter(this);
    setBRow2->addWidget(lblSetBCounts_, 1);

    headerSetBLayout->addLayout(setBRow1);
    headerSetBLayout->addLayout(setBRow2);

    compactSetBSplitter_ = new QSplitter(Qt::Vertical, colSetB);
    compactSetBSplitter_->setChildrenCollapsible(false);

    txtSourceHtmlB_ = new EditorBox(tr("1. Source HTML"), compactSetBSplitter_);
    txtSourceHtmlB_->setPrimaryAction(
        tr("Extract"),
        tr("Extract text from Set B Source HTML into panel 2"),
        ActionIcon::Extract);

    txtExtractedSourceB_ = new EditorBox(tr("2. Extracted Source"), compactSetBSplitter_);
    txtExtractedSourceB_->setPrimaryAction(
        tr("Split View"),
        tr("Open Set B panels 2 and 3 side by side in a focused window"),
        ActionIcon::SplitView);

    txtTranslationB_ = new EditorBox(tr("3. Translation"), compactSetBSplitter_);
    txtTranslationB_->setPrimaryAction(
        tr("Merge"),
        tr("Merge Set B Translation into Set B Final HTML"),
        ActionIcon::Merge);

    txtFinalHtmlB_ = new EditorBox(tr("4. Final HTML"), compactSetBSplitter_);
    txtFinalHtmlB_->setPrimaryAction(
        tr("Delete All"),
        tr("Clear all four Set B panels and reset Set B extraction"),
        ActionIcon::DeleteAll);

    compactSetBSplitter_->addWidget(txtSourceHtmlB_);
    compactSetBSplitter_->addWidget(txtExtractedSourceB_);
    compactSetBSplitter_->addWidget(txtTranslationB_);
    compactSetBSplitter_->addWidget(txtFinalHtmlB_);

    colSetBLayout->addWidget(headerSetB_);
    colSetBLayout->addWidget(compactSetBSplitter_, 1);

    compactColumnsSplitter_->addWidget(colSetA);
    compactColumnsSplitter_->addWidget(colSr);
    compactColumnsSplitter_->addWidget(colSetB);
    compactColumnsSplitter_->setStretchFactor(0, 1);
    compactColumnsSplitter_->setStretchFactor(1, 1);
    compactColumnsSplitter_->setStretchFactor(2, 1);
    pageLayout->addWidget(compactColumnsSplitter_, 1);

    // ---- Set A compact header connections ----
    connect(btnSetAAlign_, &QPushButton::clicked, this, [this]() { openAlignDialog(false); });
    connect(btnSetAJump_, &QPushButton::clicked, this, &MainWindow::jumpToFirstIssue);

    // ---- Compact Selective Replace connections ----
    connect(editCompactSrMarker_, &QLineEdit::returnPressed,
            this, &MainWindow::runCompactSelectiveReplace);
    connect(editCompactSrMarker_, &QLineEdit::textChanged, this, [this](const QString &) {
        saveCompactSrPreferences();
    });
    connect(chkCompactSrMatchCase_, &QCheckBox::toggled, this, [this](bool) {
        saveCompactSrPreferences();
    });
    connect(chkCompactSrHighlight_, &QCheckBox::toggled,
            this, &MainWindow::onCompactSrHighlightToggled);
    connect(chkCompactSrSync_, &QCheckBox::toggled,
            this, &MainWindow::onCompactSrSyncToggled);
    connect(btnCompactSrReplace_, &QPushButton::clicked,
            this, &MainWindow::runCompactSelectiveReplace);
    connect(btnCompactSrClear_, &QPushButton::clicked,
            this, &MainWindow::clearCompactSelectiveReplace);

    for (EditorBox *box : compactSrEditors()) {
        connect(box, &EditorBox::cursorLineChanged, this, [this, box](int line) {
            if (box->hasEditorFocus())
                syncCompactSrToLine(box, line);
        });
    }

    // ---- Set B connections ----
    connect(chkSyncB_, &QCheckBox::toggled, this, &MainWindow::setSyncBEnabled);
    connect(btnSetBAlign_, &QPushButton::clicked, this, [this]() { openAlignDialogB(false); });
    connect(btnSetBJump_, &QPushButton::clicked, this, &MainWindow::jumpToFirstIssueB);
    connect(txtSourceHtmlB_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::extractSourceTextB);
    connect(txtSourceHtmlB_, &EditorBox::clearedByButton,
            this, [this]() { onSourceHtmlCleared(false); });
    connect(txtExtractedSourceB_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::openSplitViewDialogB);
    connect(txtTranslationB_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::mergeTranslationB);
    connect(txtFinalHtmlB_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::deleteAllB);

    for (EditorBox *box : setBEditors()) {
        connect(box, &EditorBox::cursorLineChanged, this, [this, box](int line) {
            onEditorBCursorLineChanged(box, line);
        });
        connect(box, &EditorBox::contentChanged, this, [this, box]() {
            if (!isSyncingFromAlignB_ && !isSyncingFromSplitB_) {
                countsDebounceTimerB_->start();
                if (box == txtExtractedSourceB_ || box == txtTranslationB_)
                    refreshSplitViewBIfOpen();
            }
        });
    }

    syncCompactHeaderHeights();
}

void MainWindow::syncCompactHeaderHeights()
{
    if (!headerSetA_ || !srBar_ || !headerSetB_)
        return;

    for (QWidget *bar : {headerSetA_, srBar_, headerSetB_}) {
        bar->ensurePolished();
        bar->setMinimumHeight(0);
        bar->setMaximumHeight(QWIDGETSIZE_MAX);
    }

    auto measureBarHeight = [](QWidget *bar, QPushButton *alignBtn, QPushButton *jumpBtn) {
        int h = bar->sizeHint().height();
        // Reserve room for the optional Jump button so showing/hiding it never shifts panels vertically.
        if (alignBtn && jumpBtn && jumpBtn->isHidden()) {
            const int extra = jumpBtn->sizeHint().height() - alignBtn->sizeHint().height();
            if (extra > 0)
                h += extra;
        }
        return h;
    };

    const int targetHeight = std::max({
        measureBarHeight(headerSetA_, btnSetAAlign_, btnSetAJump_),
        srBar_->sizeHint().height(),
        measureBarHeight(headerSetB_, btnSetBAlign_, btnSetBJump_)
    });

    for (QWidget *bar : {headerSetA_, srBar_, headerSetB_})
        bar->setFixedHeight(targetHeight);
}

void MainWindow::setupStatusBar()
{
    lblStatusCounts_ = new QLabel(tr("Src: 0 | Trn: 0"), statusBar());
    lblStatusCounts_->setObjectName(QStringLiteral("statusSegmentClickable"));
    lblStatusCounts_->setCursor(Qt::PointingHandCursor);
    lblStatusCounts_->setToolTip(tr("Click to open Align View (Set A)"));
    lblStatusCounts_->installEventFilter(this);

    lblStatusIssues_ = new QLabel(tr("Issues: 0"), statusBar());
    lblStatusIssues_->setObjectName(QStringLiteral("statusSegmentClickable"));
    lblStatusIssues_->setCursor(Qt::PointingHandCursor);
    lblStatusIssues_->setToolTip(tr("Click to inspect issues in Align View (Set A)"));
    lblStatusIssues_->installEventFilter(this);

    statusBar()->addPermanentWidget(lblStatusCounts_);
    statusBar()->addPermanentWidget(lblStatusIssues_);
}

void MainWindow::applyEditorPreferences()
{
    const QFont editorFont(settings_.editorFontFamily, settings_.editorFontSize);
    for (EditorBox *box : allEditors()) {
        box->setEditorFont(editorFont);
        box->setWordWrapEnabled(settings_.wordWrap);
        box->setSearchBarAlwaysVisible(settings_.alwaysShowSearchBar);
    }
    if (alignDialog_)
        alignDialog_->view()->setEditorFont(editorFont);
    if (alignDialogB_)
        alignDialogB_->view()->setEditorFont(editorFont);
    if (splitViewDialog_) {
        splitViewDialog_->applyEditorPreferences(
            editorFont, settings_.wordWrap, settings_.alwaysShowSearchBar, settings_.syncLinesEnabled);
    }
    if (splitViewDialogB_) {
        splitViewDialogB_->applyEditorPreferences(
            editorFont, settings_.wordWrap, settings_.alwaysShowSearchBar, syncSetBEnabled_);
    }
    if (selectiveReplaceDialog_) {
        selectiveReplaceDialog_->applyEditorPreferences(
            editorFont, settings_.wordWrap, settings_.alwaysShowSearchBar);
    }
}

void MainWindow::applyCurrentTheme()
{
    activeTheme_ = ThemeManager::applyTheme(settings_.themeMode);

    if (actExtract_)
        actExtract_->setIcon(ThemeManager::makeActionIcon(ActionIcon::Extract, activeTheme_.iconColor));
    if (actMerge_)
        actMerge_->setIcon(ThemeManager::makeActionIcon(ActionIcon::Merge, activeTheme_.iconColor));
    if (actSplitView_)
        actSplitView_->setIcon(ThemeManager::makeActionIcon(ActionIcon::SplitView, activeTheme_.iconColor));
    if (actDeleteAll_)
        actDeleteAll_->setIcon(ThemeManager::makeActionIcon(ActionIcon::DeleteAll, activeTheme_.iconColor));
    if (actDeleteAllB_)
        actDeleteAllB_->setIcon(ThemeManager::makeActionIcon(ActionIcon::DeleteAll, activeTheme_.iconColor));
    if (actResetWorkspace_)
        actResetWorkspace_->setIcon(ThemeManager::makeActionIcon(ActionIcon::DeleteAll, activeTheme_.iconColor));

    for (EditorBox *box : allEditors())
        box->applyTheme(activeTheme_);

    if (alignDialog_)
        alignDialog_->view()->applyTheme(activeTheme_);
    if (alignDialogB_)
        alignDialogB_->view()->applyTheme(activeTheme_);
    if (splitViewDialog_)
        splitViewDialog_->applyTheme(activeTheme_);
    if (splitViewDialogB_)
        splitViewDialogB_->applyTheme(activeTheme_);
    if (selectiveReplaceDialog_)
        selectiveReplaceDialog_->applyTheme(activeTheme_);

    syncCompactHeaderHeights();
}

void MainWindow::adjustGlobalFontSize(int deltaPt)
{
    const int nextSize = std::clamp(settings_.editorFontSize + deltaPt, 6, 36);
    if (nextSize == settings_.editorFontSize)
        return;

    settings_.editorFontSize = nextSize;
    settings_.save();
    applyEditorPreferences();
    statusBar()->showMessage(tr("Editor font size: %1 pt").arg(settings_.editorFontSize), 1500);
}

void MainWindow::updateWarningBar(const QString &message, bool visible)
{
    setAHasWarning_ = visible;
    lblWarningText_->setText(message);
    warningBarWidget_->setVisible(visible && !compactMode_);
    btnWarningJump_->setVisible(firstIssueLine_ > 0);
    if (btnSetAJump_)
        btnSetAJump_->setVisible(firstIssueLine_ > 0);
}

void MainWindow::updateStatusBarCounters(const AlignCounts &counts)
{
    lastCounts_ = counts;

    const QString countText = (counts.sourceCount != counts.translationCount)
                                  ? tr("Src: %1 | Trn: %2 (!)")
                                        .arg(counts.sourceCount)
                                        .arg(counts.translationCount)
                                  : tr("Src: %1 | Trn: %2")
                                        .arg(counts.sourceCount)
                                        .arg(counts.translationCount);
    lblStatusCounts_->setText(countText);
    lblStatusIssues_->setText(tr("Issues: %1").arg(counts.issueCount));

    if (lblCompactSetACounts_) {
        lblCompactSetACounts_->setText(
            tr("%1 | Issues: %2").arg(countText).arg(counts.issueCount));
    }
    if (btnSetAJump_)
        btnSetAJump_->setVisible(firstIssueLine_ > 0);
}

void MainWindow::updateSetBCounters(const AlignCounts &counts)
{
    lastCountsB_ = counts;
    if (!lblSetBCounts_)
        return;

    const QString countText = (counts.sourceCount != counts.translationCount)
                                  ? tr("Src: %1 | Trn: %2 (!) | Issues: %3")
                                        .arg(counts.sourceCount)
                                        .arg(counts.translationCount)
                                        .arg(counts.issueCount)
                                  : tr("Src: %1 | Trn: %2 | Issues: %3")
                                        .arg(counts.sourceCount)
                                        .arg(counts.translationCount)
                                        .arg(counts.issueCount);
    lblSetBCounts_->setText(countText);
    if (btnSetBJump_)
        btnSetBJump_->setVisible(firstIssueLineB_ > 0);
}

void MainWindow::captureStandardSplitters()
{
    savedStandardRowsSplitter_ = rowsSplitter_->saveState();
    savedStandardTopSplitter_ = topRowSplitter_->saveState();
    savedStandardBottomSplitter_ = bottomRowSplitter_->saveState();
}

void MainWindow::restoreStandardSplitters()
{
    if (!savedStandardRowsSplitter_.isEmpty())
        rowsSplitter_->restoreState(savedStandardRowsSplitter_);
    else
        rowsSplitter_->setSizes({340, 340});

    if (!savedStandardTopSplitter_.isEmpty())
        topRowSplitter_->restoreState(savedStandardTopSplitter_);
    else
        topRowSplitter_->setSizes({560, 560});

    if (!savedStandardBottomSplitter_.isEmpty())
        bottomRowSplitter_->restoreState(savedStandardBottomSplitter_);
    else
        bottomRowSplitter_->setSizes({560, 560});
}

void MainWindow::captureCompactSplitters()
{
    savedCompactColumnsSplitter_ = compactColumnsSplitter_->saveState();
    savedCompactSetASplitter_ = compactSetASplitter_->saveState();
    savedCompactSrSplitter_ = compactSrSplitter_->saveState();
    savedCompactSetBSplitter_ = compactSetBSplitter_->saveState();
}

void MainWindow::restoreCompactSplitters()
{
    if (!savedCompactColumnsSplitter_.isEmpty())
        compactColumnsSplitter_->restoreState(savedCompactColumnsSplitter_);
    else
        compactColumnsSplitter_->setSizes({400, 380, 400});

    if (!savedCompactSetASplitter_.isEmpty())
        compactSetASplitter_->restoreState(savedCompactSetASplitter_);
    else
        compactSetASplitter_->setSizes({180, 180, 180, 180});

    if (!savedCompactSrSplitter_.isEmpty())
        compactSrSplitter_->restoreState(savedCompactSrSplitter_);
    else
        compactSrSplitter_->setSizes({240, 240, 240});

    if (!savedCompactSetBSplitter_.isEmpty())
        compactSetBSplitter_->restoreState(savedCompactSetBSplitter_);
    else
        compactSetBSplitter_->setSizes({180, 180, 180, 180});
}

void MainWindow::loadLayoutState()
{
    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    if (store.contains(QStringLiteral("geometry")))
        restoreGeometry(store.value(QStringLiteral("geometry")).toByteArray());

    savedStandardRowsSplitter_ = store.value(QStringLiteral("rowsSplitter")).toByteArray();
    savedStandardTopSplitter_ = store.value(QStringLiteral("topRowSplitter")).toByteArray();
    savedStandardBottomSplitter_ = store.value(QStringLiteral("bottomRowSplitter")).toByteArray();

    savedCompactColumnsSplitter_ = store.value(QStringLiteral("compactColumnsSplitter")).toByteArray();
    savedCompactSetASplitter_ = store.value(QStringLiteral("compactSetASplitter")).toByteArray();
    savedCompactSrSplitter_ = store.value(QStringLiteral("compactSrSplitter")).toByteArray();
    savedCompactSetBSplitter_ = store.value(QStringLiteral("compactSetBSplitter")).toByteArray();
    store.endGroup();

    restoreStandardSplitters();

    store.beginGroup(QStringLiteral("CompactMode"));
    syncSetBEnabled_ = store.value(QStringLiteral("syncSetB"), true).toBool();
    const bool restoreCompact = store.value(QStringLiteral("enabled"), false).toBool();
    wasMaximizedBeforeCompact_ = store.value(QStringLiteral("wasMaximizedBeforeCompact"), false).toBool();
    store.endGroup();

    if (chkSyncB_) {
        const QSignalBlocker blocker(chkSyncB_);
        chkSyncB_->setChecked(syncSetBEnabled_);
    }

    if (restoreCompact) {
        preCompactNormalGeometry_ = saveGeometry();
        applyCompactMode(true, true);
    }
}

void MainWindow::saveLayoutState()
{
    if (compactMode_)
        captureCompactSplitters();
    else
        captureStandardSplitters();

    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    if (!compactMode_)
        store.setValue(QStringLiteral("geometry"), saveGeometry());
    else if (!preCompactNormalGeometry_.isEmpty())
        store.setValue(QStringLiteral("geometry"), preCompactNormalGeometry_);

    if (!savedStandardRowsSplitter_.isEmpty())
        store.setValue(QStringLiteral("rowsSplitter"), savedStandardRowsSplitter_);
    if (!savedStandardTopSplitter_.isEmpty())
        store.setValue(QStringLiteral("topRowSplitter"), savedStandardTopSplitter_);
    if (!savedStandardBottomSplitter_.isEmpty())
        store.setValue(QStringLiteral("bottomRowSplitter"), savedStandardBottomSplitter_);

    if (!savedCompactColumnsSplitter_.isEmpty())
        store.setValue(QStringLiteral("compactColumnsSplitter"), savedCompactColumnsSplitter_);
    if (!savedCompactSetASplitter_.isEmpty())
        store.setValue(QStringLiteral("compactSetASplitter"), savedCompactSetASplitter_);
    if (!savedCompactSrSplitter_.isEmpty())
        store.setValue(QStringLiteral("compactSrSplitter"), savedCompactSrSplitter_);
    if (!savedCompactSetBSplitter_.isEmpty())
        store.setValue(QStringLiteral("compactSetBSplitter"), savedCompactSetBSplitter_);
    store.endGroup();

    store.beginGroup(QStringLiteral("CompactMode"));
    store.setValue(QStringLiteral("enabled"), compactMode_);
    store.setValue(QStringLiteral("wasMaximizedBeforeCompact"), wasMaximizedBeforeCompact_);
    store.setValue(QStringLiteral("syncSetB"), syncSetBEnabled_);
    store.endGroup();
}

void MainWindow::setCompactMode(bool enabled)
{
    applyCompactMode(enabled, false);
}

void MainWindow::applyCompactMode(bool enabled, bool isStartupRestore)
{
    if (enabled == compactMode_)
        return;

    if (actCompactMode_) {
        const QSignalBlocker blocker(actCompactMode_);
        actCompactMode_->setChecked(enabled);
    }

    if (enabled) {
        if (!isStartupRestore) {
            wasMaximizedBeforeCompact_ = isMaximized();
            if (!wasMaximizedBeforeCompact_)
                preCompactNormalGeometry_ = saveGeometry();
            captureStandardSplitters();
        }

        for (EditorBox *box : setAEditors()) {
            compactSetASplitter_->addWidget(box);
            box->show();
        }

        loadCompactSrPreferences();
        applyCompactSrHighlights();

        compactMode_ = true;
        if (menuCornerWidget_)
            menuCornerWidget_->show();
        if (warningBarWidget_)
            warningBarWidget_->hide();
        if (lblStatusCounts_)
            lblStatusCounts_->hide();
        if (lblStatusIssues_)
            lblStatusIssues_->hide();

        workspaceStack_->setCurrentWidget(compactPage_);
        restoreCompactSplitters();
        syncCompactHeaderHeights();

        if (isStartupRestore)
            setWindowState(windowState() | Qt::WindowMaximized);
        else
            showMaximized();

        if (!isStartupRestore)
            statusBar()->showMessage(tr("Compact Mode enabled (11 panels)"), 2500);
    } else {
        captureCompactSplitters();

        topRowSplitter_->addWidget(txtSourceHtml_);
        topRowSplitter_->addWidget(txtExtractedSource_);
        bottomRowSplitter_->addWidget(txtTranslation_);
        bottomRowSplitter_->addWidget(txtFinalHtml_);
        for (EditorBox *box : setAEditors())
            box->show();

        compactMode_ = false;
        if (menuCornerWidget_)
            menuCornerWidget_->hide();
        if (warningBarWidget_)
            warningBarWidget_->setVisible(setAHasWarning_);
        if (lblStatusCounts_)
            lblStatusCounts_->show();
        if (lblStatusIssues_)
            lblStatusIssues_->show();

        workspaceStack_->setCurrentWidget(rowsSplitter_);
        restoreStandardSplitters();

        if (!wasMaximizedBeforeCompact_) {
            showNormal();
            if (!preCompactNormalGeometry_.isEmpty())
                restoreGeometry(preCompactNormalGeometry_);
        }
        statusBar()->showMessage(tr("Standard Mode restored"), 2500);
    }
}

void MainWindow::recomputeCountsFromEditors()
{
    const QStringList srcLines = splitEditorLines(txtExtractedSource_->text());
    const QStringList trnLines = splitEditorLines(txtTranslation_->text());
    updateStatusBarCounters(AlignViewWidget::computeCounts(srcLines, trnLines, templates_));
}

void MainWindow::recomputeSetBCounts()
{
    const QStringList srcLines = splitEditorLines(txtExtractedSourceB_->text());
    const QStringList trnLines = splitEditorLines(txtTranslationB_->text());
    updateSetBCounters(AlignViewWidget::computeCounts(srcLines, trnLines, templatesB_));
}

void MainWindow::refreshAlignDialogIfOpen()
{
    if (!alignDialog_ || !alignDialog_->isVisible())
        return;

    const QStringList srcLines = splitEditorLines(txtExtractedSource_->text());
    const QStringList trnLines = splitEditorLines(txtTranslation_->text());
    alignDialog_->view()->loadData(srcLines, trnLines, templates_);
}

void MainWindow::refreshAlignDialogBIfOpen()
{
    if (!alignDialogB_ || !alignDialogB_->isVisible())
        return;

    const QStringList srcLines = splitEditorLines(txtExtractedSourceB_->text());
    const QStringList trnLines = splitEditorLines(txtTranslationB_->text());
    alignDialogB_->view()->loadData(srcLines, trnLines, templatesB_);
}

void MainWindow::refreshSplitViewIfOpen()
{
    if (!splitViewDialog_ || !splitViewDialog_->isVisible() || isSyncingFromSplit_)
        return;

    splitViewDialog_->syncFromMain(txtExtractedSource_->text(), txtTranslation_->text());
}

void MainWindow::refreshSplitViewBIfOpen()
{
    if (!splitViewDialogB_ || !splitViewDialogB_->isVisible() || isSyncingFromSplitB_)
        return;

    splitViewDialogB_->syncFromMain(txtExtractedSourceB_->text(), txtTranslationB_->text());
}

void MainWindow::syncAllEditorsToLine(int oneBasedLine, EditorBox *origin)
{
    if (isSyncingLines_ || oneBasedLine < 1)
        return;

    isSyncingLines_ = true;
    for (EditorBox *box : setAEditors()) {
        box->setActiveSyncLine(oneBasedLine);
        if (box != origin)
            box->scrollToLineVisible(oneBasedLine);
    }
    isSyncingLines_ = false;
}

void MainWindow::syncSetBEditorsToLine(int oneBasedLine, EditorBox *origin)
{
    if (isSyncingLinesB_ || oneBasedLine < 1)
        return;

    isSyncingLinesB_ = true;
    for (EditorBox *box : setBEditors()) {
        box->setActiveSyncLine(oneBasedLine);
        if (box != origin)
            box->scrollToLineVisible(oneBasedLine);
    }
    isSyncingLinesB_ = false;
}

void MainWindow::clearAllActiveSyncLines()
{
    for (EditorBox *box : setAEditors())
        box->setActiveSyncLine(-1);
    if (splitViewDialog_)
        splitViewDialog_->clearActiveSyncLines();
}

void MainWindow::clearSetBActiveSyncLines()
{
    for (EditorBox *box : setBEditors())
        box->setActiveSyncLine(-1);
    if (splitViewDialogB_)
        splitViewDialogB_->clearActiveSyncLines();
}

void MainWindow::onEditorCursorLineChanged(EditorBox *sourceBox, int oneBasedLine)
{
    if (!sourceBox || !sourceBox->hasEditorFocus())
        return;

    if (settings_.syncLinesEnabled && !isSyncingLines_) {
        syncAllEditorsToLine(oneBasedLine, sourceBox);
        if (splitViewDialog_ && splitViewDialog_->isVisible())
            splitViewDialog_->setActiveSyncLine(oneBasedLine);
    }
}

void MainWindow::onEditorBCursorLineChanged(EditorBox *sourceBox, int oneBasedLine)
{
    if (!sourceBox || !sourceBox->hasEditorFocus())
        return;

    if (syncSetBEnabled_ && !isSyncingLinesB_) {
        syncSetBEditorsToLine(oneBasedLine, sourceBox);
        if (splitViewDialogB_ && splitViewDialogB_->isVisible())
            splitViewDialogB_->setActiveSyncLine(oneBasedLine);
    }
}

void MainWindow::setSyncLinesEnabled(bool enabled)
{
    settings_.syncLinesEnabled = enabled;
    settings_.save();

    if (actSyncLines_) {
        const QSignalBlocker blocker(actSyncLines_);
        actSyncLines_->setChecked(enabled);
    }
    if (chkCompactSyncA_) {
        const QSignalBlocker blocker(chkCompactSyncA_);
        chkCompactSyncA_->setChecked(enabled);
    }

    if (enabled) {
        EditorBox *focused = nullptr;
        for (EditorBox *box : setAEditors()) {
            if (box->hasEditorFocus()) {
                focused = box;
                break;
            }
        }
        if (!focused)
            focused = txtExtractedSource_;
        syncAllEditorsToLine(focused->currentLineNumber(), focused);
        if (splitViewDialog_) {
            splitViewDialog_->applyEditorPreferences(
                QFont(settings_.editorFontFamily, settings_.editorFontSize),
                settings_.wordWrap,
                settings_.alwaysShowSearchBar,
                true);
            splitViewDialog_->setActiveSyncLine(focused->currentLineNumber());
        }
        statusBar()->showMessage(tr("Set A line sync enabled"), 2200);
    } else {
        clearAllActiveSyncLines();
        if (splitViewDialog_) {
            splitViewDialog_->applyEditorPreferences(
                QFont(settings_.editorFontFamily, settings_.editorFontSize),
                settings_.wordWrap,
                settings_.alwaysShowSearchBar,
                false);
        }
        statusBar()->showMessage(tr("Set A line sync disabled"), 2200);
    }
}

void MainWindow::setSyncBEnabled(bool enabled)
{
    syncSetBEnabled_ = enabled;

    QSettings store;
    store.beginGroup(QStringLiteral("CompactMode"));
    store.setValue(QStringLiteral("syncSetB"), syncSetBEnabled_);
    store.endGroup();

    if (!enabled) {
        clearSetBActiveSyncLines();
        if (splitViewDialogB_) {
            splitViewDialogB_->applyEditorPreferences(
                QFont(settings_.editorFontFamily, settings_.editorFontSize),
                settings_.wordWrap,
                settings_.alwaysShowSearchBar,
                false);
        }
        statusBar()->showMessage(tr("Set B line sync disabled"), 2200);
        return;
    }

    EditorBox *focused = nullptr;
    for (EditorBox *box : setBEditors()) {
        if (box->hasEditorFocus()) {
            focused = box;
            break;
        }
    }
    if (!focused)
        focused = txtExtractedSourceB_;
    syncSetBEditorsToLine(focused->currentLineNumber(), focused);
    if (splitViewDialogB_) {
        splitViewDialogB_->applyEditorPreferences(
            QFont(settings_.editorFontFamily, settings_.editorFontSize),
            settings_.wordWrap,
            settings_.alwaysShowSearchBar,
            true);
        splitViewDialogB_->setActiveSyncLine(focused->currentLineNumber());
    }
    statusBar()->showMessage(tr("Set B line sync enabled"), 2200);
}

void MainWindow::openAlignDialog(bool focusIssues)
{
    if (!alignDialog_) {
        alignDialog_ = new AlignDialog(QStringLiteral("align"), this);
        alignDialog_->setWindowTitle(tr("Align View (Set A)"));
        alignDialog_->view()->setEditorFont(
            QFont(settings_.editorFontFamily, settings_.editorFontSize));
        alignDialog_->view()->applyTheme(activeTheme_);

        connect(alignDialog_->view(), &AlignViewWidget::translationModified,
                this, &MainWindow::onAlignTranslationModified);
        connect(alignDialog_->view(), &AlignViewWidget::jumpToEditorLineRequested,
                this, &MainWindow::onAlignJumpToEditor);
        connect(alignDialog_->view(), &AlignViewWidget::countsUpdated,
                this, &MainWindow::onAlignCountsUpdated);
    }

    const QStringList srcLines = splitEditorLines(txtExtractedSource_->text());
    const QStringList trnLines = splitEditorLines(txtTranslation_->text());

    alignDialog_->view()->loadData(srcLines, trnLines, templates_);
    alignDialog_->view()->setFilterMode(focusIssues ? AlignFilterMode::Issues
                                                    : AlignFilterMode::All);
    alignDialog_->show();
    alignDialog_->raise();
    alignDialog_->activateWindow();
}

void MainWindow::openAlignDialogB(bool focusIssues)
{
    if (!alignDialogB_) {
        alignDialogB_ = new AlignDialog(QStringLiteral("alignB"), this);
        alignDialogB_->setWindowTitle(tr("Align View (Set B)"));
        alignDialogB_->view()->setEditorFont(
            QFont(settings_.editorFontFamily, settings_.editorFontSize));
        alignDialogB_->view()->applyTheme(activeTheme_);

        connect(alignDialogB_->view(), &AlignViewWidget::translationModified,
                this, &MainWindow::onAlignTranslationBModified);
        connect(alignDialogB_->view(), &AlignViewWidget::jumpToEditorLineRequested,
                this, &MainWindow::onAlignJumpToEditorB);
        connect(alignDialogB_->view(), &AlignViewWidget::countsUpdated,
                this, &MainWindow::onAlignCountsBUpdated);
    }

    const QStringList srcLines = splitEditorLines(txtExtractedSourceB_->text());
    const QStringList trnLines = splitEditorLines(txtTranslationB_->text());

    alignDialogB_->view()->loadData(srcLines, trnLines, templatesB_);
    alignDialogB_->view()->setFilterMode(focusIssues ? AlignFilterMode::Issues
                                                     : AlignFilterMode::All);
    alignDialogB_->show();
    alignDialogB_->raise();
    alignDialogB_->activateWindow();
}

void MainWindow::openSplitViewDialog()
{
    if (!splitViewDialog_) {
        splitViewDialog_ = new SplitViewDialog(QStringLiteral("splitView"), this);
        splitViewDialog_->setWindowTitle(tr("Split View (Set A)"));
        connect(splitViewDialog_, &SplitViewDialog::sourceTextChanged,
                this, &MainWindow::onSplitViewSourceModified);
        connect(splitViewDialog_, &SplitViewDialog::translationTextChanged,
                this, &MainWindow::onSplitViewTranslationModified);
        connect(splitViewDialog_, &SplitViewDialog::cursorLineChanged,
                this, &MainWindow::onSplitViewCursorLineChanged);
        connect(splitViewDialog_, &SplitViewDialog::openAlignRequested,
                this, [this]() { openAlignDialog(false); });
        connect(splitViewDialog_, &SplitViewDialog::fontZoomDeltaRequested,
                this, &MainWindow::adjustGlobalFontSize);
    }

    splitViewDialog_->applyEditorPreferences(
        QFont(settings_.editorFontFamily, settings_.editorFontSize),
        settings_.wordWrap,
        settings_.alwaysShowSearchBar,
        settings_.syncLinesEnabled);
    splitViewDialog_->applyTheme(activeTheme_);
    splitViewDialog_->syncFromMain(txtExtractedSource_->text(), txtTranslation_->text());

    splitViewDialog_->show();
    splitViewDialog_->raise();
    splitViewDialog_->activateWindow();
}

void MainWindow::openSplitViewDialogB()
{
    if (!splitViewDialogB_) {
        splitViewDialogB_ = new SplitViewDialog(QStringLiteral("splitViewB"), this);
        splitViewDialogB_->setWindowTitle(tr("Split View (Set B)"));
        connect(splitViewDialogB_, &SplitViewDialog::sourceTextChanged,
                this, &MainWindow::onSplitViewBSourceModified);
        connect(splitViewDialogB_, &SplitViewDialog::translationTextChanged,
                this, &MainWindow::onSplitViewBTranslationModified);
        connect(splitViewDialogB_, &SplitViewDialog::cursorLineChanged,
                this, &MainWindow::onSplitViewBCursorLineChanged);
        connect(splitViewDialogB_, &SplitViewDialog::openAlignRequested,
                this, [this]() { openAlignDialogB(false); });
        connect(splitViewDialogB_, &SplitViewDialog::fontZoomDeltaRequested,
                this, &MainWindow::adjustGlobalFontSize);
    }

    splitViewDialogB_->applyEditorPreferences(
        QFont(settings_.editorFontFamily, settings_.editorFontSize),
        settings_.wordWrap,
        settings_.alwaysShowSearchBar,
        syncSetBEnabled_);
    splitViewDialogB_->applyTheme(activeTheme_);
    splitViewDialogB_->syncFromMain(txtExtractedSourceB_->text(), txtTranslationB_->text());

    splitViewDialogB_->show();
    splitViewDialogB_->raise();
    splitViewDialogB_->activateWindow();
}

void MainWindow::openSelectiveReplaceDialog()
{
    if (!selectiveReplaceDialog_) {
        selectiveReplaceDialog_ = new SelectiveReplaceDialog(this);
        connect(selectiveReplaceDialog_, &SelectiveReplaceDialog::fontZoomDeltaRequested,
                this, &MainWindow::adjustGlobalFontSize);
        connect(selectiveReplaceDialog_, &SelectiveReplaceDialog::preferencesChanged,
                this, [this]() {
                    loadCompactSrPreferences();
                    applyCompactSrHighlights();
                    if (!chkCompactSrSync_->isChecked()) {
                        for (EditorBox *box : compactSrEditors())
                            box->setActiveSyncLine(-1);
                    }
                });
        selectiveReplaceDialog_->applyEditorPreferences(
            QFont(settings_.editorFontFamily, settings_.editorFontSize),
            settings_.wordWrap,
            settings_.alwaysShowSearchBar);
        selectiveReplaceDialog_->applyTheme(activeTheme_);
    } else {
        selectiveReplaceDialog_->reloadPreferences();
    }

    selectiveReplaceDialog_->show();
    selectiveReplaceDialog_->raise();
    selectiveReplaceDialog_->activateWindow();
}

void MainWindow::onAlignTranslationModified(const QString &joinedTranslation)
{
    isSyncingFromAlign_ = true;
    txtTranslation_->setText(joinedTranslation);
    isSyncingFromAlign_ = false;
    refreshSplitViewIfOpen();
}

void MainWindow::onAlignTranslationBModified(const QString &joinedTranslation)
{
    isSyncingFromAlignB_ = true;
    txtTranslationB_->setText(joinedTranslation);
    isSyncingFromAlignB_ = false;
    refreshSplitViewBIfOpen();
}

void MainWindow::onSplitViewSourceModified(const QString &text)
{
    if (txtExtractedSource_->text() == text)
        return;

    isSyncingFromSplit_ = true;
    txtExtractedSource_->setTextSilently(text);
    isSyncingFromSplit_ = false;
    countsDebounceTimer_->start();
}

void MainWindow::onSplitViewTranslationModified(const QString &text)
{
    if (txtTranslation_->text() == text)
        return;

    isSyncingFromSplit_ = true;
    txtTranslation_->setTextSilently(text);
    isSyncingFromSplit_ = false;
    countsDebounceTimer_->start();
}

void MainWindow::onSplitViewCursorLineChanged(int oneBasedLine)
{
    if (settings_.syncLinesEnabled && !isSyncingLines_)
        syncAllEditorsToLine(oneBasedLine, nullptr);
}

void MainWindow::onSplitViewBSourceModified(const QString &text)
{
    if (txtExtractedSourceB_->text() == text)
        return;

    isSyncingFromSplitB_ = true;
    txtExtractedSourceB_->setTextSilently(text);
    isSyncingFromSplitB_ = false;
    countsDebounceTimerB_->start();
}

void MainWindow::onSplitViewBTranslationModified(const QString &text)
{
    if (txtTranslationB_->text() == text)
        return;

    isSyncingFromSplitB_ = true;
    txtTranslationB_->setTextSilently(text);
    isSyncingFromSplitB_ = false;
    countsDebounceTimerB_->start();
}

void MainWindow::onSplitViewBCursorLineChanged(int oneBasedLine)
{
    if (syncSetBEnabled_ && !isSyncingLinesB_)
        syncSetBEditorsToLine(oneBasedLine, nullptr);
}

void MainWindow::onAlignJumpToEditor(int oneBasedLine)
{
    raise();
    activateWindow();
    txtTranslation_->jumpToLine(oneBasedLine);
    if (settings_.syncLinesEnabled) {
        syncAllEditorsToLine(oneBasedLine, txtTranslation_);
        if (splitViewDialog_ && splitViewDialog_->isVisible())
            splitViewDialog_->setActiveSyncLine(oneBasedLine);
    }
}

void MainWindow::onAlignJumpToEditorB(int oneBasedLine)
{
    raise();
    activateWindow();
    txtTranslationB_->jumpToLine(oneBasedLine);
    if (syncSetBEnabled_) {
        syncSetBEditorsToLine(oneBasedLine, txtTranslationB_);
        if (splitViewDialogB_ && splitViewDialogB_->isVisible())
            splitViewDialogB_->setActiveSyncLine(oneBasedLine);
    }
}

void MainWindow::onAlignCountsUpdated(const AlignCounts &counts)
{
    updateStatusBarCounters(counts);
}

void MainWindow::onAlignCountsBUpdated(const AlignCounts &counts)
{
    updateSetBCounters(counts);
}

void MainWindow::onSourceHtmlCleared(bool isSetA)
{
    if (isSetA) {
        templates_.clear();
        firstIssueLine_ = -1;
        txtFinalHtml_->clearWarningLines();
        updateWarningBar(QString(), false);
        recomputeCountsFromEditors();
        refreshAlignDialogIfOpen();
        statusBar()->showMessage(
            tr("Source HTML cleared (Ctrl+Z in panel 1 to undo)"), 3000);
    } else {
        templatesB_.clear();
        firstIssueLineB_ = -1;
        txtFinalHtmlB_->clearWarningLines();
        recomputeSetBCounts();
        refreshAlignDialogBIfOpen();
        statusBar()->showMessage(
            tr("[Set B] Source HTML cleared (Ctrl+Z in panel 1 to undo)"), 3000);
    }
}

void MainWindow::deleteAll()
{
    bool hasContent = false;
    for (EditorBox *box : setAEditors()) {
        if (!box->text().isEmpty()) {
            hasContent = true;
            break;
        }
    }

    if (!hasContent) {
        statusBar()->showMessage(tr("All Set A panels are already empty"), 2000);
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Delete All (Set A)"),
        tr("Clear all four Set A panels and reset the current extraction?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    for (EditorBox *box : setAEditors())
        box->clearText();

    if (alignDialog_)
        alignDialog_->view()->clearAll();
    if (splitViewDialog_)
        splitViewDialog_->syncFromMain(QString(), QString());

    templates_.clear();
    firstIssueLine_ = -1;
    updateWarningBar(QString(), false);
    updateStatusBarCounters(AlignCounts());
    statusBar()->showMessage(tr("All Set A panels deleted"), 2500);
}

void MainWindow::deleteAllB()
{
    bool hasContent = false;
    for (EditorBox *box : setBEditors()) {
        if (!box->text().isEmpty()) {
            hasContent = true;
            break;
        }
    }

    if (!hasContent) {
        statusBar()->showMessage(tr("All Set B panels are already empty"), 2000);
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Delete All (Set B)"),
        tr("Clear all four Set B panels and reset Set B extraction?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    for (EditorBox *box : setBEditors())
        box->clearText();

    if (alignDialogB_)
        alignDialogB_->view()->clearAll();
    if (splitViewDialogB_)
        splitViewDialogB_->syncFromMain(QString(), QString());

    templatesB_.clear();
    firstIssueLineB_ = -1;
    updateSetBCounters(AlignCounts());
    statusBar()->showMessage(tr("All Set B panels deleted"), 2500);
}

void MainWindow::resetWorkspace()
{
    bool hasContent = false;
    for (EditorBox *box : allEditors()) {
        if (!box->text().isEmpty()) {
            hasContent = true;
            break;
        }
    }

    if (!hasContent) {
        statusBar()->showMessage(tr("All panels are already empty"), 2000);
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Reset Workspace"),
        tr("Clear all 11 panels across Set A, Selective Replace, and Set B?\n\n"
           "Your saved Marker and preferences will be kept."),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    for (EditorBox *box : allEditors())
        box->clearText();

    if (alignDialog_)
        alignDialog_->view()->clearAll();
    if (alignDialogB_)
        alignDialogB_->view()->clearAll();
    if (splitViewDialog_)
        splitViewDialog_->syncFromMain(QString(), QString());
    if (splitViewDialogB_)
        splitViewDialogB_->syncFromMain(QString(), QString());

    templates_.clear();
    firstIssueLine_ = -1;
    templatesB_.clear();
    firstIssueLineB_ = -1;
    compactSrReplacedLines_.clear();
    compactSrMissingRefLines_.clear();
    applyCompactSrHighlights();
    lblCompactSrStatus_->setText(tr("Ready"));
    updateWarningBar(QString(), false);
    updateStatusBarCounters(AlignCounts());
    updateSetBCounters(AlignCounts());
    statusBar()->showMessage(tr("Workspace reset (Marker kept)"), 2500);
}

void MainWindow::extractForSet(EditorBox *sourceHtmlBox,
                               EditorBox *extractedBox,
                               EditorBox *finalHtmlBox,
                               QList<Katagami::LineTemplate> &templatesOut,
                               int &firstIssueLineOut,
                               bool isSetA)
{
    const QString prefix = isSetA ? QString() : tr("[Set B] ");
    const QStringList rawLines = splitEditorLines(sourceHtmlBox->text());
    if (rawLines.isEmpty()) {
        templatesOut.clear();
        extractedBox->setText(QString());
        finalHtmlBox->clearWarningLines();
        firstIssueLineOut = -1;
        if (isSetA) {
            updateWarningBar(QString(), false);
            recomputeCountsFromEditors();
            refreshAlignDialogIfOpen();
            refreshSplitViewIfOpen();
        } else {
            recomputeSetBCounts();
            refreshAlignDialogBIfOpen();
            refreshSplitViewBIfOpen();
        }
        statusBar()->showMessage(tr("%1Source HTML is empty").arg(prefix), 2500);
        return;
    }

    Katagami::ParseOptions opts;
    opts.removeRubyText = settings_.removeRubyText;
    opts.keepInlineTags = settings_.keepInlineTags;
    opts.preserveIdeographicIndent = settings_.preserveIdeographicIndent;

    templatesOut.clear();
    templatesOut.reserve(rawLines.size());

    QStringList extractedLines;
    extractedLines.reserve(rawLines.size());
    int inlineTagLines = 0;

    for (const QString &line : rawLines) {
        Katagami::ParseResult parsed = Katagami::parseLine(line, opts);
        if (parsed.tmpl.visibleTagCount() > 0)
            ++inlineTagLines;
        extractedLines.append(parsed.extractedText);
        templatesOut.append(std::move(parsed.tmpl));
    }

    extractedBox->setText(extractedLines.join(QLatin1Char('\n')));
    finalHtmlBox->clearWarningLines();
    firstIssueLineOut = -1;

    if (isSetA) {
        updateWarningBar(QString(), false);
        recomputeCountsFromEditors();
        refreshAlignDialogIfOpen();
        refreshSplitViewIfOpen();
    } else {
        recomputeSetBCounts();
        refreshAlignDialogBIfOpen();
        refreshSplitViewBIfOpen();
    }

    const QString msg = inlineTagLines > 0
                            ? tr("%1Extracted %2 lines (%3 with inline markers).")
                                  .arg(prefix)
                                  .arg(extractedLines.size())
                                  .arg(inlineTagLines)
                            : tr("%1Extracted %2 lines.")
                                  .arg(prefix)
                                  .arg(extractedLines.size());

    statusBar()->showMessage(msg, 4000);
}

void MainWindow::mergeForSet(EditorBox *translationBox,
                             EditorBox *finalHtmlBox,
                             const QList<Katagami::LineTemplate> &templatesIn,
                             int &firstIssueLineOut,
                             bool isSetA)
{
    if (templatesIn.isEmpty()) {
        statusBar()->showMessage(
            isSetA ? tr("Extract source HTML first") : tr("[Set B] Extract source HTML first"),
            3000);
        return;
    }

    const QStringList translatedLines = splitEditorLines(translationBox->text());
    const int templateCount = static_cast<int>(templatesIn.size());
    const int translationCount = static_cast<int>(translatedLines.size());
    const int totalLines = std::max(templateCount, translationCount);

    QStringList finalLines;
    finalLines.reserve(totalLines);

    QList<int> warnLines;
    firstIssueLineOut = -1;

    for (int i = 0; i < totalLines; ++i) {
        const Katagami::LineTemplate *tmplPtr = (i < templateCount) ? &templatesIn.at(i) : nullptr;
        const QString trans = (i < translationCount) ? translatedLines.at(i) : QString();

        const Katagami::MergeResult merged = Katagami::mergeLine(
            tmplPtr, trans, settings_.stripRubyOutput, settings_.preserveIdeographicIndent);
        finalLines.append(merged.htmlLine);

        if (!merged.missingPlaceholders.isEmpty()) {
            const int oneBasedLine = i + 1;
            warnLines.append(oneBasedLine);
            if (firstIssueLineOut < 0)
                firstIssueLineOut = oneBasedLine;
        }
    }

    finalHtmlBox->setText(finalLines.join(QLatin1Char('\n')));
    finalHtmlBox->setWarningLines(warnLines);

    QStringList problems;
    const bool lineMismatch = settings_.warnLineCountMismatch && (templateCount != translationCount);
    if (lineMismatch) {
        problems.append(tr("Line count mismatch (%1 extracted vs %2 translation).")
                            .arg(templateCount)
                            .arg(translationCount));
        if (firstIssueLineOut < 0) {
            firstIssueLineOut = std::clamp(
                std::min(templateCount, translationCount) + 1, 1, std::max(1, totalLines));
        }
    }

    if (!warnLines.isEmpty()) {
        QStringList shown;
        const int limit = std::min<int>(12, static_cast<int>(warnLines.size()));
        for (int i = 0; i < limit; ++i)
            shown.append(QString::number(warnLines.at(i)));
        QString summary = shown.join(QStringLiteral(", "));
        if (warnLines.size() > 12)
            summary += QStringLiteral(" \u2026");

        problems.append(tr("Missing inline markers on line(s) %1 (restored automatically).").arg(summary));
    }

    if (isSetA) {
        recomputeCountsFromEditors();
        refreshAlignDialogIfOpen();
    } else {
        recomputeSetBCounts();
        refreshAlignDialogBIfOpen();
    }

    const QString prefix = isSetA ? QString() : tr("[Set B] ");
    if (!problems.isEmpty()) {
        if (isSetA)
            updateWarningBar(problems.join(QStringLiteral("  ")), true);
        statusBar()->showMessage(tr("%1Merged with warnings").arg(prefix), 4500);

        QMessageBox msgBox(this);
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setWindowTitle(isSetA ? tr("Merge Warnings (Set A)") : tr("Merge Warnings (Set B)"));
        msgBox.setText(problems.join(QStringLiteral("\n")));
        if (isSetA) {
            msgBox.setInformativeText(
                compactMode_
                    ? tr("Use the Jump button in the Set A header or Align View (Set A) to review lines.")
                    : tr("The warning bar stays visible above the panels so you can review or adjust lines."));
        } else {
            msgBox.setInformativeText(
                tr("Use the Jump button in the Set B header or Align View (Set B) to review lines."));
        }
        QPushButton *btnAlign = msgBox.addButton(tr("Open Align View"), QMessageBox::ActionRole);
        QPushButton *btnJump = (firstIssueLineOut > 0)
                                   ? msgBox.addButton(tr("Jump to Issue"), QMessageBox::ActionRole)
                                   : nullptr;
        QPushButton *btnOk = msgBox.addButton(QMessageBox::Ok);
        msgBox.setDefaultButton(btnOk);
        msgBox.exec();

        if (msgBox.clickedButton() == btnAlign) {
            if (isSetA)
                openAlignDialog(true);
            else
                openAlignDialogB(true);
        } else if (btnJump && msgBox.clickedButton() == btnJump) {
            if (isSetA)
                jumpToFirstIssue();
            else
                jumpToFirstIssueB();
        }
    } else {
        if (isSetA)
            updateWarningBar(QString(), false);
        statusBar()->showMessage(
            tr("%1Merged %2 lines cleanly.").arg(prefix).arg(finalLines.size()), 4000);
    }
}

void MainWindow::extractSourceText()
{
    extractForSet(txtSourceHtml_, txtExtractedSource_, txtFinalHtml_,
                  templates_, firstIssueLine_, true);
}

void MainWindow::extractSourceTextB()
{
    extractForSet(txtSourceHtmlB_, txtExtractedSourceB_, txtFinalHtmlB_,
                  templatesB_, firstIssueLineB_, false);
}

void MainWindow::mergeTranslation()
{
    mergeForSet(txtTranslation_, txtFinalHtml_, templates_, firstIssueLine_, true);
}

void MainWindow::mergeTranslationB()
{
    mergeForSet(txtTranslationB_, txtFinalHtmlB_, templatesB_, firstIssueLineB_, false);
}

void MainWindow::loadCompactSrPreferences()
{
    compactSrLoading_ = true;
    QSettings store;
    store.beginGroup(QStringLiteral("SelectiveReplace"));
    const QString marker = store.value(QStringLiteral("marker"), QString()).toString();
    if (editCompactSrMarker_->text() != marker)
        editCompactSrMarker_->setText(marker);
    chkCompactSrMatchCase_->setChecked(store.value(QStringLiteral("matchCase"), false).toBool());
    chkCompactSrHighlight_->setChecked(store.value(QStringLiteral("highlightReplaced"), true).toBool());
    chkCompactSrSync_->setChecked(store.value(QStringLiteral("syncLines"), true).toBool());
    store.endGroup();
    compactSrLoading_ = false;
}

void MainWindow::saveCompactSrPreferences(bool notifyDialog)
{
    if (compactSrLoading_)
        return;

    QSettings store;
    store.beginGroup(QStringLiteral("SelectiveReplace"));
    store.setValue(QStringLiteral("marker"), editCompactSrMarker_->text());
    store.setValue(QStringLiteral("matchCase"), chkCompactSrMatchCase_->isChecked());
    store.setValue(QStringLiteral("highlightReplaced"), chkCompactSrHighlight_->isChecked());
    store.setValue(QStringLiteral("syncLines"), chkCompactSrSync_->isChecked());
    store.endGroup();

    if (notifyDialog && selectiveReplaceDialog_)
        selectiveReplaceDialog_->reloadPreferences();
}

void MainWindow::applyCompactSrHighlights()
{
    if (chkCompactSrHighlight_->isChecked()) {
        srBase_->setReplacedLines(compactSrReplacedLines_);
        srResult_->setReplacedLines(compactSrReplacedLines_);
    } else {
        srBase_->setReplacedLines({});
        srResult_->setReplacedLines({});
    }
    srResult_->setWarningLines(compactSrMissingRefLines_);
}

void MainWindow::onCompactSrHighlightToggled(bool)
{
    saveCompactSrPreferences();
    applyCompactSrHighlights();
}

void MainWindow::onCompactSrSyncToggled(bool checked)
{
    if (compactSrLoading_)
        return;

    saveCompactSrPreferences();
    if (!checked) {
        for (EditorBox *box : compactSrEditors())
            box->setActiveSyncLine(-1);
        return;
    }

    EditorBox *target = srBase_;
    for (EditorBox *box : compactSrEditors()) {
        if (box->hasEditorFocus()) {
            target = box;
            break;
        }
    }
    syncCompactSrToLine(target, target->currentLineNumber());
}

void MainWindow::syncCompactSrToLine(EditorBox *sourceBox, int oneBasedLine)
{
    if (compactSrSyncing_ || compactSrLoading_ || !chkCompactSrSync_->isChecked())
        return;

    compactSrSyncing_ = true;
    for (EditorBox *box : compactSrEditors()) {
        box->setActiveSyncLine(oneBasedLine);
        if (box != sourceBox)
            box->scrollToLineVisible(oneBasedLine);
    }
    compactSrSyncing_ = false;
}

void MainWindow::runCompactSelectiveReplace()
{
    saveCompactSrPreferences();

    const QString marker = editCompactSrMarker_->text();
    if (marker.isEmpty()) {
        lblCompactSrStatus_->setText(tr("Enter marker"));
        editCompactSrMarker_->setFocus();
        return;
    }

    const QStringList baseLines = splitEditorLines(srBase_->text());
    if (baseLines.isEmpty()) {
        srResult_->setText(QString());
        compactSrReplacedLines_.clear();
        compactSrMissingRefLines_.clear();
        applyCompactSrHighlights();
        lblCompactSrStatus_->setText(tr("Base empty"));
        return;
    }

    const QStringList refLines = splitEditorLines(srReference_->text());
    const Qt::CaseSensitivity cs = chkCompactSrMatchCase_->isChecked()
                                       ? Qt::CaseSensitive
                                       : Qt::CaseInsensitive;

    QStringList resultLines;
    resultLines.reserve(baseLines.size());

    compactSrReplacedLines_.clear();
    compactSrMissingRefLines_.clear();

    for (int i = 0; i < baseLines.size(); ++i) {
        const QString &baseLine = baseLines.at(i);
        if (baseLine.contains(marker, cs)) {
            if (i < refLines.size()) {
                resultLines.append(refLines.at(i));
                compactSrReplacedLines_.append(i + 1);
            } else {
                resultLines.append(baseLine);
                compactSrMissingRefLines_.append(i + 1);
            }
        } else {
            resultLines.append(baseLine);
        }
    }

    srResult_->setText(resultLines.join(QLatin1Char('\n')));
    applyCompactSrHighlights();

    const int replacedCount = static_cast<int>(compactSrReplacedLines_.size());
    if (!compactSrMissingRefLines_.isEmpty()) {
        lblCompactSrStatus_->setText(
            tr("Replaced %1 | Missing ref: %2")
                .arg(replacedCount)
                .arg(compactSrMissingRefLines_.size()));
    } else {
        lblCompactSrStatus_->setText(
            tr("Replaced %1").arg(replacedCount));
    }
}

void MainWindow::clearCompactSelectiveReplace()
{
    srBase_->clearText();
    srReference_->clearText();
    srResult_->clearText();
    compactSrReplacedLines_.clear();
    compactSrMissingRefLines_.clear();
    applyCompactSrHighlights();
    for (EditorBox *box : compactSrEditors())
        box->setActiveSyncLine(-1);
    lblCompactSrStatus_->setText(tr("Ready"));
}

void MainWindow::openSettingsDialog()
{
    SettingsDialog dlg(settings_, this);
    auto applyUpdated = [this](const AppSettings &updated) {
        settings_ = updated;
        settings_.save();
        if (actSyncLines_) {
            const QSignalBlocker blocker(actSyncLines_);
            actSyncLines_->setChecked(settings_.syncLinesEnabled);
        }
        if (chkCompactSyncA_) {
            const QSignalBlocker blocker(chkCompactSyncA_);
            chkCompactSyncA_->setChecked(settings_.syncLinesEnabled);
        }
        if (!settings_.syncLinesEnabled)
            clearAllActiveSyncLines();
        applyEditorPreferences();
        applyCurrentTheme();
    };

    connect(&dlg, &SettingsDialog::settingsApplied, this, applyUpdated);

    if (dlg.exec() == QDialog::Accepted) {
        applyUpdated(dlg.settings());
        statusBar()->showMessage(tr("Settings saved"), 2500);
    }
}

void MainWindow::showAboutDialog()
{
    QMessageBox::about(
        this,
        tr("About"),
        tr("<b>Katagami %1</b><br><br>"
           "HTML/XHTML text extractor, aligner, and selective line replacer.<br><br>"
           "Built with C++17 and Qt %2.")
            .arg(QApplication::applicationVersion(),
                 QString::fromLatin1(qVersion())));
}

void MainWindow::jumpToFirstIssue()
{
    if (firstIssueLine_ <= 0)
        return;

    txtFinalHtml_->jumpToLine(firstIssueLine_);
    if (settings_.syncLinesEnabled) {
        syncAllEditorsToLine(firstIssueLine_, txtFinalHtml_);
        if (splitViewDialog_ && splitViewDialog_->isVisible())
            splitViewDialog_->setActiveSyncLine(firstIssueLine_);
    }
}

void MainWindow::jumpToFirstIssueB()
{
    if (firstIssueLineB_ <= 0)
        return;

    txtFinalHtmlB_->jumpToLine(firstIssueLineB_);
    if (syncSetBEnabled_) {
        syncSetBEditorsToLine(firstIssueLineB_, txtFinalHtmlB_);
        if (splitViewDialogB_ && splitViewDialogB_->isVisible())
            splitViewDialogB_->setActiveSyncLine(firstIssueLineB_);
    }
}

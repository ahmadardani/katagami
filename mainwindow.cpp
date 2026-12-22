#include "mainwindow.h"
#include "aligndialog.h"
#include "editorbox.h"
#include "selectivereplacedialog.h"
#include "splitviewdialog.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QStringConverter>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      settings_(AppSettings::load()),
      countsDebounceTimer_(new QTimer(this))
{
    setWindowTitle(QStringLiteral("Katagami"));
    resize(1120, 720);

    countsDebounceTimer_->setSingleShot(true);
    countsDebounceTimer_->setInterval(150);
    connect(countsDebounceTimer_, &QTimer::timeout,
            this, &MainWindow::recomputeCountsFromEditors);

    setupMenus();
    setupUi();
    setupStatusBar();
    applyEditorPreferences();
    applyCurrentTheme();
    loadLayoutState();

    updateStatusBarCounters(AlignCounts());
    statusBar()->showMessage(tr("Ready"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveLayoutState();
    if (alignDialog_)
        alignDialog_->close();
    if (splitViewDialog_)
        splitViewDialog_->close();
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
    }
    return QMainWindow::eventFilter(obj, event);
}

QList<EditorBox *> MainWindow::allEditors() const
{
    return {txtSourceHtml_, txtExtractedSource_, txtTranslation_, txtFinalHtml_};
}

void MainWindow::setupMenus()
{
    // Classic menu bar (no toolbar): File | Edit | Tools | Help
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    QAction *actOpenSrc = fileMenu->addAction(tr("Open Source HTML..."), this, &MainWindow::openSourceFile);
    actOpenSrc->setShortcut(QKeySequence::Open);

    fileMenu->addAction(tr("Open Translation..."), this, &MainWindow::openTranslationFile);

    QAction *actSaveFinal = fileMenu->addAction(tr("Save Final HTML..."), this, &MainWindow::saveFinalHtml);
    actSaveFinal->setShortcut(QKeySequence::Save);

    fileMenu->addSeparator();

    QAction *actExit = fileMenu->addAction(tr("Exit"), this, &QWidget::close);
    actExit->setShortcut(QKeySequence::Quit);

    // ---- Edit ----
    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));

    actExtract_ = editMenu->addAction(tr("Extract"), this, &MainWindow::extractSourceText);
    actExtract_->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));

    actMerge_ = editMenu->addAction(tr("Merge"), this, &MainWindow::mergeTranslation);
    actMerge_->setShortcut(QKeySequence(QStringLiteral("Ctrl+M")));

    editMenu->addSeparator();

    actSyncLines_ = editMenu->addAction(tr("Sync Active Line"));
    actSyncLines_->setCheckable(true);
    actSyncLines_->setChecked(settings_.syncLinesEnabled);
    actSyncLines_->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
    connect(actSyncLines_, &QAction::triggered, this, &MainWindow::setSyncLinesEnabled);

    editMenu->addSeparator();

    actDeleteAll_ = editMenu->addAction(tr("Delete All"), this, &MainWindow::deleteAll);

    // ---- Tools ----
    QMenu *toolsMenu = menuBar()->addMenu(tr("&Tools"));

    QAction *actAlign = toolsMenu->addAction(tr("Align View..."), this, [this]() { openAlignDialog(false); });
    actAlign->setShortcut(QKeySequence(QStringLiteral("Ctrl+2")));

    actSplitView_ = toolsMenu->addAction(tr("Split View..."), this, &MainWindow::openSplitViewDialog);
    actSplitView_->setShortcut(QKeySequence(QStringLiteral("Ctrl+3")));

    QAction *actSelective = toolsMenu->addAction(tr("Selective Replace..."), this, &MainWindow::openSelectiveReplaceDialog);
    actSelective->setShortcut(QKeySequence(QStringLiteral("Ctrl+4")));

    toolsMenu->addSeparator();

    QAction *actSettings = toolsMenu->addAction(tr("Settings..."), this, &MainWindow::openSettingsDialog);
    actSettings->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));

    // ---- Help ----
    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("About Katagami"), this, &MainWindow::showAboutDialog);
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ---- Slim dismissible warning bar (hidden unless Merge finds issues) ----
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

    // ---- Pure 2x2 Editor Grid (actions live right in each panel header) ----
    rowsSplitter_ = new QSplitter(Qt::Vertical, central);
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
        tr("Open panels 2 and 3 side by side in a focused window (Ctrl+3)"),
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
        tr("Clear all four panels and reset extraction"),
        ActionIcon::DeleteAll);
    bottomRowSplitter_->addWidget(txtTranslation_);
    bottomRowSplitter_->addWidget(txtFinalHtml_);

    rowsSplitter_->addWidget(topRowSplitter_);
    rowsSplitter_->addWidget(bottomRowSplitter_);
    rowsSplitter_->setSizes({340, 340});
    topRowSplitter_->setSizes({560, 560});
    bottomRowSplitter_->setSizes({560, 560});

    rootLayout->addWidget(warningBarWidget_);
    rootLayout->addWidget(rowsSplitter_, 1);
    setCentralWidget(central);

    connect(txtSourceHtml_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::extractSourceText);
    connect(txtExtractedSource_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::openSplitViewDialog);
    connect(txtTranslation_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::mergeTranslation);
    connect(txtFinalHtml_, &EditorBox::primaryActionTriggered,
            this, &MainWindow::deleteAll);

    connect(btnWarningAlign_, &QPushButton::clicked, this, [this]() { openAlignDialog(true); });
    connect(btnWarningJump_, &QPushButton::clicked, this, &MainWindow::jumpToFirstIssue);
    connect(btnWarningDismiss_, &QPushButton::clicked, warningBarWidget_, &QWidget::hide);

    for (EditorBox *box : allEditors()) {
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
}

void MainWindow::setupStatusBar()
{
    lblStatusCounts_ = new QLabel(tr("Src: 0 | Trn: 0"), statusBar());
    lblStatusCounts_->setObjectName(QStringLiteral("statusSegmentClickable"));
    lblStatusCounts_->setCursor(Qt::PointingHandCursor);
    lblStatusCounts_->setToolTip(tr("Click to open Align View"));
    lblStatusCounts_->installEventFilter(this);

    lblStatusIssues_ = new QLabel(tr("Issues: 0"), statusBar());
    lblStatusIssues_->setObjectName(QStringLiteral("statusSegmentClickable"));
    lblStatusIssues_->setCursor(Qt::PointingHandCursor);
    lblStatusIssues_->setToolTip(tr("Click to inspect issues in Align View"));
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
    if (splitViewDialog_)
        splitViewDialog_->applyEditorPreferences(
            editorFont, settings_.wordWrap, settings_.alwaysShowSearchBar, settings_.syncLinesEnabled);
    if (selectiveReplaceDialog_)
        selectiveReplaceDialog_->applyEditorPreferences(
            editorFont, settings_.wordWrap, settings_.alwaysShowSearchBar);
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

    for (EditorBox *box : allEditors())
        box->applyTheme(activeTheme_);

    if (alignDialog_)
        alignDialog_->view()->applyTheme(activeTheme_);
    if (splitViewDialog_)
        splitViewDialog_->applyTheme(activeTheme_);
    if (selectiveReplaceDialog_)
        selectiveReplaceDialog_->applyTheme(activeTheme_);
}

void MainWindow::updateWarningBar(const QString &message, bool visible)
{
    lblWarningText_->setText(message);
    warningBarWidget_->setVisible(visible);
    btnWarningJump_->setVisible(firstIssueLine_ > 0);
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
}

void MainWindow::loadLayoutState()
{
    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    if (store.contains(QStringLiteral("geometry")))
        restoreGeometry(store.value(QStringLiteral("geometry")).toByteArray());
    if (store.contains(QStringLiteral("rowsSplitter")))
        rowsSplitter_->restoreState(store.value(QStringLiteral("rowsSplitter")).toByteArray());
    if (store.contains(QStringLiteral("topRowSplitter")))
        topRowSplitter_->restoreState(store.value(QStringLiteral("topRowSplitter")).toByteArray());
    if (store.contains(QStringLiteral("bottomRowSplitter")))
        bottomRowSplitter_->restoreState(store.value(QStringLiteral("bottomRowSplitter")).toByteArray());
    store.endGroup();
}

void MainWindow::saveLayoutState()
{
    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    store.setValue(QStringLiteral("geometry"), saveGeometry());
    store.setValue(QStringLiteral("rowsSplitter"), rowsSplitter_->saveState());
    store.setValue(QStringLiteral("topRowSplitter"), topRowSplitter_->saveState());
    store.setValue(QStringLiteral("bottomRowSplitter"), bottomRowSplitter_->saveState());
    store.endGroup();
}

void MainWindow::recomputeCountsFromEditors()
{
    const QString srcRaw = txtExtractedSource_->text();
    const QString trnRaw = txtTranslation_->text();
    const QStringList srcLines = (srcRaw.isEmpty() && trnRaw.isEmpty())
                                     ? QStringList()
                                     : srcRaw.split(QLatin1Char('\n'));
    const QStringList trnLines = (srcRaw.isEmpty() && trnRaw.isEmpty())
                                     ? QStringList()
                                     : trnRaw.split(QLatin1Char('\n'));

    const AlignCounts counts = AlignViewWidget::computeCounts(srcLines, trnLines, templates_);
    updateStatusBarCounters(counts);
}

void MainWindow::refreshAlignDialogIfOpen()
{
    if (!alignDialog_ || !alignDialog_->isVisible())
        return;

    const QString srcRaw = txtExtractedSource_->text();
    const QString trnRaw = txtTranslation_->text();
    const QStringList srcLines = (srcRaw.isEmpty() && trnRaw.isEmpty())
                                     ? QStringList()
                                     : srcRaw.split(QLatin1Char('\n'));
    const QStringList trnLines = (srcRaw.isEmpty() && trnRaw.isEmpty())
                                     ? QStringList()
                                     : trnRaw.split(QLatin1Char('\n'));

    alignDialog_->view()->loadData(srcLines, trnLines, templates_);
}

void MainWindow::refreshSplitViewIfOpen()
{
    if (!splitViewDialog_ || !splitViewDialog_->isVisible() || isSyncingFromSplit_)
        return;

    splitViewDialog_->syncFromMain(txtExtractedSource_->text(), txtTranslation_->text());
}

void MainWindow::syncAllEditorsToLine(int oneBasedLine, EditorBox *origin)
{
    if (isSyncingLines_ || oneBasedLine < 1)
        return;

    isSyncingLines_ = true;
    for (EditorBox *box : allEditors()) {
        box->setActiveSyncLine(oneBasedLine);
        if (box != origin)
            box->scrollToLineVisible(oneBasedLine);
    }
    isSyncingLines_ = false;
}

void MainWindow::clearAllActiveSyncLines()
{
    for (EditorBox *box : allEditors())
        box->setActiveSyncLine(-1);
    if (splitViewDialog_)
        splitViewDialog_->clearActiveSyncLines();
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

void MainWindow::setSyncLinesEnabled(bool enabled)
{
    settings_.syncLinesEnabled = enabled;
    settings_.save();

    if (actSyncLines_)
        actSyncLines_->setChecked(enabled);

    if (enabled) {
        EditorBox *focused = nullptr;
        for (EditorBox *box : allEditors()) {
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
        statusBar()->showMessage(tr("Line sync enabled"), 2200);
    } else {
        clearAllActiveSyncLines();
        if (splitViewDialog_) {
            splitViewDialog_->applyEditorPreferences(
                QFont(settings_.editorFontFamily, settings_.editorFontSize),
                settings_.wordWrap,
                settings_.alwaysShowSearchBar,
                false);
        }
        statusBar()->showMessage(tr("Line sync disabled"), 2200);
    }
}

void MainWindow::openAlignDialog(bool focusIssues)
{
    if (!alignDialog_) {
        alignDialog_ = new AlignDialog(this);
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

    const QString srcRaw = txtExtractedSource_->text();
    const QString trnRaw = txtTranslation_->text();
    const QStringList srcLines = (srcRaw.isEmpty() && trnRaw.isEmpty())
                                     ? QStringList()
                                     : srcRaw.split(QLatin1Char('\n'));
    const QStringList trnLines = (srcRaw.isEmpty() && trnRaw.isEmpty())
                                     ? QStringList()
                                     : trnRaw.split(QLatin1Char('\n'));

    alignDialog_->view()->loadData(srcLines, trnLines, templates_);
    alignDialog_->view()->setFilterMode(focusIssues ? AlignFilterMode::Issues
                                                    : AlignFilterMode::All);
    alignDialog_->show();
    alignDialog_->raise();
    alignDialog_->activateWindow();
}

void MainWindow::openSplitViewDialog()
{
    if (!splitViewDialog_) {
        splitViewDialog_ = new SplitViewDialog(this);
        connect(splitViewDialog_, &SplitViewDialog::sourceTextChanged,
                this, &MainWindow::onSplitViewSourceModified);
        connect(splitViewDialog_, &SplitViewDialog::translationTextChanged,
                this, &MainWindow::onSplitViewTranslationModified);
        connect(splitViewDialog_, &SplitViewDialog::cursorLineChanged,
                this, &MainWindow::onSplitViewCursorLineChanged);
        connect(splitViewDialog_, &SplitViewDialog::openAlignRequested,
                this, [this]() { openAlignDialog(false); });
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

void MainWindow::openSelectiveReplaceDialog()
{
    if (!selectiveReplaceDialog_) {
        selectiveReplaceDialog_ = new SelectiveReplaceDialog(this);
        selectiveReplaceDialog_->applyEditorPreferences(
            QFont(settings_.editorFontFamily, settings_.editorFontSize),
            settings_.wordWrap,
            settings_.alwaysShowSearchBar);
        selectiveReplaceDialog_->applyTheme(activeTheme_);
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

void MainWindow::onAlignCountsUpdated(const AlignCounts &counts)
{
    updateStatusBarCounters(counts);
}

bool MainWindow::loadTextFileInto(EditorBox *targetBox,
                                  const QString &dialogTitle,
                                  const QString &filter)
{
    const QString filePath = QFileDialog::getOpenFileName(this, dialogTitle, QString(), filter);
    if (filePath.isEmpty())
        return false;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Open Failed"),
                             tr("Could not open file:\n%1").arg(file.errorString()));
        return false;
    }

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    targetBox->setText(in.readAll());

    recomputeCountsFromEditors();
    refreshAlignDialogIfOpen();
    refreshSplitViewIfOpen();
    statusBar()->showMessage(tr("Loaded: %1").arg(filePath), 3500);
    return true;
}

void MainWindow::openSourceFile()
{
    loadTextFileInto(txtSourceHtml_,
                     tr("Open Source HTML"),
                     tr("HTML Files (*.html *.htm *.xhtml);;Text Files (*.txt);;All Files (*)"));
}

void MainWindow::openTranslationFile()
{
    loadTextFileInto(txtTranslation_,
                     tr("Open Translation File"),
                     tr("Text Files (*.txt);;HTML Files (*.html *.htm *.xhtml);;All Files (*)"));
}

void MainWindow::saveFinalHtml()
{
    const QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("Save Final HTML"),
        QStringLiteral("output.html"),
        tr("HTML Files (*.html *.htm *.xhtml);;Text Files (*.txt);;All Files (*)"));
    if (filePath.isEmpty())
        return;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("Could not save file:\n%1").arg(file.errorString()));
        return;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << txtFinalHtml_->text();
    file.close();
    statusBar()->showMessage(tr("Saved: %1").arg(filePath), 3500);
}

void MainWindow::deleteAll()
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
        tr("Delete All"),
        tr("Clear all four panels and reset the current extraction?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    for (EditorBox *box : allEditors())
        box->clearText();

    if (alignDialog_)
        alignDialog_->view()->clearAll();
    if (splitViewDialog_)
        splitViewDialog_->syncFromMain(QString(), QString());

    templates_.clear();
    firstIssueLine_ = -1;
    updateWarningBar(QString(), false);
    updateStatusBarCounters(AlignCounts());
    statusBar()->showMessage(tr("All panels deleted"), 2500);
}

void MainWindow::extractSourceText()
{
    const QStringList rawLines = txtSourceHtml_->text().split(QLatin1Char('\n'));

    Katagami::ParseOptions opts;
    opts.removeRubyText = settings_.removeRubyText;
    opts.keepInlineTags = settings_.keepInlineTags;
    opts.preserveIdeographicIndent = settings_.preserveIdeographicIndent;

    templates_.clear();
    templates_.reserve(rawLines.size());

    QStringList extractedLines;
    extractedLines.reserve(rawLines.size());
    int inlineTagLines = 0;

    for (const QString &line : rawLines) {
        Katagami::ParseResult parsed = Katagami::parseLine(line, opts);
        if (parsed.tmpl.visibleTagCount() > 0)
            ++inlineTagLines;
        extractedLines.append(parsed.extractedText);
        templates_.append(std::move(parsed.tmpl));
    }

    txtExtractedSource_->setText(extractedLines.join(QLatin1Char('\n')));
    txtFinalHtml_->clearWarningLines();
    firstIssueLine_ = -1;
    updateWarningBar(QString(), false);

    recomputeCountsFromEditors();
    refreshAlignDialogIfOpen();
    refreshSplitViewIfOpen();

    const QString msg = inlineTagLines > 0
                            ? tr("Extracted %1 lines (%2 with inline markers).")
                                  .arg(extractedLines.size())
                                  .arg(inlineTagLines)
                            : tr("Extracted %1 lines.").arg(extractedLines.size());

    statusBar()->showMessage(msg, 4000);
}

void MainWindow::mergeTranslation()
{
    if (templates_.isEmpty()) {
        statusBar()->showMessage(tr("Extract source HTML first"), 3000);
        return;
    }

    const QStringList translatedLines = txtTranslation_->text().split(QLatin1Char('\n'));
    const int templateCount = static_cast<int>(templates_.size());
    const int translationCount = static_cast<int>(translatedLines.size());
    const int totalLines = std::max(templateCount, translationCount);

    QStringList finalLines;
    finalLines.reserve(totalLines);

    QList<int> warnLines;
    firstIssueLine_ = -1;

    for (int i = 0; i < totalLines; ++i) {
        const Katagami::LineTemplate *tmplPtr = (i < templateCount) ? &templates_.at(i) : nullptr;
        const QString trans = (i < translationCount) ? translatedLines.at(i) : QString();

        const Katagami::MergeResult merged = Katagami::mergeLine(
            tmplPtr, trans, settings_.stripRubyOutput, settings_.preserveIdeographicIndent);
        finalLines.append(merged.htmlLine);

        if (!merged.missingPlaceholders.isEmpty()) {
            const int oneBasedLine = i + 1;
            warnLines.append(oneBasedLine);
            if (firstIssueLine_ < 0)
                firstIssueLine_ = oneBasedLine;
        }
    }

    txtFinalHtml_->setText(finalLines.join(QLatin1Char('\n')));
    txtFinalHtml_->setWarningLines(warnLines);

    QStringList problems;
    const bool lineMismatch = settings_.warnLineCountMismatch && (templateCount != translationCount);
    if (lineMismatch) {
        problems.append(tr("Line count mismatch (%1 extracted vs %2 translation).")
                            .arg(templateCount)
                            .arg(translationCount));
        if (firstIssueLine_ < 0)
            firstIssueLine_ = std::clamp(std::min(templateCount, translationCount) + 1, 1, std::max(1, totalLines));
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

    recomputeCountsFromEditors();
    refreshAlignDialogIfOpen();

    if (!problems.isEmpty()) {
        updateWarningBar(problems.join(QStringLiteral("  ")), true);
        statusBar()->showMessage(tr("Merged with warnings"), 4500);

        QMessageBox msgBox(this);
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setWindowTitle(tr("Merge Warnings"));
        msgBox.setText(problems.join(QStringLiteral("\n")));
        msgBox.setInformativeText(
            tr("The warning bar stays visible above the panels so you can review or adjust lines."));
        QPushButton *btnAlign = msgBox.addButton(tr("Open Align View"), QMessageBox::ActionRole);
        QPushButton *btnJump = (firstIssueLine_ > 0)
                                   ? msgBox.addButton(tr("Jump to Issue"), QMessageBox::ActionRole)
                                   : nullptr;
        QPushButton *btnOk = msgBox.addButton(QMessageBox::Ok);
        msgBox.setDefaultButton(btnOk);
        msgBox.exec();

        if (msgBox.clickedButton() == btnAlign)
            openAlignDialog(true);
        else if (btnJump && msgBox.clickedButton() == btnJump)
            jumpToFirstIssue();
    } else {
        updateWarningBar(QString(), false);
        statusBar()->showMessage(tr("Merged %1 lines cleanly.").arg(finalLines.size()), 4000);
    }
}

void MainWindow::openSettingsDialog()
{
    SettingsDialog dlg(settings_, this);
    auto applyUpdated = [this](const AppSettings &updated) {
        settings_ = updated;
        settings_.save();
        if (actSyncLines_)
            actSyncLines_->setChecked(settings_.syncLinesEnabled);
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
        tr("About Katagami"),
        tr("<b>Katagami %1</b><br><br>"
           "HTML text extractor, aligner, and selective line replacer.<br><br>"
           "Built with C++ and Qt %2.")
            .arg(QApplication::applicationVersion(),
                 QString::fromLatin1(qVersion())));
}

void MainWindow::jumpToFirstIssue()
{
    if (firstIssueLine_ <= 0)
        return;

    txtFinalHtml_->jumpToLine(firstIssueLine_);
    if (settings_.syncLinesEnabled)
        syncAllEditorsToLine(firstIssueLine_, txtFinalHtml_);
}

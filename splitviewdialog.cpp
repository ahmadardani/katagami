#include "splitviewdialog.h"
#include "editorbox.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>

SplitViewDialog::SplitViewDialog(const QString &settingsKeyPrefix, QWidget *parent)
    : QDialog(parent, Qt::Window),
      settingsKeyPrefix_(settingsKeyPrefix.isEmpty() ? QStringLiteral("splitView")
                                                     : settingsKeyPrefix)
{
    setWindowTitle(tr("Split View"));
    resize(1120, 720);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    splitter_ = new QSplitter(Qt::Horizontal, this);
    splitter_->setChildrenCollapsible(false);

    txtSource_ = new EditorBox(tr("2. Extracted Source"), splitter_);
    txtTranslation_ = new EditorBox(tr("3. Translation"), splitter_);
    splitter_->addWidget(txtSource_);
    splitter_->addWidget(txtTranslation_);
    splitter_->setSizes({560, 560});

    // Minimal footer with live line count status + quick Align jump + Close.
    auto *footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("splitViewFooter"));
    footer->setAttribute(Qt::WA_StyledBackground, true);
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(8, 5, 8, 5);
    footerLayout->setSpacing(6);

    lblCounts_ = new QLabel(tr("Src: 0 | Trn: 0"), footer);
    lblCounts_->setObjectName(QStringLiteral("panelHeaderMeta"));

    btnAlign_ = new QPushButton(tr("Align View"), footer);
    btnAlign_->setCursor(Qt::PointingHandCursor);
    btnAlign_->setToolTip(tr("Open Align View to shift or inspect lines"));

    auto *btnClose = new QPushButton(tr("Close"), footer);
    btnClose->setCursor(Qt::PointingHandCursor);

    footerLayout->addWidget(lblCounts_, 1);
    footerLayout->addWidget(btnAlign_);
    footerLayout->addWidget(btnClose);

    mainLayout->addWidget(splitter_, 1);
    mainLayout->addWidget(footer);

    connect(txtSource_, &EditorBox::contentChanged, this, [this]() {
        updateFooterCounts();
        emit sourceTextChanged(txtSource_->text());
    });
    connect(txtTranslation_, &EditorBox::contentChanged, this, [this]() {
        updateFooterCounts();
        emit translationTextChanged(txtTranslation_->text());
    });
    connect(txtSource_, &EditorBox::cursorLineChanged, this, [this](int line) {
        onEditorCursorChanged(txtSource_, line);
    });
    connect(txtTranslation_, &EditorBox::cursorLineChanged, this, [this](int line) {
        onEditorCursorChanged(txtTranslation_, line);
    });
    for (EditorBox *box : {txtSource_, txtTranslation_}) {
        connect(box, &EditorBox::fontZoomDeltaRequested,
                this, &SplitViewDialog::fontZoomDeltaRequested);
    }
    connect(btnAlign_, &QPushButton::clicked, this, &SplitViewDialog::openAlignRequested);
    connect(btnClose, &QPushButton::clicked, this, &QWidget::close);

    loadLayoutState();
}

void SplitViewDialog::syncFromMain(const QString &extractedText, const QString &translationText)
{
    txtSource_->setTextSilently(extractedText);
    txtTranslation_->setTextSilently(translationText);
    updateFooterCounts();
}

void SplitViewDialog::applyTheme(const ThemeColors &theme)
{
    txtSource_->applyTheme(theme);
    txtTranslation_->applyTheme(theme);
}

void SplitViewDialog::applyEditorPreferences(const QFont &font,
                                             bool wordWrap,
                                             bool alwaysShowSearchBar,
                                             bool syncLinesEnabled)
{
    syncLinesEnabled_ = syncLinesEnabled;
    for (EditorBox *box : {txtSource_, txtTranslation_}) {
        box->setEditorFont(font);
        box->setWordWrapEnabled(wordWrap);
        box->setSearchBarAlwaysVisible(alwaysShowSearchBar);
    }
    if (!syncLinesEnabled_)
        clearActiveSyncLines();
}

void SplitViewDialog::setActiveSyncLine(int oneBasedLine)
{
    if (!syncLinesEnabled_ || isSyncingLines_ || oneBasedLine < 1)
        return;

    isSyncingLines_ = true;
    txtSource_->setActiveSyncLine(oneBasedLine);
    txtTranslation_->setActiveSyncLine(oneBasedLine);
    txtSource_->scrollToLineVisible(oneBasedLine);
    txtTranslation_->scrollToLineVisible(oneBasedLine);
    isSyncingLines_ = false;
}

void SplitViewDialog::clearActiveSyncLines()
{
    txtSource_->setActiveSyncLine(-1);
    txtTranslation_->setActiveSyncLine(-1);
}

void SplitViewDialog::onEditorCursorChanged(EditorBox *origin, int oneBasedLine)
{
    if (!origin || !origin->hasEditorFocus() || !syncLinesEnabled_ || isSyncingLines_)
        return;

    syncPeerToLine(origin, oneBasedLine);
    emit cursorLineChanged(oneBasedLine);
}

void SplitViewDialog::syncPeerToLine(EditorBox *origin, int oneBasedLine)
{
    isSyncingLines_ = true;
    for (EditorBox *box : {txtSource_, txtTranslation_}) {
        box->setActiveSyncLine(oneBasedLine);
        if (box != origin)
            box->scrollToLineVisible(oneBasedLine);
    }
    isSyncingLines_ = false;
}

void SplitViewDialog::updateFooterCounts()
{
    const int srcCount = txtSource_->lineCount();
    const int trnCount = txtTranslation_->lineCount();

    if (srcCount != trnCount) {
        lblCounts_->setText(
            tr("Src: %1 | Trn: %2 (!)  —  Line count mismatch").arg(srcCount).arg(trnCount));
    } else if (srcCount > 0) {
        lblCounts_->setText(
            tr("Src: %1 | Trn: %2  —  Line counts match").arg(srcCount).arg(trnCount));
    } else {
        lblCounts_->setText(tr("Src: 0 | Trn: 0"));
    }
}

void SplitViewDialog::closeEvent(QCloseEvent *event)
{
    saveLayoutState();
    QDialog::closeEvent(event);
}

void SplitViewDialog::loadLayoutState()
{
    const QString geomKey = settingsKeyPrefix_ + QStringLiteral("Geometry");
    const QString splitterKey = settingsKeyPrefix_ + QStringLiteral("Splitter");

    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    if (store.contains(geomKey))
        restoreGeometry(store.value(geomKey).toByteArray());
    if (store.contains(splitterKey))
        splitter_->restoreState(store.value(splitterKey).toByteArray());
    store.endGroup();
}

void SplitViewDialog::saveLayoutState()
{
    const QString geomKey = settingsKeyPrefix_ + QStringLiteral("Geometry");
    const QString splitterKey = settingsKeyPrefix_ + QStringLiteral("Splitter");

    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    store.setValue(geomKey, saveGeometry());
    store.setValue(splitterKey, splitter_->saveState());
    store.endGroup();
}

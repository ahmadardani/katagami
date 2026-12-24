#include "selectivereplacedialog.h"
#include "editorbox.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>
#include <algorithm>

SelectiveReplaceDialog::SelectiveReplaceDialog(QWidget *parent)
    : QDialog(parent, Qt::Window)
{
    setWindowTitle(tr("Selective Replace"));
    resize(960, 640);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // ---- Top controls bar ----
    auto *topBar = new QWidget(this);
    topBar->setObjectName(QStringLiteral("selectiveReplaceBar"));
    topBar->setAttribute(Qt::WA_StyledBackground, true);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(8, 5, 8, 5);
    topLayout->setSpacing(6);

    auto *lblMarker = new QLabel(tr("Marker:"), topBar);

    editMarker_ = new QLineEdit(topBar);
    editMarker_->setPlaceholderText(tr("Text to match in Base lines (e.g. [Placeholder])"));
    editMarker_->setClearButtonEnabled(true);

    chkMatchCase_ = new QCheckBox(tr("Match case"), topBar);

    chkHighlightReplaced_ = new QCheckBox(tr("Highlight replaced"), topBar);
    chkHighlightReplaced_->setChecked(true);
    chkHighlightReplaced_->setToolTip(
        tr("Highlight lines that were replaced in Base and Result"));

    chkSyncLines_ = new QCheckBox(tr("Sync line"), topBar);
    chkSyncLines_->setChecked(true);
    chkSyncLines_->setToolTip(
        tr("Synchronize active line and scrolling across Base, Reference, and Result"));

    btnReplace_ = new QPushButton(tr("Replace"), topBar);
    btnReplace_->setCursor(Qt::PointingHandCursor);
    btnReplace_->setToolTip(
        tr("Replace each Base line containing Marker with the same line number from Reference"));

    btnClearAll_ = new QPushButton(tr("Clear All"), topBar);
    btnClearAll_->setCursor(Qt::PointingHandCursor);
    btnClearAll_->setToolTip(
        tr("Clear Base, Reference, and Result text while keeping the saved Marker"));

    topLayout->addWidget(lblMarker);
    topLayout->addWidget(editMarker_, 1);
    topLayout->addWidget(chkMatchCase_);
    topLayout->addWidget(chkHighlightReplaced_);
    topLayout->addWidget(chkSyncLines_);
    topLayout->addWidget(btnReplace_);
    topLayout->addWidget(btnClearAll_);

    // ---- 3-panel splitter layout ----
    rowsSplitter_ = new QSplitter(Qt::Vertical, this);
    rowsSplitter_->setChildrenCollapsible(false);

    topRowSplitter_ = new QSplitter(Qt::Horizontal, rowsSplitter_);
    topRowSplitter_->setChildrenCollapsible(false);
    txtBase_ = new EditorBox(tr("1. Base Text (Target)"), topRowSplitter_);
    txtReference_ = new EditorBox(tr("2. Reference Text (Source)"), topRowSplitter_);
    topRowSplitter_->addWidget(txtBase_);
    topRowSplitter_->addWidget(txtReference_);

    txtResult_ = new EditorBox(tr("3. Result"), rowsSplitter_);

    rowsSplitter_->addWidget(topRowSplitter_);
    rowsSplitter_->addWidget(txtResult_);
    rowsSplitter_->setSizes({320, 250});
    topRowSplitter_->setSizes({480, 480});

    // ---- Footer status + Close ----
    auto *footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("selectiveReplaceFooter"));
    footer->setAttribute(Qt::WA_StyledBackground, true);
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(8, 5, 8, 5);
    footerLayout->setSpacing(6);

    lblStatus_ = new QLabel(
        tr("Lines in Base containing the Marker are replaced by the same line number from Reference."),
        footer);
    lblStatus_->setObjectName(QStringLiteral("panelHeaderMeta"));
    lblStatus_->setWordWrap(true);

    auto *btnClose = new QPushButton(tr("Close"), footer);
    btnClose->setCursor(Qt::PointingHandCursor);

    footerLayout->addWidget(lblStatus_, 1);
    footerLayout->addWidget(btnClose);

    mainLayout->addWidget(topBar);
    mainLayout->addWidget(rowsSplitter_, 1);
    mainLayout->addWidget(footer);

    connect(editMarker_, &QLineEdit::returnPressed, this, &SelectiveReplaceDialog::runReplace);
    connect(editMarker_, &QLineEdit::textChanged, this, [this](const QString &) {
        savePreferences();
    });
    connect(chkMatchCase_, &QCheckBox::toggled, this, [this](bool) {
        savePreferences();
    });
    connect(chkHighlightReplaced_, &QCheckBox::toggled,
            this, &SelectiveReplaceDialog::onHighlightToggled);
    connect(chkSyncLines_, &QCheckBox::toggled,
            this, &SelectiveReplaceDialog::onSyncToggled);
    connect(btnReplace_, &QPushButton::clicked, this, &SelectiveReplaceDialog::runReplace);
    connect(btnClearAll_, &QPushButton::clicked, this, &SelectiveReplaceDialog::clearAll);
    connect(btnClose, &QPushButton::clicked, this, &QWidget::close);

    for (EditorBox *box : {txtBase_, txtReference_, txtResult_}) {
        connect(box, &EditorBox::cursorLineChanged, this, [this, box](int line) {
            if (box->hasEditorFocus())
                syncGroupToLine(box, line);
        });
        connect(box, &EditorBox::fontZoomDeltaRequested,
                this, &SelectiveReplaceDialog::fontZoomDeltaRequested);
    }

    loadLayoutState();
    loadPreferences();
}

void SelectiveReplaceDialog::applyTheme(const ThemeColors &theme)
{
    txtBase_->applyTheme(theme);
    txtReference_->applyTheme(theme);
    txtResult_->applyTheme(theme);
}

void SelectiveReplaceDialog::applyEditorPreferences(const QFont &font,
                                                    bool wordWrap,
                                                    bool alwaysShowSearchBar)
{
    for (EditorBox *box : {txtBase_, txtReference_, txtResult_}) {
        box->setEditorFont(font);
        box->setWordWrapEnabled(wordWrap);
        box->setSearchBarAlwaysVisible(alwaysShowSearchBar);
    }
}

void SelectiveReplaceDialog::closeEvent(QCloseEvent *event)
{
    saveLayoutState();
    savePreferences(false);
    QDialog::closeEvent(event);
}

void SelectiveReplaceDialog::reloadPreferences()
{
    loadPreferences();
    applyHighlights();
    if (!chkSyncLines_->isChecked()) {
        for (EditorBox *box : {txtBase_, txtReference_, txtResult_})
            box->setActiveSyncLine(-1);
    }
}

void SelectiveReplaceDialog::loadLayoutState()
{
    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    if (store.contains(QStringLiteral("selectiveReplaceGeometry")))
        restoreGeometry(store.value(QStringLiteral("selectiveReplaceGeometry")).toByteArray());
    if (store.contains(QStringLiteral("selectiveReplaceRowsSplitter")))
        rowsSplitter_->restoreState(store.value(QStringLiteral("selectiveReplaceRowsSplitter")).toByteArray());
    if (store.contains(QStringLiteral("selectiveReplaceTopSplitter")))
        topRowSplitter_->restoreState(store.value(QStringLiteral("selectiveReplaceTopSplitter")).toByteArray());
    store.endGroup();
}

void SelectiveReplaceDialog::saveLayoutState()
{
    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    store.setValue(QStringLiteral("selectiveReplaceGeometry"), saveGeometry());
    store.setValue(QStringLiteral("selectiveReplaceRowsSplitter"), rowsSplitter_->saveState());
    store.setValue(QStringLiteral("selectiveReplaceTopSplitter"), topRowSplitter_->saveState());
    store.endGroup();
}

void SelectiveReplaceDialog::loadPreferences()
{
    loadingSettings_ = true;
    QSettings store;
    store.beginGroup(QStringLiteral("SelectiveReplace"));
    const QString marker = store.value(QStringLiteral("marker"), QString()).toString();
    if (editMarker_->text() != marker)
        editMarker_->setText(marker);
    chkMatchCase_->setChecked(store.value(QStringLiteral("matchCase"), false).toBool());
    chkHighlightReplaced_->setChecked(store.value(QStringLiteral("highlightReplaced"), true).toBool());
    chkSyncLines_->setChecked(store.value(QStringLiteral("syncLines"), true).toBool());
    store.endGroup();
    loadingSettings_ = false;
}

void SelectiveReplaceDialog::savePreferences(bool notify)
{
    if (loadingSettings_)
        return;

    QSettings store;
    store.beginGroup(QStringLiteral("SelectiveReplace"));
    store.setValue(QStringLiteral("marker"), editMarker_->text());
    store.setValue(QStringLiteral("matchCase"), chkMatchCase_->isChecked());
    store.setValue(QStringLiteral("highlightReplaced"), chkHighlightReplaced_->isChecked());
    store.setValue(QStringLiteral("syncLines"), chkSyncLines_->isChecked());
    store.endGroup();

    if (notify)
        emit preferencesChanged();
}

void SelectiveReplaceDialog::applyHighlights()
{
    if (chkHighlightReplaced_->isChecked()) {
        txtBase_->setReplacedLines(replacedLines_);
        txtResult_->setReplacedLines(replacedLines_);
    } else {
        txtBase_->setReplacedLines({});
        txtResult_->setReplacedLines({});
    }
    txtResult_->setWarningLines(missingRefLines_);
}

void SelectiveReplaceDialog::onHighlightToggled(bool)
{
    savePreferences();
    applyHighlights();
}

void SelectiveReplaceDialog::onSyncToggled(bool checked)
{
    if (loadingSettings_)
        return;

    savePreferences();
    if (!checked) {
        for (EditorBox *box : {txtBase_, txtReference_, txtResult_})
            box->setActiveSyncLine(-1);
        return;
    }

    EditorBox *target = txtBase_;
    for (EditorBox *box : {txtBase_, txtReference_, txtResult_}) {
        if (box->hasEditorFocus()) {
            target = box;
            break;
        }
    }
    syncGroupToLine(target, target->currentLineNumber());
}

void SelectiveReplaceDialog::syncGroupToLine(EditorBox *sourceBox, int oneBasedLine)
{
    if (syncing_ || loadingSettings_ || !chkSyncLines_->isChecked())
        return;

    syncing_ = true;
    for (EditorBox *box : {txtBase_, txtReference_, txtResult_}) {
        box->setActiveSyncLine(oneBasedLine);
        if (box != sourceBox)
            box->scrollToLineVisible(oneBasedLine);
    }
    syncing_ = false;
}

void SelectiveReplaceDialog::runReplace()
{
    savePreferences();

    const QString marker = editMarker_->text();
    if (marker.isEmpty()) {
        lblStatus_->setText(tr("Enter a marker text first."));
        editMarker_->setFocus();
        return;
    }

    const QString baseRaw = txtBase_->text();
    if (baseRaw.isEmpty()) {
        txtResult_->setText(QString());
        replacedLines_.clear();
        missingRefLines_.clear();
        applyHighlights();
        lblStatus_->setText(tr("Base text is empty."));
        return;
    }

    const QString refRaw = txtReference_->text();
    const QStringList baseLines = baseRaw.split(QLatin1Char('\n'));
    const QStringList refLines = refRaw.isEmpty()
                                     ? QStringList()
                                     : refRaw.split(QLatin1Char('\n'));

    const Qt::CaseSensitivity cs = chkMatchCase_->isChecked()
                                       ? Qt::CaseSensitive
                                       : Qt::CaseInsensitive;

    QStringList resultLines;
    resultLines.reserve(baseLines.size());

    replacedLines_.clear();
    missingRefLines_.clear();

    for (int i = 0; i < baseLines.size(); ++i) {
        const QString &baseLine = baseLines.at(i);
        if (baseLine.contains(marker, cs)) {
            if (i < refLines.size()) {
                resultLines.append(refLines.at(i));
                replacedLines_.append(i + 1);
            } else {
                resultLines.append(baseLine);
                missingRefLines_.append(i + 1);
            }
        } else {
            resultLines.append(baseLine);
        }
    }

    txtResult_->setText(resultLines.join(QLatin1Char('\n')));
    applyHighlights();

    const int replacedCount = static_cast<int>(replacedLines_.size());
    if (!missingRefLines_.isEmpty()) {
        QStringList shown;
        const int limit = std::min<int>(10, static_cast<int>(missingRefLines_.size()));
        for (int i = 0; i < limit; ++i)
            shown.append(QString::number(missingRefLines_.at(i)));
        QString summary = shown.join(QStringLiteral(", "));
        if (missingRefLines_.size() > 10)
            summary += QStringLiteral(" \u2026");

        lblStatus_->setText(
            tr("Replaced %1 line(s). %2 matching line(s) had no corresponding Reference line and were kept unchanged: %3 (Base: %4 | Ref: %5).")
                .arg(replacedCount)
                .arg(missingRefLines_.size())
                .arg(summary)
                .arg(baseLines.size())
                .arg(refLines.size()));
    } else if (replacedCount == 0) {
        lblStatus_->setText(
            tr("No lines matched \"%1\" (Base: %2 | Ref: %3). Result copied from Base.")
                .arg(marker)
                .arg(baseLines.size())
                .arg(refLines.size()));
    } else {
        lblStatus_->setText(
            tr("Replaced %1 line(s) from Reference (Base: %2 | Ref: %3).")
                .arg(replacedCount)
                .arg(baseLines.size())
                .arg(refLines.size()));
    }
}

void SelectiveReplaceDialog::clearAll()
{
    txtBase_->clearText();
    txtReference_->clearText();
    txtResult_->clearText();
    replacedLines_.clear();
    missingRefLines_.clear();
    applyHighlights();
    for (EditorBox *box : {txtBase_, txtReference_, txtResult_})
        box->setActiveSyncLine(-1);
    lblStatus_->setText(
        tr("Lines in Base containing the Marker are replaced by the same line number from Reference."));
}

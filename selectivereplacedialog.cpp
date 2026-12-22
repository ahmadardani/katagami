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

    btnReplace_ = new QPushButton(tr("Replace"), topBar);
    btnReplace_->setCursor(Qt::PointingHandCursor);
    btnReplace_->setToolTip(
        tr("Replace each Base line containing Marker with the same line number from Reference"));

    btnClearAll_ = new QPushButton(tr("Clear All"), topBar);
    btnClearAll_->setCursor(Qt::PointingHandCursor);

    topLayout->addWidget(lblMarker);
    topLayout->addWidget(editMarker_, 1);
    topLayout->addWidget(chkMatchCase_);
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
    connect(btnReplace_, &QPushButton::clicked, this, &SelectiveReplaceDialog::runReplace);
    connect(btnClearAll_, &QPushButton::clicked, this, &SelectiveReplaceDialog::clearAll);
    connect(btnClose, &QPushButton::clicked, this, &QWidget::close);

    loadLayoutState();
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
    QDialog::closeEvent(event);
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

void SelectiveReplaceDialog::runReplace()
{
    const QString marker = editMarker_->text();
    if (marker.isEmpty()) {
        lblStatus_->setText(tr("Enter a marker text first."));
        editMarker_->setFocus();
        return;
    }

    const QString baseRaw = txtBase_->text();
    if (baseRaw.isEmpty()) {
        txtResult_->setText(QString());
        txtResult_->clearWarningLines();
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

    QList<int> missingRefLines;
    int replacedCount = 0;

    for (int i = 0; i < baseLines.size(); ++i) {
        const QString &baseLine = baseLines.at(i);
        if (baseLine.contains(marker, cs)) {
            if (i < refLines.size()) {
                resultLines.append(refLines.at(i));
                ++replacedCount;
            } else {
                resultLines.append(baseLine);
                missingRefLines.append(i + 1);
            }
        } else {
            resultLines.append(baseLine);
        }
    }

    txtResult_->setText(resultLines.join(QLatin1Char('\n')));
    txtResult_->setWarningLines(missingRefLines);

    if (!missingRefLines.isEmpty()) {
        QStringList shown;
        const int limit = std::min<int>(10, static_cast<int>(missingRefLines.size()));
        for (int i = 0; i < limit; ++i)
            shown.append(QString::number(missingRefLines.at(i)));
        QString summary = shown.join(QStringLiteral(", "));
        if (missingRefLines.size() > 10)
            summary += QStringLiteral(" \u2026");

        lblStatus_->setText(
            tr("Replaced %1 line(s). %2 matching line(s) had no corresponding Reference line and were kept unchanged: %3 (Base: %4 | Ref: %5).")
                .arg(replacedCount)
                .arg(missingRefLines.size())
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
    editMarker_->clear();
    txtBase_->clearText();
    txtReference_->clearText();
    txtResult_->clearText();
    lblStatus_->setText(
        tr("Lines in Base containing the Marker are replaced by the same line number from Reference."));
}

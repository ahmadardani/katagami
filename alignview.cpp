#include "alignview.h"

#include <QFrame>
#include <QAction>
#include <QAbstractItemView>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextCursor>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>

namespace {

constexpr int kMaxUndoSteps = 50;

QString normalizeSingleLine(const QString &input)
{
    if (input.trimmed().isEmpty())
        return QString();

    QString text = input;
    text.replace(QLatin1String("\r\n"), QStringLiteral(" "));
    text.replace(QLatin1Char('\r'), QLatin1Char(' '));
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return text;
}

bool isEffectivelyEmpty(const QString &s)
{
    return s.trimmed().isEmpty();
}

} // namespace

WrapTextEditDelegate::WrapTextEditDelegate(bool editable, QObject *parent)
    : QStyledItemDelegate(parent), editable_(editable)
{
}

void WrapTextEditDelegate::setThemeColors(const ThemeColors &colors)
{
    colors_ = colors;
}

void WrapTextEditDelegate::paint(QPainter *painter,
                                 const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const
{
    QStyledItemDelegate::paint(painter, option, index);

    const QString text = index.data(Qt::DisplayRole).toString();
    if (text.isEmpty()) {
        const QString hint = index.data(Qt::UserRole + 1).toString();
        if (!hint.isEmpty()) {
            painter->save();
            QFont f = option.font;
            f.setItalic(true);
            painter->setFont(f);
            painter->setPen(colors_.tableMutedText);
            const QRect textRect = option.rect.adjusted(5, 2, -5, -2);
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, hint);
            painter->restore();
        }
    }
}

QWidget *WrapTextEditDelegate::createEditor(QWidget *parent,
                                            const QStyleOptionViewItem &option,
                                            const QModelIndex & /*index*/) const
{
    if (!editable_)
        return nullptr;

    auto *editor = new QPlainTextEdit(parent);
    editor->setFont(option.font);
    editor->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    editor->setFrameShape(QFrame::StyledPanel);
    editor->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    editor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    editor->setStyleSheet(
        QStringLiteral("QPlainTextEdit { background-color: %1; color: %2; "
                       "border: 1px solid %3; padding: 1px 2px; }")
            .arg(colors_.tableBg.name(), colors_.tableText.name(), colors_.accentColor.name()));
    editor->installEventFilter(const_cast<WrapTextEditDelegate *>(this));
    return editor;
}

void WrapTextEditDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *edit = qobject_cast<QPlainTextEdit *>(editor);
    if (!edit)
        return;
    edit->setPlainText(index.data(Qt::EditRole).toString());
    QTextCursor c = edit->textCursor();
    c.movePosition(QTextCursor::End);
    edit->setTextCursor(c);
}

void WrapTextEditDelegate::setModelData(QWidget *editor,
                                        QAbstractItemModel *model,
                                        const QModelIndex &index) const
{
    auto *edit = qobject_cast<QPlainTextEdit *>(editor);
    if (!edit)
        return;
    model->setData(index, normalizeSingleLine(edit->toPlainText()), Qt::EditRole);
}

void WrapTextEditDelegate::updateEditorGeometry(QWidget *editor,
                                                const QStyleOptionViewItem &option,
                                                const QModelIndex & /*index*/) const
{
    QRect r = option.rect;
    if (r.height() < 52)
        r.setHeight(52);
    editor->setGeometry(r);
}

bool WrapTextEditDelegate::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (auto *edit = qobject_cast<QPlainTextEdit *>(obj)) {
            if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                emit commitData(edit);
                emit closeEditor(edit, QAbstractItemDelegate::NoHint);
                return true;
            }
            if (keyEvent->key() == Qt::Key_Escape) {
                emit closeEditor(edit, QAbstractItemDelegate::RevertModelCache);
                return true;
            }
        }
    }
    return QStyledItemDelegate::eventFilter(obj, event);
}

RowActionDelegate::RowActionDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void RowActionDelegate::setThemeColors(const ThemeColors &colors)
{
    colors_ = colors;
}

void RowActionDelegate::clearHover()
{
    hoverRow_ = -1;
    hoverButton_ = 0;
}

void RowActionDelegate::paint(QPainter *painter,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const
{
    QStyledItemDelegate::paint(painter, option, index);

    QRect plusRect;
    QRect minusRect;
    computeRects(option.rect, plusRect, minusRect);

    const int row = index.row();
    const bool hoverPlus = (hoverRow_ == row && hoverButton_ == 1);
    const bool hoverMinus = (hoverRow_ == row && hoverButton_ == 2);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QFont btnFont = option.font;
    btnFont.setBold(true);
    btnFont.setPointSize(std::max(8, btnFont.pointSize() - 1));
    painter->setFont(btnFont);

    painter->setBrush(hoverPlus ? colors_.plusHover : colors_.plusBg);
    painter->setPen(colors_.plusBorder);
    painter->drawRoundedRect(plusRect, 2, 2);
    painter->setPen(colors_.plusText);
    painter->drawText(plusRect, Qt::AlignCenter, QStringLiteral("+"));

    painter->setBrush(hoverMinus ? colors_.minusHover : colors_.minusBg);
    painter->setPen(colors_.minusBorder);
    painter->drawRoundedRect(minusRect, 2, 2);
    painter->setPen(colors_.minusText);
    painter->drawText(minusRect, Qt::AlignCenter, QStringLiteral("\u2212"));

    painter->restore();
}

bool RowActionDelegate::editorEvent(QEvent *event,
                                    QAbstractItemModel *model,
                                    const QStyleOptionViewItem &option,
                                    const QModelIndex &index)
{
    QRect plusRect;
    QRect minusRect;
    computeRects(option.rect, plusRect, minusRect);

    const int row = index.row();

    if (event->type() == QEvent::MouseMove) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        const QPoint pos = mouse->position().toPoint();
        int nextBtn = 0;
        if (plusRect.contains(pos))
            nextBtn = 1;
        else if (minusRect.contains(pos))
            nextBtn = 2;

        if (hoverRow_ != row || hoverButton_ != nextBtn) {
            hoverRow_ = row;
            hoverButton_ = nextBtn;
            if (auto *view = qobject_cast<QAbstractItemView *>(parent()))
                view->viewport()->update(option.rect);
        }
        if (nextBtn == 1)
            QToolTip::showText(mouse->globalPosition().toPoint(),
                               tr("Insert blank translation line (push down)"));
        else if (nextBtn == 2)
            QToolTip::showText(mouse->globalPosition().toPoint(),
                               tr("Delete translation line (pull up)"));
        else
            QToolTip::hideText();
        return true;
    }

    if (event->type() == QEvent::MouseButtonRelease) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton) {
            const QPoint pos = mouse->position().toPoint();
            if (plusRect.contains(pos)) {
                emit insertBlankRequested(row);
                return true;
            }
            if (minusRect.contains(pos)) {
                emit deleteLineRequested(row);
                return true;
            }
        }
    }

    return QStyledItemDelegate::editorEvent(event, model, option, index);
}

void RowActionDelegate::computeRects(const QRect &cellRect, QRect &plusRect, QRect &minusRect)
{
    constexpr int btnSize = 19;
    constexpr int gap = 4;
    const int totalW = btnSize * 2 + gap;
    const int startX = cellRect.x() + (cellRect.width() - totalW) / 2;
    const int startY = cellRect.y() + std::max(1, (cellRect.height() - btnSize) / 2);
    plusRect = QRect(startX, startY, btnSize, btnSize);
    minusRect = QRect(startX + btnSize + gap, startY, btnSize, btnSize);
}

AlignViewWidget::AlignViewWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    toolbar_ = new QWidget(this);
    toolbar_->setObjectName(QStringLiteral("alignToolbar"));
    toolbar_->setAttribute(Qt::WA_StyledBackground, true);
    auto *tbLayout = new QHBoxLayout(toolbar_);
    tbLayout->setContentsMargins(8, 5, 8, 5);
    tbLayout->setSpacing(5);

    cmbFilter_ = new QComboBox(toolbar_);
    cmbFilter_->setMinimumWidth(155);
    cmbFilter_->addItem(tr("All Lines (0)"), static_cast<int>(AlignFilterMode::All));
    cmbFilter_->addItem(tr("Issues (0)"), static_cast<int>(AlignFilterMode::Issues));
    cmbFilter_->addItem(tr("Empty vs Text (0)"), static_cast<int>(AlignFilterMode::EmptyMismatch));
    cmbFilter_->addItem(tr("Missing [n] (0)"), static_cast<int>(AlignFilterMode::MissingMarkers));
    cmbFilter_->addItem(tr("Line Diff (0)"), static_cast<int>(AlignFilterMode::LineDiff));
    cmbFilter_->addItem(tr("OK (0)"), static_cast<int>(AlignFilterMode::Ok));

    btnPrevIssue_ = new QPushButton(tr("\u25B2 Prev"), toolbar_);
    btnPrevIssue_->setCursor(Qt::PointingHandCursor);
    btnPrevIssue_->setToolTip(tr("Previous issue row"));

    btnNextIssue_ = new QPushButton(tr("\u25BC Next"), toolbar_);
    btnNextIssue_->setCursor(Qt::PointingHandCursor);
    btnNextIssue_->setToolTip(tr("Next issue row"));

    btnInsertBlank_ = new QPushButton(tr("+ Blank"), toolbar_);
    btnInsertBlank_->setCursor(Qt::PointingHandCursor);
    btnInsertBlank_->setToolTip(tr("Insert blank line in Translation at selected row (pushes down)."));

    btnDeleteLine_ = new QPushButton(tr("\u2212 Delete"), toolbar_);
    btnDeleteLine_->setCursor(Qt::PointingHandCursor);
    btnDeleteLine_->setToolTip(tr("Delete selected Translation line (pulls lines below up)."));

    btnCopySource_ = new QPushButton(tr("Src \u2192 Trn"), toolbar_);
    btnCopySource_->setCursor(Qt::PointingHandCursor);
    btnCopySource_->setToolTip(tr("Copy Extracted Source text into Translation for the selected row."));

    btnUndo_ = new QPushButton(tr("Undo"), toolbar_);
    btnUndo_->setCursor(Qt::PointingHandCursor);
    btnUndo_->setEnabled(false);

    lblVisibleCount_ = new QLabel(tr("0/0"), toolbar_);
    lblVisibleCount_->setObjectName(QStringLiteral("panelHeaderMeta"));

    editSearch_ = new QLineEdit(toolbar_);
    editSearch_->setPlaceholderText(tr("Filter text..."));
    editSearch_->setClearButtonEnabled(true);
    editSearch_->setMinimumWidth(140);
    editSearch_->setMaximumWidth(230);

    tbLayout->addWidget(cmbFilter_);
    tbLayout->addWidget(btnPrevIssue_);
    tbLayout->addWidget(btnNextIssue_);
    tbLayout->addSpacing(4);
    tbLayout->addWidget(btnInsertBlank_);
    tbLayout->addWidget(btnDeleteLine_);
    tbLayout->addWidget(btnCopySource_);
    tbLayout->addWidget(btnUndo_);
    tbLayout->addStretch();
    tbLayout->addWidget(lblVisibleCount_);
    tbLayout->addWidget(editSearch_);

    table_ = new QTableWidget(0, ColCount, this);
    table_->setHorizontalHeaderLabels({
        tr("#"),
        tr("Extracted Source"),
        tr("Translation"),
        tr("Status"),
        tr("Fix")
    });
    table_->setFrameShape(QFrame::NoFrame);
    table_->setAlternatingRowColors(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::DoubleClicked |
                            QAbstractItemView::EditKeyPressed);
    table_->setWordWrap(true);
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->verticalHeader()->setMinimumSectionSize(23);
    table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    table_->viewport()->setMouseTracking(true);

    QHeaderView *hdr = table_->horizontalHeader();
    hdr->setStretchLastSection(false);
    hdr->setSectionsMovable(false);
    hdr->setContextMenuPolicy(Qt::CustomContextMenu);
    hdr->setSectionResizeMode(ColLineNum, QHeaderView::Fixed);
    hdr->setSectionResizeMode(ColSource, QHeaderView::Stretch);
    hdr->setSectionResizeMode(ColTranslation, QHeaderView::Stretch);
    hdr->setSectionResizeMode(ColStatus, QHeaderView::Interactive);
    hdr->setSectionResizeMode(ColActions, QHeaderView::Fixed);
    resetColumns();

    sourceDelegate_ = new WrapTextEditDelegate(false, table_);
    translationDelegate_ = new WrapTextEditDelegate(true, table_);
    actionDelegate_ = new RowActionDelegate(table_);

    table_->setItemDelegateForColumn(ColSource, sourceDelegate_);
    table_->setItemDelegateForColumn(ColTranslation, translationDelegate_);
    table_->setItemDelegateForColumn(ColActions, actionDelegate_);

    lblEmptyHint_ = new QLabel(
        tr("No lines to align yet.\nPaste Source HTML in panel 1 and click Extract."),
        this);
    lblEmptyHint_->setAlignment(Qt::AlignCenter);
    lblEmptyHint_->setWordWrap(true);
    lblEmptyHint_->setObjectName(QStringLiteral("emptyHintLabel"));

    mainLayout->addWidget(toolbar_);
    mainLayout->addWidget(table_, 1);
    mainLayout->addWidget(lblEmptyHint_, 1);

    table_->hide();
    lblEmptyHint_->show();

    auto *undoShortcut = new QShortcut(QKeySequence::Undo, this);
    undoShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(undoShortcut, &QShortcut::activated, this, &AlignViewWidget::undoLastChange);

    connect(cmbFilter_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AlignViewWidget::onFilterComboChanged);
    connect(editSearch_, &QLineEdit::textChanged, this, &AlignViewWidget::onSearchTextChanged);
    connect(table_, &QTableWidget::cellChanged, this, &AlignViewWidget::onCellChanged);
    connect(table_, &QTableWidget::currentCellChanged,
            this, &AlignViewWidget::onCurrentCellChanged);
    connect(table_, &QTableWidget::customContextMenuRequested,
            this, &AlignViewWidget::showContextMenu);
    connect(hdr, &QHeaderView::customContextMenuRequested,
            this, &AlignViewWidget::showHeaderContextMenu);
    connect(actionDelegate_, &RowActionDelegate::insertBlankRequested,
            this, &AlignViewWidget::insertBlankAt);
    connect(actionDelegate_, &RowActionDelegate::deleteLineRequested,
            this, &AlignViewWidget::deleteLineAt);

    connect(btnPrevIssue_, &QPushButton::clicked, this, &AlignViewWidget::prevIssue);
    connect(btnNextIssue_, &QPushButton::clicked, this, &AlignViewWidget::nextIssue);
    connect(btnInsertBlank_, &QPushButton::clicked, this, &AlignViewWidget::onInsertBlankAction);
    connect(btnDeleteLine_, &QPushButton::clicked, this, &AlignViewWidget::onDeleteLineAction);
    connect(btnCopySource_, &QPushButton::clicked, this, &AlignViewWidget::onCopySourceAction);
    connect(btnUndo_, &QPushButton::clicked, this, &AlignViewWidget::undoLastChange);
}

void AlignViewWidget::resetColumns()
{
    table_->setColumnHidden(ColLineNum, false);
    table_->setColumnHidden(ColSource, false);
    table_->setColumnHidden(ColTranslation, false);
    table_->setColumnHidden(ColStatus, false);
    table_->setColumnHidden(ColActions, false);
    table_->setColumnWidth(ColLineNum, 44);
    table_->setColumnWidth(ColStatus, 130);
    table_->setColumnWidth(ColActions, 54);
}

QByteArray AlignViewWidget::saveHeaderState() const
{
    return table_->horizontalHeader()->saveState();
}

void AlignViewWidget::restoreHeaderState(const QByteArray &state)
{
    if (!state.isEmpty())
        table_->horizontalHeader()->restoreState(state);
    table_->setColumnHidden(ColSource, false);
    table_->setColumnHidden(ColTranslation, false);
}

void AlignViewWidget::loadData(const QStringList &sourceLines,
                               const QStringList &translationLines,
                               const QList<Katagami::LineTemplate> &templates)
{
    sourceLines_ = sourceLines;
    translationLines_ = translationLines;
    templates_ = templates;
    undoStack_.clear();
    btnUndo_->setEnabled(false);
    rebuildTable(-1);
}

void AlignViewWidget::clearAll()
{
    sourceLines_.clear();
    translationLines_.clear();
    templates_.clear();
    undoStack_.clear();
    rowStates_.clear();
    btnUndo_->setEnabled(false);
    actionDelegate_->clearHover();

    populating_ = true;
    table_->setRowCount(0);
    populating_ = false;

    table_->hide();
    lblEmptyHint_->show();
    emitCounts();
}

void AlignViewWidget::setFilterMode(AlignFilterMode mode)
{
    filterMode_ = mode;
    const int idx = cmbFilter_->findData(static_cast<int>(mode));
    if (idx >= 0 && cmbFilter_->currentIndex() != idx) {
        const bool blocked = cmbFilter_->blockSignals(true);
        cmbFilter_->setCurrentIndex(idx);
        cmbFilter_->blockSignals(blocked);
    }
    applyFilter();
}

void AlignViewWidget::applyTheme(const ThemeColors &colors)
{
    colors_ = colors;
    sourceDelegate_->setThemeColors(colors_);
    translationDelegate_->setThemeColors(colors_);
    actionDelegate_->setThemeColors(colors_);

    populating_ = true;
    for (int row = 0; row < table_->rowCount(); ++row)
        refreshRowDisplay(row);
    populating_ = false;
    table_->viewport()->update();
}

void AlignViewWidget::setEditorFont(const QFont &font)
{
    editorFont_ = font;
    table_->setFont(font);
    if (table_->rowCount() > 0)
        table_->resizeRowsToContents();
}

void AlignViewWidget::focusRow(int oneBasedLine)
{
    const int row = oneBasedLine - 1;
    if (row < 0 || row >= table_->rowCount())
        return;

    if (table_->isRowHidden(row)) {
        filterText_.clear();
        editSearch_->clear();
        setFilterMode(AlignFilterMode::All);
    }

    table_->selectRow(row);
    table_->scrollToItem(table_->item(row, ColTranslation), QAbstractItemView::PositionAtCenter);
    table_->setFocus();
}

AlignViewWidget::RowAnalysis AlignViewWidget::analyzePair(
    int row,
    const QStringList &sourceLines,
    const QStringList &translationLines,
    const QList<Katagami::LineTemplate> &templates)
{
    RowAnalysis res;
    const bool hasSource = (row < sourceLines.size());
    const bool hasTrans = (row < translationLines.size());
    const QString src = hasSource ? sourceLines.at(row) : QString();
    const QString trn = hasTrans ? translationLines.at(row) : QString();

    const bool srcEmpty = isEffectivelyEmpty(src);
    const bool trnEmpty = isEffectivelyEmpty(trn);

    const Katagami::LineTemplate *tmplPtr = nullptr;
    if (hasSource && templates.size() == sourceLines.size())
        tmplPtr = &templates.at(row);

    const QStringList missing = hasSource
                                    ? Katagami::findMissingPlaceholders(tmplPtr, src, trn)
                                    : QStringList();

    QStringList parts;

    if (!hasSource && hasTrans) {
        res.lineCountError = true;
        res.hasIssue = true;
        parts.append(QObject::tr("Extra line"));
    } else if (hasSource && !hasTrans) {
        res.lineCountError = true;
        res.hasIssue = true;
        if (!srcEmpty) {
            res.emptyMismatch = true;
            parts.append(QObject::tr("Missing line"));
        } else {
            parts.append(QObject::tr("Missing blank"));
        }
    } else if (srcEmpty != trnEmpty) {
        res.emptyMismatch = true;
        res.hasIssue = true;
        parts.append(srcEmpty ? QObject::tr("Source empty") : QObject::tr("Empty target"));
    }

    if (!missing.isEmpty()) {
        res.missingMarkers = true;
        res.hasIssue = true;
        parts.append(QObject::tr("Missing %1").arg(missing.join(QStringLiteral(", "))));
    }

    res.statusText = parts.isEmpty() ? QObject::tr("OK") : parts.join(QStringLiteral(" \u2022 "));
    return res;
}

AlignCounts AlignViewWidget::computeCounts(const QStringList &sourceLines,
                                           const QStringList &translationLines,
                                           const QList<Katagami::LineTemplate> &templates)
{
    AlignCounts c;
    c.sourceCount = static_cast<int>(sourceLines.size());
    c.translationCount = static_cast<int>(translationLines.size());
    c.totalRows = std::max(c.sourceCount, c.translationCount);

    for (int row = 0; row < c.totalRows; ++row) {
        const RowAnalysis st = analyzePair(row, sourceLines, translationLines, templates);
        if (st.hasIssue)
            ++c.issueCount;
        else
            ++c.okCount;
        if (st.emptyMismatch)
            ++c.emptyMismatchCount;
        if (st.missingMarkers)
            ++c.missingMarkerCount;
        if (st.lineCountError)
            ++c.lineDiffCount;
    }
    return c;
}

AlignCounts AlignViewWidget::currentCounts() const
{
    AlignCounts c;
    c.sourceCount = static_cast<int>(sourceLines_.size());
    c.translationCount = static_cast<int>(translationLines_.size());
    c.totalRows = static_cast<int>(rowStates_.size());
    for (const RowAnalysis &st : rowStates_) {
        if (st.hasIssue)
            ++c.issueCount;
        else
            ++c.okCount;
        if (st.emptyMismatch)
            ++c.emptyMismatchCount;
        if (st.missingMarkers)
            ++c.missingMarkerCount;
        if (st.lineCountError)
            ++c.lineDiffCount;
    }
    return c;
}

void AlignViewWidget::refreshFilterComboLabels(const AlignCounts &c)
{
    auto setLabel = [this](AlignFilterMode mode, const QString &text) {
        const int idx = cmbFilter_->findData(static_cast<int>(mode));
        if (idx >= 0)
            cmbFilter_->setItemText(idx, text);
    };
    setLabel(AlignFilterMode::All, tr("All Lines (%1)").arg(c.totalRows));
    setLabel(AlignFilterMode::Issues, tr("Issues (%1)").arg(c.issueCount));
    setLabel(AlignFilterMode::EmptyMismatch, tr("Empty vs Text (%1)").arg(c.emptyMismatchCount));
    setLabel(AlignFilterMode::MissingMarkers, tr("Missing [n] (%1)").arg(c.missingMarkerCount));
    setLabel(AlignFilterMode::LineDiff, tr("Line Diff (%1)").arg(c.lineDiffCount));
    setLabel(AlignFilterMode::Ok, tr("OK (%1)").arg(c.okCount));
}

void AlignViewWidget::rebuildTable(int selectRow)
{
    const int totalRows = static_cast<int>(std::max(sourceLines_.size(), translationLines_.size()));
    const bool hasAnyData = (totalRows > 0);

    actionDelegate_->clearHover();
    table_->setVisible(hasAnyData);
    lblEmptyHint_->setVisible(!hasAnyData);

    populating_ = true;
    table_->setRowCount(totalRows);
    rowStates_.resize(totalRows);

    for (int row = 0; row < totalRows; ++row) {
        for (int col = 0; col < ColCount; ++col) {
            if (!table_->item(row, col)) {
                auto *item = new QTableWidgetItem();
                if (col == ColLineNum) {
                    item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
                    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                } else if (col == ColSource) {
                    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                } else if (col == ColTranslation) {
                    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable);
                } else if (col == ColStatus) {
                    item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                } else if (col == ColActions) {
                    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                }
                table_->setItem(row, col, item);
            }
        }
        refreshRowDisplay(row);
    }

    table_->resizeRowsToContents();
    populating_ = false;

    emitCounts();

    if (selectRow >= 0 && selectRow < totalRows) {
        table_->selectRow(selectRow);
        table_->scrollToItem(table_->item(selectRow, ColTranslation),
                             QAbstractItemView::EnsureVisible);
    }
}

void AlignViewWidget::refreshRowDisplay(int row)
{
    if (row < 0 || row >= table_->rowCount())
        return;

    const bool hasSource = (row < sourceLines_.size());
    const bool hasTrans = (row < translationLines_.size());
    const QString src = hasSource ? sourceLines_.at(row) : QString();
    const QString trn = hasTrans ? translationLines_.at(row) : QString();

    const RowAnalysis st = analyzePair(row, sourceLines_, translationLines_, templates_);
    rowStates_[row] = st;

    QColor bg = (row % 2 == 1) ? colors_.tableAltBg : colors_.tableBg;
    QColor statusFg = colors_.okText;

    if (st.missingMarkers || st.lineCountError) {
        bg = colors_.errorBg;
        statusFg = colors_.errorText;
    } else if (st.emptyMismatch) {
        bg = colors_.warnBg;
        statusFg = colors_.warnText;
    }

    QTableWidgetItem *itemNum = table_->item(row, ColLineNum);
    QTableWidgetItem *itemSrc = table_->item(row, ColSource);
    QTableWidgetItem *itemTrn = table_->item(row, ColTranslation);
    QTableWidgetItem *itemSt = table_->item(row, ColStatus);
    QTableWidgetItem *itemAct = table_->item(row, ColActions);

    if (itemNum) {
        itemNum->setText(QString::number(row + 1));
        itemNum->setForeground(colors_.tableMutedText);
        itemNum->setBackground(bg);
    }

    if (itemSrc) {
        itemSrc->setText(src);
        itemSrc->setData(Qt::UserRole + 1,
                         !hasSource ? tr("(no source line)")
                                    : (src.isEmpty() && st.emptyMismatch ? tr("(empty)") : QString()));
        itemSrc->setForeground(colors_.tableText);
        itemSrc->setBackground(bg);
    }

    if (itemTrn) {
        itemTrn->setText(trn);
        itemTrn->setData(Qt::UserRole + 1,
                         !hasTrans ? tr("(missing line)")
                                   : (trn.isEmpty() && st.emptyMismatch ? tr("(empty)") : QString()));
        itemTrn->setForeground(colors_.tableText);
        itemTrn->setBackground(bg);
    }

    if (itemSt) {
        itemSt->setText(st.statusText);
        itemSt->setToolTip(st.statusText);
        itemSt->setForeground(statusFg);
        itemSt->setBackground(bg);
    }

    if (itemAct)
        itemAct->setBackground(bg);
}

void AlignViewWidget::applyFilter()
{
    const QString needle = filterText_.trimmed();
    int visible = 0;
    const int total = table_->rowCount();

    for (int row = 0; row < total; ++row) {
        const RowAnalysis &st = rowStates_.at(row);
        bool show = true;
        switch (filterMode_) {
        case AlignFilterMode::All:
            show = true;
            break;
        case AlignFilterMode::Issues:
            show = st.hasIssue;
            break;
        case AlignFilterMode::EmptyMismatch:
            show = st.emptyMismatch;
            break;
        case AlignFilterMode::MissingMarkers:
            show = st.missingMarkers;
            break;
        case AlignFilterMode::LineDiff:
            show = st.lineCountError;
            break;
        case AlignFilterMode::Ok:
            show = !st.hasIssue;
            break;
        }

        if (show && !needle.isEmpty()) {
            const QString src = (row < sourceLines_.size()) ? sourceLines_.at(row) : QString();
            const QString trn = (row < translationLines_.size()) ? translationLines_.at(row) : QString();
            show = src.contains(needle, Qt::CaseInsensitive) ||
                   trn.contains(needle, Qt::CaseInsensitive) ||
                   st.statusText.contains(needle, Qt::CaseInsensitive);
        }

        table_->setRowHidden(row, !show);
        if (show)
            ++visible;
    }

    lblVisibleCount_->setText(tr("%1/%2").arg(visible).arg(total));
}

void AlignViewWidget::emitCounts()
{
    const AlignCounts counts = currentCounts();
    refreshFilterComboLabels(counts);
    const bool hasIssues = (counts.issueCount > 0);
    btnPrevIssue_->setEnabled(hasIssues);
    btnNextIssue_->setEnabled(hasIssues);
    applyFilter();
    emit countsUpdated(counts);
}

void AlignViewWidget::pushUndoSnapshot()
{
    undoStack_.append(translationLines_);
    if (undoStack_.size() > kMaxUndoSteps)
        undoStack_.removeFirst();
    btnUndo_->setEnabled(true);
}

void AlignViewWidget::emitTranslationChanged()
{
    emit translationModified(translationLines_.join(QLatin1Char('\n')));
}

void AlignViewWidget::onFilterComboChanged(int index)
{
    if (index < 0)
        return;
    filterMode_ = static_cast<AlignFilterMode>(cmbFilter_->itemData(index).toInt());
    applyFilter();
}

void AlignViewWidget::onSearchTextChanged(const QString &text)
{
    filterText_ = text;
    applyFilter();
}

void AlignViewWidget::onCellChanged(int row, int column)
{
    if (populating_ || column != ColTranslation || row < 0)
        return;

    QTableWidgetItem *item = table_->item(row, column);
    if (!item)
        return;

    const QString newVal = item->text();
    const QString oldVal = (row < translationLines_.size()) ? translationLines_.at(row) : QString();
    if (newVal == oldVal && row < translationLines_.size())
        return;

    pushUndoSnapshot();

    while (translationLines_.size() <= row)
        translationLines_.append(QString());
    translationLines_[row] = newVal;

    populating_ = true;
    refreshRowDisplay(row);
    table_->resizeRowToContents(row);
    populating_ = false;

    emitCounts();
    emitTranslationChanged();
    emit currentLineChanged(row + 1);
}

void AlignViewWidget::onCurrentCellChanged(int currentRow, int /*currentColumn*/,
                                           int /*prevRow*/, int /*prevColumn*/)
{
    if (populating_ || currentRow < 0)
        return;
    emit currentLineChanged(currentRow + 1);
}

int AlignViewWidget::selectedRow() const
{
    return table_->currentRow();
}

void AlignViewWidget::onInsertBlankAction()
{
    const int row = selectedRow();
    if (row >= 0)
        insertBlankAt(row);
}

void AlignViewWidget::onDeleteLineAction()
{
    const int row = selectedRow();
    if (row >= 0)
        deleteLineAt(row);
}

void AlignViewWidget::onCopySourceAction()
{
    const int row = selectedRow();
    if (row >= 0)
        copySourceToTranslationAt(row);
}

void AlignViewWidget::insertBlankAt(int row)
{
    if (row < 0 || table_->rowCount() == 0)
        return;

    pushUndoSnapshot();

    while (translationLines_.size() < row)
        translationLines_.append(QString());
    translationLines_.insert(row, QString());

    rebuildTable(row);
    emitTranslationChanged();
}

void AlignViewWidget::deleteLineAt(int row)
{
    if (row < 0 || row >= translationLines_.size())
        return;

    pushUndoSnapshot();
    translationLines_.removeAt(row);

    const int maxRows = static_cast<int>(std::max(sourceLines_.size(), translationLines_.size()));
    const int nextSelect = std::min(row, maxRows - 1);
    rebuildTable(nextSelect);
    emitTranslationChanged();
}

void AlignViewWidget::copySourceToTranslationAt(int row)
{
    if (row < 0 || row >= sourceLines_.size())
        return;

    pushUndoSnapshot();
    while (translationLines_.size() <= row)
        translationLines_.append(QString());
    translationLines_[row] = sourceLines_.at(row);

    populating_ = true;
    refreshRowDisplay(row);
    table_->resizeRowToContents(row);
    populating_ = false;

    emitCounts();
    emitTranslationChanged();
    emit currentLineChanged(row + 1);
}

void AlignViewWidget::undoLastChange()
{
    if (undoStack_.isEmpty())
        return;

    translationLines_ = undoStack_.takeLast();
    btnUndo_->setEnabled(!undoStack_.isEmpty());

    rebuildTable(selectedRow());
    emitTranslationChanged();
}

void AlignViewWidget::stepIssue(int direction)
{
    const int count = table_->rowCount();
    if (count == 0)
        return;

    int start = selectedRow();
    if (start < 0)
        start = (direction > 0) ? -1 : 0;

    for (int step = 1; step <= count; ++step) {
        const int idx = (start + direction * step + count) % count;
        if (rowStates_.at(idx).hasIssue && !table_->isRowHidden(idx)) {
            table_->selectRow(idx);
            table_->scrollToItem(table_->item(idx, ColTranslation),
                                 QAbstractItemView::PositionAtCenter);
            return;
        }
    }

    if (filterMode_ != AlignFilterMode::All || !filterText_.isEmpty()) {
        filterText_.clear();
        editSearch_->clear();
        setFilterMode(AlignFilterMode::All);
        for (int step = 1; step <= count; ++step) {
            const int idx = (start + direction * step + count) % count;
            if (rowStates_.at(idx).hasIssue) {
                table_->selectRow(idx);
                table_->scrollToItem(table_->item(idx, ColTranslation),
                                     QAbstractItemView::PositionAtCenter);
                return;
            }
        }
    }
}

void AlignViewWidget::prevIssue()
{
    stepIssue(-1);
}

void AlignViewWidget::nextIssue()
{
    stepIssue(1);
}

void AlignViewWidget::showContextMenu(const QPoint &pos)
{
    const QModelIndex idx = table_->indexAt(pos);
    if (!idx.isValid())
        return;

    const int row = idx.row();
    table_->selectRow(row);

    QMenu menu(this);
    QAction *actInsert = menu.addAction(tr("Insert Blank Line Here (Push Down)"));
    QAction *actDelete = menu.addAction(tr("Delete Translation Line Here (Pull Up)"));
    actDelete->setEnabled(row < translationLines_.size());
    QAction *actCopySrc = menu.addAction(tr("Copy Source to Translation"));
    actCopySrc->setEnabled(row < sourceLines_.size());
    menu.addSeparator();
    QAction *actJump = menu.addAction(tr("Jump to Line %1 in Main Window").arg(row + 1));

    QAction *chosen = menu.exec(table_->viewport()->mapToGlobal(pos));
    if (chosen == actInsert)
        insertBlankAt(row);
    else if (chosen == actDelete)
        deleteLineAt(row);
    else if (chosen == actCopySrc)
        copySourceToTranslationAt(row);
    else if (chosen == actJump)
        emit jumpToEditorLineRequested(row + 1);
}

void AlignViewWidget::showHeaderContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    auto addToggle = [&](const QString &label, int col) {
        QAction *act = menu.addAction(label);
        act->setCheckable(true);
        act->setChecked(!table_->isColumnHidden(col));
        connect(act, &QAction::toggled, this, [this, col](bool visible) {
            table_->setColumnHidden(col, !visible);
        });
    };

    addToggle(tr("Line #"), ColLineNum);
    addToggle(tr("Status"), ColStatus);
    addToggle(tr("Fix Buttons (+/\u2212)"), ColActions);
    menu.addSeparator();
    QAction *actReset = menu.addAction(tr("Reset Column Widths"));
    connect(actReset, &QAction::triggered, this, &AlignViewWidget::resetColumns);

    menu.exec(table_->horizontalHeader()->mapToGlobal(pos));
}

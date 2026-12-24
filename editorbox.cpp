#include "editorbox.h"

#include <QApplication>
#include <QClipboard>
#include <QEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFormat>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

class LineNumberArea : public QWidget {
public:
    explicit LineNumberArea(CodeTextEdit *editor)
        : QWidget(editor), editor_(editor)
    {
    }

    QSize sizeHint() const override
    {
        return QSize(editor_->lineNumberAreaWidth(), 0);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        editor_->lineNumberAreaPaintEvent(event);
    }

private:
    CodeTextEdit *editor_;
};

CodeTextEdit::CodeTextEdit(QWidget *parent)
    : QPlainTextEdit(parent),
      lineNumberArea_(new LineNumberArea(this))
{
    setFrameShape(QFrame::NoFrame);

    connect(this, &QPlainTextEdit::blockCountChanged,
            this, &CodeTextEdit::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest,
            this, &CodeTextEdit::updateLineNumberArea);

    updateLineNumberAreaWidth(0);
}

void CodeTextEdit::setThemeColors(const EditorThemeColors &colors)
{
    colors_ = colors;
    setStyleSheet(QStringLiteral(
                      "QPlainTextEdit { background-color: %1; color: %2; border: none; }")
                      .arg(colors_.editorBackground.name(), colors_.editorText.name()));
    refreshExtraSelections();
    lineNumberArea_->update();
}

int CodeTextEdit::lineNumberAreaWidth() const
{
    int digits = 2;
    int maxLines = std::max(1, blockCount());
    while (maxLines >= 10) {
        maxLines /= 10;
        ++digits;
    }
    return 8 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * std::max(3, digits);
}

void CodeTextEdit::updateLineNumberAreaWidth(int /*newBlockCount*/)
{
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void CodeTextEdit::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy != 0)
        lineNumberArea_->scroll(0, dy);
    else
        lineNumberArea_->update(0, rect.y(), lineNumberArea_->width(), rect.height());

    if (rect.contains(viewport()->rect()))
        updateLineNumberAreaWidth(0);
}

void CodeTextEdit::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    const QRect cr = contentsRect();
    lineNumberArea_->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void CodeTextEdit::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter painter(lineNumberArea_);
    painter.fillRect(event->rect(), colors_.gutterBackground);

    painter.setPen(colors_.gutterBorder);
    painter.drawLine(lineNumberArea_->width() - 1, event->rect().top(),
                     lineNumberArea_->width() - 1, event->rect().bottom());

    painter.setFont(font());

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    const int lineHeight = fontMetrics().height();
    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const int oneBased = blockNumber + 1;
            const bool isActive = (activeSyncLine_ == oneBased);
            if (isActive) {
                painter.fillRect(0, top, lineNumberArea_->width() - 1, lineHeight,
                                 colors_.activeSyncLine);
            }
            painter.setPen(isActive ? colors_.editorText : colors_.gutterText);
            painter.drawText(0, top, lineNumberArea_->width() - 5, lineHeight,
                             Qt::AlignRight | Qt::AlignTop, QString::number(oneBased));
        }

        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

void CodeTextEdit::setReplacedLines(const QList<int> &oneBasedLines)
{
    replacedLines_ = oneBasedLines;
    refreshExtraSelections();
}

void CodeTextEdit::clearReplacedLines()
{
    if (replacedLines_.isEmpty())
        return;
    replacedLines_.clear();
    refreshExtraSelections();
}

void CodeTextEdit::setWarningLines(const QList<int> &oneBasedLines)
{
    warningLines_ = oneBasedLines;
    refreshExtraSelections();
}

void CodeTextEdit::setActiveSyncLine(int oneBasedLine)
{
    if (activeSyncLine_ == oneBasedLine)
        return;
    activeSyncLine_ = oneBasedLine;
    refreshExtraSelections();
    lineNumberArea_->update();
}

void CodeTextEdit::setSearchHighlights(const QList<QTextCursor> &matches, int currentIndex)
{
    searchMatches_ = matches;
    currentMatchIndex_ = currentIndex;
    refreshExtraSelections();
}

void CodeTextEdit::jumpToLine(int oneBasedLine)
{
    const int targetBlockIndex = std::clamp(oneBasedLine - 1, 0, std::max(0, blockCount() - 1));
    QTextBlock block = document()->findBlockByNumber(targetBlockIndex);
    if (!block.isValid())
        return;

    QTextCursor cursor(block);
    setTextCursor(cursor);
    centerCursor();
    setFocus();
}

void CodeTextEdit::scrollToLineVisible(int oneBasedLine)
{
    if (oneBasedLine < 1 || blockCount() <= 0)
        return;

    const int targetBlockIndex = std::clamp(oneBasedLine - 1, 0, blockCount() - 1);
    QTextBlock block = document()->findBlockByNumber(targetBlockIndex);
    if (!block.isValid())
        return;

    QScrollBar *vbar = verticalScrollBar();
    if (!vbar)
        return;

    const int lineHeight = std::max(1, fontMetrics().lineSpacing());
    const qreal desiredTop = viewport()->height() * 0.30;

    int lo = vbar->minimum();
    int hi = vbar->maximum();
    int bestVal = vbar->value();
    qreal bestAbs = std::numeric_limits<qreal>::max();
    int prevSign = 0;
    bool crossed = false;

    for (int step = 0; step < 20 && lo <= hi; ++step) {
        const QRectF geom = blockBoundingGeometry(block).translated(contentOffset());
        const qreal diffPx = geom.top() - desiredTop;
        const qreal absDiff = std::abs(diffPx);

        if (absDiff < bestAbs) {
            bestAbs = absDiff;
            bestVal = vbar->value();
        }
        if (absDiff <= lineHeight * 0.75)
            break;

        const int sign = (diffPx > 0) ? 1 : -1;
        if (prevSign != 0 && sign != prevSign)
            crossed = true;
        prevSign = sign;

        const int cur = vbar->value();
        if (sign > 0)
            lo = cur + 1;
        else
            hi = cur - 1;
        if (lo > hi)
            break;

        int nextVal = cur;
        if (crossed) {
            nextVal = lo + (hi - lo) / 2;
        } else {
            int delta = qRound(diffPx / lineHeight);
            if (delta == 0)
                delta = sign;
            nextVal = std::clamp(cur + delta, lo, hi);
        }

        if (nextVal == cur)
            break;
        vbar->setValue(nextVal);
    }

    if (vbar->value() != bestVal)
        vbar->setValue(bestVal);
}

void CodeTextEdit::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        const int angleY = event->angleDelta().y();
        if (angleY != 0) {
            emit fontZoomDeltaRequested(angleY > 0 ? 1 : -1);
            event->accept();
            return;
        }
    }
    QPlainTextEdit::wheelEvent(event);
}

void CodeTextEdit::mouseReleaseEvent(QMouseEvent *event)
{
    QPlainTextEdit::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton)
        emit lineClicked(currentLineNumber());
}

int CodeTextEdit::currentLineNumber() const
{
    return textCursor().blockNumber() + 1;
}

void CodeTextEdit::refreshExtraSelections()
{
    QList<QTextEdit::ExtraSelection> selections;

    for (int ln : replacedLines_) {
        QTextBlock block = document()->findBlockByNumber(ln - 1);
        if (!block.isValid())
            continue;
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(colors_.replacedLine);
        sel.format.setProperty(QTextFormat::FullWidthSelection, true);
        sel.cursor = QTextCursor(block);
        sel.cursor.clearSelection();
        selections.append(sel);
    }

    for (int ln : warningLines_) {
        QTextBlock block = document()->findBlockByNumber(ln - 1);
        if (!block.isValid())
            continue;
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(colors_.warningLine);
        sel.format.setProperty(QTextFormat::FullWidthSelection, true);
        sel.cursor = QTextCursor(block);
        sel.cursor.clearSelection();
        selections.append(sel);
    }

    if (activeSyncLine_ >= 1 && activeSyncLine_ <= blockCount()) {
        QTextBlock block = document()->findBlockByNumber(activeSyncLine_ - 1);
        if (block.isValid()) {
            QTextEdit::ExtraSelection sel;
            sel.format.setBackground(colors_.activeSyncLine);
            sel.format.setProperty(QTextFormat::FullWidthSelection, true);
            sel.cursor = QTextCursor(block);
            sel.cursor.clearSelection();
            selections.append(sel);
        }
    }

    for (const QTextCursor &matchCursor : searchMatches_) {
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(colors_.searchHighlight);
        sel.cursor = matchCursor;
        selections.append(sel);
    }

    if (currentMatchIndex_ >= 0 && currentMatchIndex_ < searchMatches_.size()) {
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(colors_.searchCurrent);
        sel.cursor = searchMatches_.at(currentMatchIndex_);
        selections.append(sel);
    }

    setExtraSelections(selections);
}

class ElidedLabel : public QLabel {
public:
    explicit ElidedLabel(const QString &text, QWidget *parent = nullptr)
        : QLabel(parent), fullText_(text)
    {
        setToolTip(fullText_);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        updateElidedText();
    }

    QSize sizeHint() const override
    {
        const QFontMetrics fm(font());
        return QSize(fm.horizontalAdvance(fullText_), QLabel::sizeHint().height());
    }

    QSize minimumSizeHint() const override
    {
        const QFontMetrics fm(font());
        return QSize(std::min(24, fm.horizontalAdvance(fullText_)),
                     QLabel::minimumSizeHint().height());
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        updateElidedText();
    }

    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
            updateElidedText();
            updateGeometry();
        }
    }

private:
    void updateElidedText()
    {
        const int avail = contentsRect().width();
        if (avail <= 0) {
            if (text() != fullText_)
                QLabel::setText(fullText_);
            return;
        }
        const QFontMetrics fm(font());
        const QString elided = fm.elidedText(fullText_, Qt::ElideRight, avail);
        if (text() != elided)
            QLabel::setText(elided);
    }

    QString fullText_;
};

EditorBox::EditorBox(const QString &title, QWidget *parent)
    : QWidget(parent),
      titleText_(title),
      copyBaseLabel_(tr("Copy"))
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    headerWidget_ = new QWidget(this);
    headerWidget_->setObjectName(QStringLiteral("panelHeader"));
    headerWidget_->setAttribute(Qt::WA_StyledBackground, true);
    auto *headerLayout = new QHBoxLayout(headerWidget_);
    headerLayout->setContentsMargins(5, 2, 4, 2);
    headerLayout->setSpacing(3);

    lblTitle_ = new ElidedLabel(titleText_, headerWidget_);
    lblTitle_->setObjectName(QStringLiteral("panelHeaderTitle"));

    lblLineCount_ = new QLabel(tr("0 lines"), headerWidget_);
    lblLineCount_->setObjectName(QStringLiteral("panelHeaderMeta"));

    btnSearch_ = new QToolButton(headerWidget_);
    btnSearch_->setCheckable(true);
    btnSearch_->setAutoRaise(true);
    btnSearch_->setToolButtonStyle(Qt::ToolButtonIconOnly);
    btnSearch_->setIconSize(QSize(13, 13));
    btnSearch_->setCursor(Qt::PointingHandCursor);
    btnSearch_->setToolTip(tr("Find in panel (Ctrl+F)"));
    btnSearch_->setIcon(ThemeManager::makeActionIcon(ActionIcon::Search, iconColor_));

    btnCopy_ = new QPushButton(copyBaseLabel_, headerWidget_);
    btnCopy_->setCursor(Qt::PointingHandCursor);
    btnCopy_->setObjectName(QStringLiteral("headerButton"));

    btnClear_ = new QPushButton(tr("Clear"), headerWidget_);
    btnClear_->setCursor(Qt::PointingHandCursor);
    btnClear_->setObjectName(QStringLiteral("headerButton"));
    btnClear_->setToolTip(tr("Clear panel text (Ctrl+Z to undo)"));

    btnPrimaryAction_ = new QPushButton(headerWidget_);
    btnPrimaryAction_->setCursor(Qt::PointingHandCursor);
    btnPrimaryAction_->setIconSize(QSize(14, 14));
    btnPrimaryAction_->setObjectName(QStringLiteral("headerButton"));
    btnPrimaryAction_->setVisible(false);

    headerLayout->addWidget(lblTitle_);
    headerLayout->addWidget(lblLineCount_);
    headerLayout->addStretch();
    headerLayout->addWidget(btnSearch_);
    headerLayout->addWidget(btnCopy_);
    headerLayout->addWidget(btnClear_);
    headerLayout->addWidget(btnPrimaryAction_);

    // Slim Find bar: hidden by default; toggle with search icon or Ctrl+F.
    searchBar_ = new QWidget(this);
    searchBar_->setObjectName(QStringLiteral("searchBar"));
    searchBar_->setAttribute(Qt::WA_StyledBackground, true);
    auto *searchLayout = new QHBoxLayout(searchBar_);
    searchLayout->setContentsMargins(5, 2, 5, 2);
    searchLayout->setSpacing(4);

    editSearch_ = new QLineEdit(searchBar_);
    editSearch_->setPlaceholderText(tr("Find in panel... (Esc to close)"));
    editSearch_->setClearButtonEnabled(true);
    editSearch_->installEventFilter(this);

    lblMatchCount_ = new QLabel(QStringLiteral("0/0"), searchBar_);
    lblMatchCount_->setMinimumWidth(36);
    lblMatchCount_->setAlignment(Qt::AlignCenter);
    lblMatchCount_->setObjectName(QStringLiteral("panelHeaderMeta"));

    btnPrev_ = new QPushButton(QStringLiteral("\u25B2"), searchBar_);
    btnPrev_->setFixedWidth(24);
    btnPrev_->setCursor(Qt::PointingHandCursor);
    btnPrev_->setToolTip(tr("Previous match"));

    btnNext_ = new QPushButton(QStringLiteral("\u25BC"), searchBar_);
    btnNext_->setFixedWidth(24);
    btnNext_->setCursor(Qt::PointingHandCursor);
    btnNext_->setToolTip(tr("Next match"));

    btnCloseSearch_ = new QPushButton(QStringLiteral("\u00D7"), searchBar_);
    btnCloseSearch_->setFixedWidth(22);
    btnCloseSearch_->setCursor(Qt::PointingHandCursor);
    btnCloseSearch_->setToolTip(tr("Hide Find bar (Esc)"));

    searchLayout->addWidget(editSearch_, 1);
    searchLayout->addWidget(lblMatchCount_);
    searchLayout->addWidget(btnPrev_);
    searchLayout->addWidget(btnNext_);
    searchLayout->addWidget(btnCloseSearch_);
    searchBar_->setVisible(false);

    editor_ = new CodeTextEdit(this);

    mainLayout->addWidget(headerWidget_);
    mainLayout->addWidget(searchBar_);
    mainLayout->addWidget(editor_, 1);

    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    findShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findShortcut, &QShortcut::activated, this, &EditorBox::focusSearch);

    connect(btnSearch_, &QToolButton::toggled, this, &EditorBox::onSearchButtonToggled);
    connect(editSearch_, &QLineEdit::textChanged, this, &EditorBox::performSearch);
    connect(editSearch_, &QLineEdit::returnPressed, this, &EditorBox::nextMatch);
    connect(btnPrev_, &QPushButton::clicked, this, &EditorBox::prevMatch);
    connect(btnNext_, &QPushButton::clicked, this, &EditorBox::nextMatch);
    connect(btnCloseSearch_, &QPushButton::clicked, this, &EditorBox::closeSearchBar);
    connect(btnCopy_, &QPushButton::clicked, this, &EditorBox::copyAll);
    connect(btnClear_, &QPushButton::clicked, this, &EditorBox::onClearButtonClicked);
    connect(btnPrimaryAction_, &QPushButton::clicked,
            this, &EditorBox::primaryActionTriggered);

    connect(editor_, &QPlainTextEdit::textChanged, this, [this]() {
        updateHeaderLabel();
        if (!editSearch_->text().isEmpty())
            performSearch();
        if (!suppressContentSignals_)
            emit contentChanged();
    });
    connect(editor_, &QPlainTextEdit::cursorPositionChanged, this, [this]() {
        if (!suppressContentSignals_)
            emit cursorLineChanged(editor_->currentLineNumber());
    });
    connect(editor_, &CodeTextEdit::lineClicked, this, [this](int line) {
        if (!suppressContentSignals_)
            emit cursorLineChanged(line);
    });
    connect(editor_, &CodeTextEdit::fontZoomDeltaRequested,
            this, &EditorBox::fontZoomDeltaRequested);
}

void EditorBox::setCopyButtonText(const QString &label)
{
    copyBaseLabel_ = label;
    btnCopy_->setText(label);
}

void EditorBox::setPrimaryAction(const QString &label,
                                 const QString &tooltip,
                                 ActionIcon icon)
{
    primaryActionIcon_ = icon;
    btnPrimaryAction_->setText(label);
    btnPrimaryAction_->setToolTip(tooltip);
    btnPrimaryAction_->setIcon(ThemeManager::makeActionIcon(primaryActionIcon_, iconColor_));
    btnPrimaryAction_->setVisible(!label.isEmpty());
}

void EditorBox::setSearchBarAlwaysVisible(bool alwaysVisible)
{
    searchAlwaysVisible_ = alwaysVisible;
    btnCloseSearch_->setVisible(!alwaysVisible);

    const bool blocked = btnSearch_->blockSignals(true);
    if (alwaysVisible) {
        searchBar_->show();
        btnSearch_->setChecked(true);
    } else if (editSearch_->text().isEmpty() && !editSearch_->hasFocus()) {
        searchBar_->hide();
        btnSearch_->setChecked(false);
    }
    btnSearch_->blockSignals(blocked);
}

void EditorBox::onSearchButtonToggled(bool checked)
{
    if (searchAlwaysVisible_) {
        const bool blocked = btnSearch_->blockSignals(true);
        btnSearch_->setChecked(true);
        btnSearch_->blockSignals(blocked);
        searchBar_->show();
        editSearch_->setFocus();
        editSearch_->selectAll();
        return;
    }

    if (checked) {
        searchBar_->show();
        editSearch_->setFocus();
        editSearch_->selectAll();
    } else {
        closeSearchBar();
    }
}

bool EditorBox::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == editSearch_ && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            closeSearchBar();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

QString EditorBox::text() const
{
    return editor_->toPlainText();
}

void EditorBox::setText(const QString &content)
{
    editor_->setPlainText(content);
    updateHeaderLabel();
    if (!editSearch_->text().isEmpty())
        performSearch();
    else
        clearSearchState();
}

void EditorBox::setTextSilently(const QString &content)
{
    if (editor_->toPlainText() == content)
        return;

    const int scrollVal = editor_->verticalScrollBar() ? editor_->verticalScrollBar()->value() : 0;
    suppressContentSignals_ = true;
    editor_->setPlainText(content);
    suppressContentSignals_ = false;
    if (editor_->verticalScrollBar())
        editor_->verticalScrollBar()->setValue(scrollVal);

    updateHeaderLabel();
    if (!editSearch_->text().isEmpty())
        performSearch();
    else
        clearSearchState();
}

void EditorBox::clearText()
{
    // Remove text through a QTextCursor selection so Ctrl+Z undo remains intact.
    if (!editor_->toPlainText().isEmpty()) {
        QTextCursor cursor = editor_->textCursor();
        cursor.beginEditBlock();
        cursor.select(QTextCursor::Document);
        cursor.removeSelectedText();
        cursor.endEditBlock();
        editor_->setTextCursor(cursor);
    }
    clearReplacedLines();
    clearWarningLines();
    setActiveSyncLine(-1);
    editSearch_->clear();
    clearSearchState();
    hideSearchIfNotPinned();
    updateHeaderLabel();
}

void EditorBox::onClearButtonClicked()
{
    clearText();
    emit clearedByButton();
}

void EditorBox::setReplacedLines(const QList<int> &oneBasedLines)
{
    editor_->setReplacedLines(oneBasedLines);
}

void EditorBox::clearReplacedLines()
{
    editor_->clearReplacedLines();
}

void EditorBox::setWarningLines(const QList<int> &oneBasedLines)
{
    editor_->setWarningLines(oneBasedLines);
}

void EditorBox::clearWarningLines()
{
    editor_->setWarningLines({});
}

void EditorBox::setActiveSyncLine(int oneBasedLine)
{
    editor_->setActiveSyncLine(oneBasedLine);
}

void EditorBox::jumpToLine(int oneBasedLine)
{
    editor_->jumpToLine(oneBasedLine);
}

void EditorBox::scrollToLineVisible(int oneBasedLine)
{
    editor_->scrollToLineVisible(oneBasedLine);
}

int EditorBox::currentLineNumber() const
{
    return editor_->currentLineNumber();
}

bool EditorBox::hasEditorFocus() const
{
    return editor_->hasFocus();
}

void EditorBox::setEditorFont(const QFont &font)
{
    editor_->setFont(font);
}

void EditorBox::setWordWrapEnabled(bool enabled)
{
    editor_->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
}

void EditorBox::applyTheme(const ThemeColors &theme)
{
    EditorThemeColors colors;
    colors.editorBackground = theme.editorBg;
    colors.editorText = theme.editorText;
    colors.gutterBackground = theme.gutterBg;
    colors.gutterText = theme.gutterText;
    colors.gutterBorder = theme.gutterBorder;
    colors.searchHighlight = theme.searchHighlight;
    colors.searchCurrent = theme.searchCurrent;
    colors.replacedLine = theme.replacedLine;
    colors.warningLine = theme.warningLine;
    colors.activeSyncLine = theme.activeSyncLine;
    editor_->setThemeColors(colors);

    iconColor_ = theme.iconColor;
    btnSearch_->setIcon(ThemeManager::makeActionIcon(ActionIcon::Search, iconColor_));
    if (primaryActionIcon_ != ActionIcon::None)
        btnPrimaryAction_->setIcon(ThemeManager::makeActionIcon(primaryActionIcon_, iconColor_));
}

void EditorBox::focusSearch()
{
    const bool blocked = btnSearch_->blockSignals(true);
    btnSearch_->setChecked(true);
    btnSearch_->blockSignals(blocked);
    searchBar_->show();
    editSearch_->setFocus();
    editSearch_->selectAll();
}

void EditorBox::hideSearchIfNotPinned()
{
    if (!searchAlwaysVisible_) {
        searchBar_->hide();
        const bool blocked = btnSearch_->blockSignals(true);
        btnSearch_->setChecked(false);
        btnSearch_->blockSignals(blocked);
    }
}

void EditorBox::closeSearchBar()
{
    editSearch_->clear();
    clearSearchState();
    hideSearchIfNotPinned();
    editor_->setFocus();
}

int EditorBox::lineCount() const
{
    const QString content = editor_->toPlainText();
    if (content.isEmpty())
        return 0;
    return static_cast<int>(content.count(QLatin1Char('\n'))) + 1;
}

void EditorBox::updateHeaderLabel()
{
    const int lines = lineCount();
    lblLineCount_->setText(lines == 1 ? tr("1 line") : tr("%1 lines").arg(lines));
}

void EditorBox::performSearch()
{
    searchMatches_.clear();
    currentMatchIndex_ = -1;

    const QString query = editSearch_->text();
    if (!query.isEmpty()) {
        QTextDocument *doc = editor_->document();
        QTextCursor cursor(doc);
        while (true) {
            cursor = doc->find(query, cursor);
            if (cursor.isNull())
                break;
            searchMatches_.append(cursor);
            if (cursor.selectionStart() == cursor.selectionEnd())
                break;
        }
    }

    if (!searchMatches_.isEmpty()) {
        currentMatchIndex_ = 0;
        gotoMatch();
    } else {
        editor_->setSearchHighlights({}, -1);
        updateMatchCounter();
    }
}

void EditorBox::gotoMatch()
{
    if (searchMatches_.isEmpty())
        return;

    editor_->setSearchHighlights(searchMatches_, currentMatchIndex_);
    const QTextCursor &active = searchMatches_.at(currentMatchIndex_);
    editor_->setTextCursor(active);
    editor_->ensureCursorVisible();
    updateMatchCounter();
}

void EditorBox::nextMatch()
{
    if (searchMatches_.isEmpty()) {
        performSearch();
        return;
    }
    currentMatchIndex_ = (currentMatchIndex_ + 1) % static_cast<int>(searchMatches_.size());
    gotoMatch();
}

void EditorBox::prevMatch()
{
    if (searchMatches_.isEmpty()) {
        performSearch();
        return;
    }
    const int total = static_cast<int>(searchMatches_.size());
    currentMatchIndex_ = (currentMatchIndex_ - 1 + total) % total;
    gotoMatch();
}

void EditorBox::clearSearchState()
{
    searchMatches_.clear();
    currentMatchIndex_ = -1;
    editor_->setSearchHighlights({}, -1);
    updateMatchCounter();
}

void EditorBox::updateMatchCounter()
{
    const int total = static_cast<int>(searchMatches_.size());
    const int current = total > 0 ? currentMatchIndex_ + 1 : 0;
    lblMatchCount_->setText(QStringLiteral("%1/%2").arg(current).arg(total));
}

void EditorBox::copyAll()
{
    const QString content = editor_->toPlainText();
    if (content.trimmed().isEmpty())
        return;

    QApplication::clipboard()->setText(content);

    btnCopy_->setText(tr("Copied!"));
    btnCopy_->setEnabled(false);

    QPointer<QPushButton> safeBtn = btnCopy_;
    const QString restoreText = copyBaseLabel_;
    QTimer::singleShot(1100, this, [safeBtn, restoreText]() {
        if (!safeBtn)
            return;
        safeBtn->setText(restoreText);
        safeBtn->setEnabled(true);
    });
}

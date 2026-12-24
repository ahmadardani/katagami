#ifndef KATAGAMI_EDITORBOX_H
#define KATAGAMI_EDITORBOX_H

#include "thememanager.h"

#include <QColor>
#include <QFont>
#include <QList>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QWidget>

class QLabel;
class QLineEdit;
class QMouseEvent;
class QPushButton;
class QToolButton;
class QWheelEvent;
class LineNumberArea;

struct EditorThemeColors {
    QColor editorBackground;
    QColor editorText;
    QColor gutterBackground;
    QColor gutterText;
    QColor gutterBorder;
    QColor searchHighlight;
    QColor searchCurrent;
    QColor replacedLine;
    QColor warningLine;
    QColor activeSyncLine;
};

class CodeTextEdit : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit CodeTextEdit(QWidget *parent = nullptr);

    void setThemeColors(const EditorThemeColors &colors);
    void setReplacedLines(const QList<int> &oneBasedLines);
    void clearReplacedLines();
    void setWarningLines(const QList<int> &oneBasedLines);
    void setActiveSyncLine(int oneBasedLine);
    void setSearchHighlights(const QList<QTextCursor> &matches, int currentIndex);
    void jumpToLine(int oneBasedLine);
    void scrollToLineVisible(int oneBasedLine);
    int currentLineNumber() const;

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);

signals:
    void fontZoomDeltaRequested(int deltaPt);
    void lineClicked(int oneBasedLine);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private slots:
    void updateLineNumberAreaWidth(int newBlockCount);
    void updateLineNumberArea(const QRect &rect, int dy);

private:
    void refreshExtraSelections();

    LineNumberArea *lineNumberArea_ = nullptr;
    EditorThemeColors colors_;
    QList<int> replacedLines_;
    QList<int> warningLines_;
    int activeSyncLine_ = -1;
    QList<QTextCursor> searchMatches_;
    int currentMatchIndex_ = -1;
};

class EditorBox : public QWidget {
    Q_OBJECT

public:
    explicit EditorBox(const QString &title, QWidget *parent = nullptr);

    QString text() const;
    void setText(const QString &content);
    void setTextSilently(const QString &content);
    void clearText();

    void setCopyButtonText(const QString &label);
    void setPrimaryAction(const QString &label,
                          const QString &tooltip = QString(),
                          ActionIcon icon = ActionIcon::None);
    void setSearchBarAlwaysVisible(bool alwaysVisible);

    void setReplacedLines(const QList<int> &oneBasedLines);
    void clearReplacedLines();
    void setWarningLines(const QList<int> &oneBasedLines);
    void clearWarningLines();
    void setActiveSyncLine(int oneBasedLine);
    void jumpToLine(int oneBasedLine);
    void scrollToLineVisible(int oneBasedLine);
    int currentLineNumber() const;
    bool hasEditorFocus() const;

    void setEditorFont(const QFont &font);
    void setWordWrapEnabled(bool enabled);
    void applyTheme(const ThemeColors &theme);
    void focusSearch();
    void hideSearchIfNotPinned();

    int lineCount() const;

signals:
    void contentChanged();
    void cursorLineChanged(int oneBasedLine);
    void primaryActionTriggered();
    void clearedByButton();
    void fontZoomDeltaRequested(int deltaPt);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onSearchButtonToggled(bool checked);
    void performSearch();
    void nextMatch();
    void prevMatch();
    void copyAll();
    void onClearButtonClicked();
    void updateHeaderLabel();
    void closeSearchBar();

private:
    void clearSearchState();
    void gotoMatch();
    void updateMatchCounter();

    QString titleText_;
    QString copyBaseLabel_;
    ActionIcon primaryActionIcon_ = ActionIcon::None;
    QColor iconColor_{QStringLiteral("#3a3f45")};
    bool searchAlwaysVisible_ = false;
    bool suppressContentSignals_ = false;

    QWidget *headerWidget_ = nullptr;
    QLabel *lblTitle_ = nullptr;
    QLabel *lblLineCount_ = nullptr;
    QToolButton *btnSearch_ = nullptr;
    QPushButton *btnCopy_ = nullptr;
    QPushButton *btnClear_ = nullptr;
    QPushButton *btnPrimaryAction_ = nullptr;

    QWidget *searchBar_ = nullptr;
    QLineEdit *editSearch_ = nullptr;
    QLabel *lblMatchCount_ = nullptr;
    QPushButton *btnPrev_ = nullptr;
    QPushButton *btnNext_ = nullptr;
    QPushButton *btnCloseSearch_ = nullptr;

    CodeTextEdit *editor_ = nullptr;

    QList<QTextCursor> searchMatches_;
    int currentMatchIndex_ = -1;
};

#endif // KATAGAMI_EDITORBOX_H

#ifndef KATAGAMI_ALIGNVIEW_H
#define KATAGAMI_ALIGNVIEW_H

#include "parser.h"
#include "thememanager.h"

#include <QColor>
#include <QFont>
#include <QList>
#include <QStringList>
#include <QStyledItemDelegate>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

struct AlignCounts {
    int sourceCount = 0;
    int translationCount = 0;
    int totalRows = 0;
    int okCount = 0;
    int issueCount = 0;
    int emptyMismatchCount = 0;
    int missingMarkerCount = 0;
    int lineDiffCount = 0;
};

enum class AlignFilterMode {
    All = 0,
    Issues = 1,
    EmptyMismatch = 2,
    MissingMarkers = 3,
    LineDiff = 4,
    Ok = 5
};

class WrapTextEditDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    explicit WrapTextEditDelegate(bool editable, QObject *parent = nullptr);

    void setThemeColors(const ThemeColors &colors);

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor,
                      QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    bool editable_ = false;
    ThemeColors colors_;
};

class RowActionDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    explicit RowActionDelegate(QObject *parent = nullptr);

    void setThemeColors(const ThemeColors &colors);
    void clearHover();

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    bool editorEvent(QEvent *event,
                     QAbstractItemModel *model,
                     const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

signals:
    void insertBlankRequested(int row);
    void deleteLineRequested(int row);

private:
    static void computeRects(const QRect &cellRect, QRect &plusRect, QRect &minusRect);

    ThemeColors colors_;
    int hoverRow_ = -1;
    int hoverButton_ = 0;
};

class AlignViewWidget : public QWidget {
    Q_OBJECT

public:
    explicit AlignViewWidget(QWidget *parent = nullptr);

    enum Column {
        ColLineNum = 0,
        ColSource = 1,
        ColTranslation = 2,
        ColStatus = 3,
        ColActions = 4,
        ColCount = 5
    };

    void loadData(const QStringList &sourceLines,
                  const QStringList &translationLines,
                  const QList<Katagami::LineTemplate> &templates);
    void clearAll();

    void setFilterMode(AlignFilterMode mode);
    AlignFilterMode filterMode() const { return filterMode_; }

    QStringList translationLines() const { return translationLines_; }
    void applyTheme(const ThemeColors &colors);
    void setEditorFont(const QFont &font);
    void focusRow(int oneBasedLine);

    QByteArray saveHeaderState() const;
    void restoreHeaderState(const QByteArray &state);
    void resetColumns();

    AlignCounts currentCounts() const;

    static AlignCounts computeCounts(const QStringList &sourceLines,
                                     const QStringList &translationLines,
                                     const QList<Katagami::LineTemplate> &templates);

signals:
    void translationModified(const QString &joinedTranslation);
    void jumpToEditorLineRequested(int oneBasedLine);
    void currentLineChanged(int oneBasedLine);
    void countsUpdated(const AlignCounts &counts);

private slots:
    void onFilterComboChanged(int index);
    void onSearchTextChanged(const QString &text);
    void onCellChanged(int row, int column);
    void onCurrentCellChanged(int currentRow, int currentColumn, int prevRow, int prevColumn);
    void onInsertBlankAction();
    void onDeleteLineAction();
    void onCopySourceAction();
    void insertBlankAt(int row);
    void deleteLineAt(int row);
    void copySourceToTranslationAt(int row);
    void undoLastChange();
    void prevIssue();
    void nextIssue();
    void showContextMenu(const QPoint &pos);
    void showHeaderContextMenu(const QPoint &pos);

private:
    struct RowAnalysis {
        bool hasIssue = false;
        bool emptyMismatch = false;
        bool missingMarkers = false;
        bool lineCountError = false;
        QString statusText;
    };

    static RowAnalysis analyzePair(int row,
                                   const QStringList &sourceLines,
                                   const QStringList &translationLines,
                                   const QList<Katagami::LineTemplate> &templates);
    void rebuildTable(int selectRow = -1);
    void refreshRowDisplay(int row);
    void refreshFilterComboLabels(const AlignCounts &counts);
    void applyFilter();
    void emitCounts();
    void pushUndoSnapshot();
    void emitTranslationChanged();
    void stepIssue(int direction);
    int selectedRow() const;

    QStringList sourceLines_;
    QStringList translationLines_;
    QList<Katagami::LineTemplate> templates_;
    QList<QStringList> undoStack_;
    QList<RowAnalysis> rowStates_;

    AlignFilterMode filterMode_ = AlignFilterMode::All;
    QString filterText_;
    ThemeColors colors_;
    QFont editorFont_;
    bool populating_ = false;

    QWidget *toolbar_ = nullptr;
    QComboBox *cmbFilter_ = nullptr;
    QLineEdit *editSearch_ = nullptr;
    QPushButton *btnPrevIssue_ = nullptr;
    QPushButton *btnNextIssue_ = nullptr;
    QPushButton *btnInsertBlank_ = nullptr;
    QPushButton *btnDeleteLine_ = nullptr;
    QPushButton *btnCopySource_ = nullptr;
    QPushButton *btnUndo_ = nullptr;
    QLabel *lblVisibleCount_ = nullptr;

    QTableWidget *table_ = nullptr;
    WrapTextEditDelegate *sourceDelegate_ = nullptr;
    WrapTextEditDelegate *translationDelegate_ = nullptr;
    RowActionDelegate *actionDelegate_ = nullptr;
    QLabel *lblEmptyHint_ = nullptr;
};

#endif // KATAGAMI_ALIGNVIEW_H

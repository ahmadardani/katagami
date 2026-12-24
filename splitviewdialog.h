#ifndef KATAGAMI_SPLITVIEWDIALOG_H
#define KATAGAMI_SPLITVIEWDIALOG_H

#include "thememanager.h"

#include <QDialog>
#include <QFont>
#include <QString>

class EditorBox;
class QCloseEvent;
class QLabel;
class QPushButton;
class QSplitter;

class SplitViewDialog : public QDialog {
    Q_OBJECT

public:
    explicit SplitViewDialog(const QString &settingsKeyPrefix = QStringLiteral("splitView"),
                             QWidget *parent = nullptr);

    void syncFromMain(const QString &extractedText, const QString &translationText);
    void applyTheme(const ThemeColors &theme);
    void applyEditorPreferences(const QFont &font,
                                bool wordWrap,
                                bool alwaysShowSearchBar,
                                bool syncLinesEnabled);
    void setActiveSyncLine(int oneBasedLine);
    void clearActiveSyncLines();

signals:
    void sourceTextChanged(const QString &text);
    void translationTextChanged(const QString &text);
    void cursorLineChanged(int oneBasedLine);
    void openAlignRequested();
    void fontZoomDeltaRequested(int deltaPt);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onEditorCursorChanged(EditorBox *origin, int oneBasedLine);
    void updateFooterCounts();

private:
    void syncPeerToLine(EditorBox *origin, int oneBasedLine);
    void loadLayoutState();
    void saveLayoutState();

    QString settingsKeyPrefix_;
    bool syncLinesEnabled_ = true;
    bool isSyncingLines_ = false;

    QSplitter *splitter_ = nullptr;
    EditorBox *txtSource_ = nullptr;
    EditorBox *txtTranslation_ = nullptr;

    QLabel *lblCounts_ = nullptr;
    QPushButton *btnAlign_ = nullptr;
};

#endif // KATAGAMI_SPLITVIEWDIALOG_H

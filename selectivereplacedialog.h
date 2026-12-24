#ifndef KATAGAMI_SELECTIVEREPLACEDIALOG_H
#define KATAGAMI_SELECTIVEREPLACEDIALOG_H

#include "thememanager.h"

#include <QDialog>
#include <QFont>
#include <QList>

class EditorBox;
class QCheckBox;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QSplitter;

class SelectiveReplaceDialog : public QDialog {
    Q_OBJECT

public:
    explicit SelectiveReplaceDialog(QWidget *parent = nullptr);

    void applyTheme(const ThemeColors &theme);
    void applyEditorPreferences(const QFont &font, bool wordWrap, bool alwaysShowSearchBar);
    void reloadPreferences();

signals:
    void fontZoomDeltaRequested(int deltaPt);
    void preferencesChanged();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void runReplace();
    void clearAll();
    void onHighlightToggled(bool checked);
    void onSyncToggled(bool checked);

private:
    void loadLayoutState();
    void saveLayoutState();
    void loadPreferences();
    void savePreferences(bool notify = true);
    void applyHighlights();
    void syncGroupToLine(EditorBox *sourceBox, int oneBasedLine);

    QLineEdit *editMarker_ = nullptr;
    QCheckBox *chkMatchCase_ = nullptr;
    QCheckBox *chkHighlightReplaced_ = nullptr;
    QCheckBox *chkSyncLines_ = nullptr;
    QPushButton *btnReplace_ = nullptr;
    QPushButton *btnClearAll_ = nullptr;

    QSplitter *rowsSplitter_ = nullptr;
    QSplitter *topRowSplitter_ = nullptr;
    EditorBox *txtBase_ = nullptr;
    EditorBox *txtReference_ = nullptr;
    EditorBox *txtResult_ = nullptr;

    QLabel *lblStatus_ = nullptr;

    QList<int> replacedLines_;
    QList<int> missingRefLines_;
    bool loadingSettings_ = false;
    bool syncing_ = false;
};

#endif // KATAGAMI_SELECTIVEREPLACEDIALOG_H

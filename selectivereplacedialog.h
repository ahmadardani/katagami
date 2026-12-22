#ifndef KATAGAMI_SELECTIVEREPLACEDIALOG_H
#define KATAGAMI_SELECTIVEREPLACEDIALOG_H

#include "thememanager.h"

#include <QDialog>
#include <QFont>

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

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void runReplace();
    void clearAll();

private:
    void loadLayoutState();
    void saveLayoutState();

    QLineEdit *editMarker_ = nullptr;
    QCheckBox *chkMatchCase_ = nullptr;
    QPushButton *btnReplace_ = nullptr;
    QPushButton *btnClearAll_ = nullptr;

    QSplitter *rowsSplitter_ = nullptr;
    QSplitter *topRowSplitter_ = nullptr;
    EditorBox *txtBase_ = nullptr;
    EditorBox *txtReference_ = nullptr;
    EditorBox *txtResult_ = nullptr;

    QLabel *lblStatus_ = nullptr;
};

#endif // KATAGAMI_SELECTIVEREPLACEDIALOG_H

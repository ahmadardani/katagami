#ifndef KATAGAMI_ALIGNDIALOG_H
#define KATAGAMI_ALIGNDIALOG_H

#include "alignview.h"

#include <QDialog>
#include <QString>

class QCloseEvent;

class AlignDialog : public QDialog {
    Q_OBJECT

public:
    explicit AlignDialog(const QString &settingsKeyPrefix = QStringLiteral("align"),
                         QWidget *parent = nullptr);

    AlignViewWidget *view() const { return view_; }

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    QString settingsKeyPrefix_;
    AlignViewWidget *view_ = nullptr;
};

#endif // KATAGAMI_ALIGNDIALOG_H

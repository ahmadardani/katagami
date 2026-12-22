#ifndef KATAGAMI_ALIGNDIALOG_H
#define KATAGAMI_ALIGNDIALOG_H

#include "alignview.h"

#include <QDialog>

class QCloseEvent;

class AlignDialog : public QDialog {
    Q_OBJECT

public:
    explicit AlignDialog(QWidget *parent = nullptr);

    AlignViewWidget *view() const { return view_; }

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    AlignViewWidget *view_ = nullptr;
};

#endif // KATAGAMI_ALIGNDIALOG_H

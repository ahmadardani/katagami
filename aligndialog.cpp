#include "aligndialog.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

AlignDialog::AlignDialog(QWidget *parent)
    : QDialog(parent, Qt::Window)
{
    setWindowTitle(tr("Align View"));
    resize(980, 600);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    view_ = new AlignViewWidget(this);
    mainLayout->addWidget(view_, 1);

    auto *footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("alignToolbar"));
    footer->setAttribute(Qt::WA_StyledBackground, true);
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(8, 5, 8, 5);

    auto *lblHint = new QLabel(
        tr("Double-click a Translation cell to edit (Enter saves). Right-click header to toggle columns."),
        footer);
    lblHint->setObjectName(QStringLiteral("panelHeaderMeta"));

    auto *btnClose = new QPushButton(tr("Close"), footer);
    btnClose->setCursor(Qt::PointingHandCursor);
    connect(btnClose, &QPushButton::clicked, this, &QWidget::close);

    footerLayout->addWidget(lblHint, 1);
    footerLayout->addWidget(btnClose);
    mainLayout->addWidget(footer);

    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    if (store.contains(QStringLiteral("alignDialogGeometry")))
        restoreGeometry(store.value(QStringLiteral("alignDialogGeometry")).toByteArray());
    if (store.contains(QStringLiteral("alignHeader")))
        view_->restoreHeaderState(store.value(QStringLiteral("alignHeader")).toByteArray());
    store.endGroup();
}

void AlignDialog::closeEvent(QCloseEvent *event)
{
    QSettings store;
    store.beginGroup(QStringLiteral("Layout"));
    store.setValue(QStringLiteral("alignDialogGeometry"), saveGeometry());
    store.setValue(QStringLiteral("alignHeader"), view_->saveHeaderState());
    store.endGroup();
    QDialog::closeEvent(event);
}

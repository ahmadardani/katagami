#include "thememanager.h"

#include <QApplication>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

namespace ThemeManager {
namespace {

QString g_nativeStyleName;
bool g_initialSystemDark = false;
bool g_defaultsCaptured = false;

bool styleExists(const QString &name)
{
    for (const QString &key : QStyleFactory::keys()) {
        if (key.compare(name, Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

QString preferredLightStyle()
{
    if (styleExists(QStringLiteral("windowsvista")))
        return QStringLiteral("windowsvista");
    if (!g_nativeStyleName.isEmpty() && styleExists(g_nativeStyleName))
        return g_nativeStyleName;
    return QStringLiteral("Fusion");
}

void setAppStyleIfNeeded(const QString &targetStyle)
{
    if (qApp->style() &&
        qApp->style()->objectName().compare(targetStyle, Qt::CaseInsensitive) == 0) {
        return;
    }
    if (QStyle *style = QStyleFactory::create(targetStyle))
        qApp->setStyle(style);
}

QPalette buildLightPalette()
{
    QPalette pal;
    const QColor window(QStringLiteral("#f0f0f0"));
    const QColor windowText(QStringLiteral("#1f1f1f"));
    const QColor base(QStringLiteral("#ffffff"));
    const QColor altBase(QStringLiteral("#f5f7fa"));
    const QColor button(QStringLiteral("#f0f0f0"));
    const QColor disabledText(QStringLiteral("#8c8c8c"));

    pal.setColor(QPalette::Window, window);
    pal.setColor(QPalette::WindowText, windowText);
    pal.setColor(QPalette::Base, base);
    pal.setColor(QPalette::AlternateBase, altBase);
    pal.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#ffffff")));
    pal.setColor(QPalette::ToolTipText, windowText);
    pal.setColor(QPalette::Text, windowText);
    pal.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#767676")));
    pal.setColor(QPalette::Button, button);
    pal.setColor(QPalette::ButtonText, windowText);
    pal.setColor(QPalette::BrightText, QColor(QStringLiteral("#ffffff")));
    pal.setColor(QPalette::Link, QColor(QStringLiteral("#0066cc")));
    pal.setColor(QPalette::Light, QColor(QStringLiteral("#ffffff")));
    pal.setColor(QPalette::Midlight, QColor(QStringLiteral("#e8e8e8")));
    pal.setColor(QPalette::Mid, QColor(QStringLiteral("#c8c8c8")));
    pal.setColor(QPalette::Dark, QColor(QStringLiteral("#a0a0a0")));
    pal.setColor(QPalette::Shadow, QColor(QStringLiteral("#696969")));
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#0078d7")));
    pal.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));

    pal.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    pal.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return pal;
}

QPalette buildDarkPalette()
{
    QPalette pal;
    const QColor window(QStringLiteral("#1f1f21"));
    const QColor windowText(QStringLiteral("#e0e0e0"));
    const QColor base(QStringLiteral("#1e1e20"));
    const QColor altBase(QStringLiteral("#26262a"));
    const QColor button(QStringLiteral("#2e2e31"));
    const QColor disabledText(QStringLiteral("#767676"));

    pal.setColor(QPalette::Window, window);
    pal.setColor(QPalette::WindowText, windowText);
    pal.setColor(QPalette::Base, base);
    pal.setColor(QPalette::AlternateBase, altBase);
    pal.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#2f2f32")));
    pal.setColor(QPalette::ToolTipText, windowText);
    pal.setColor(QPalette::Text, windowText);
    pal.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#8a8a8a")));
    pal.setColor(QPalette::Button, button);
    pal.setColor(QPalette::ButtonText, windowText);
    pal.setColor(QPalette::BrightText, QColor(QStringLiteral("#ffffff")));
    pal.setColor(QPalette::Link, QColor(QStringLiteral("#64b5f6")));
    pal.setColor(QPalette::Light, QColor(QStringLiteral("#3f3f42")));
    pal.setColor(QPalette::Midlight, QColor(QStringLiteral("#353538")));
    pal.setColor(QPalette::Mid, QColor(QStringLiteral("#2a2a2d")));
    pal.setColor(QPalette::Dark, QColor(QStringLiteral("#171718")));
    pal.setColor(QPalette::Shadow, QColor(QStringLiteral("#0d0d0e")));
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#2b5b84")));
    pal.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));

    pal.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    pal.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return pal;
}

ThemeColors buildColors(bool darkMode)
{
    ThemeColors c;
    c.darkMode = darkMode;
    if (darkMode) {
        c.editorBg = QColor(QStringLiteral("#1e1e20"));
        c.editorText = QColor(QStringLiteral("#e2e2e2"));
        c.gutterBg = QColor(QStringLiteral("#252528"));
        c.gutterText = QColor(QStringLiteral("#8c8c90"));
        c.gutterBorder = QColor(QStringLiteral("#38383c"));
        c.searchHighlight = QColor(QStringLiteral("#5c521b"));
        c.searchCurrent = QColor(QStringLiteral("#9a6312"));
        c.warningLine = QColor(QStringLiteral("#4f2326"));
        c.replacedLine = QColor(42, 74, 52);
        c.activeSyncLine = QColor(100, 181, 246, 48);

        c.tableBg = QColor(QStringLiteral("#1e1e20"));
        c.tableAltBg = QColor(QStringLiteral("#242428"));
        c.tableText = QColor(QStringLiteral("#e2e2e2"));
        c.tableMutedText = QColor(QStringLiteral("#808086"));
        c.warnBg = QColor(QStringLiteral("#3c3318"));
        c.warnText = QColor(QStringLiteral("#ffd54f"));
        c.errorBg = QColor(QStringLiteral("#422024"));
        c.errorText = QColor(QStringLiteral("#ef9a9a"));
        c.okText = QColor(QStringLiteral("#81c784"));
        c.plusBg = QColor(QStringLiteral("#233b29"));
        c.plusBorder = QColor(QStringLiteral("#4c8258"));
        c.plusHover = QColor(QStringLiteral("#2e5037"));
        c.plusText = QColor(QStringLiteral("#a5d6a7"));
        c.minusBg = QColor(QStringLiteral("#452225"));
        c.minusBorder = QColor(QStringLiteral("#8f4b51"));
        c.minusHover = QColor(QStringLiteral("#5d2d31"));
        c.minusText = QColor(QStringLiteral("#ef9a9a"));
        c.iconColor = QColor(QStringLiteral("#d4d4d8"));
        c.accentColor = QColor(QStringLiteral("#64b5f6"));
    } else {
        c.editorBg = QColor(QStringLiteral("#ffffff"));
        c.editorText = QColor(QStringLiteral("#1f1f1f"));
        c.gutterBg = QColor(QStringLiteral("#f0f0f0"));
        c.gutterText = QColor(QStringLiteral("#666666"));
        c.gutterBorder = QColor(QStringLiteral("#d4d4d4"));
        c.searchHighlight = QColor(QStringLiteral("#fff59d"));
        c.searchCurrent = QColor(QStringLiteral("#ffb74d"));
        c.warningLine = QColor(QStringLiteral("#ffcdd2"));
        c.replacedLine = QColor(214, 240, 222);
        c.activeSyncLine = QColor(25, 118, 210, 32);

        c.tableBg = QColor(QStringLiteral("#ffffff"));
        c.tableAltBg = QColor(QStringLiteral("#f5f7fa"));
        c.tableText = QColor(QStringLiteral("#1e1e1e"));
        c.tableMutedText = QColor(QStringLiteral("#8a9099"));
        c.warnBg = QColor(QStringLiteral("#fff8e1"));
        c.warnText = QColor(QStringLiteral("#8a5300"));
        c.errorBg = QColor(QStringLiteral("#ffebee"));
        c.errorText = QColor(QStringLiteral("#b71c1c"));
        c.okText = QColor(QStringLiteral("#2e7d32"));
        c.plusBg = QColor(QStringLiteral("#e8f5e9"));
        c.plusBorder = QColor(QStringLiteral("#81c784"));
        c.plusHover = QColor(QStringLiteral("#c8e6c9"));
        c.plusText = QColor(QStringLiteral("#1b5e20"));
        c.minusBg = QColor(QStringLiteral("#ffebee"));
        c.minusBorder = QColor(QStringLiteral("#e57373"));
        c.minusHover = QColor(QStringLiteral("#ffcdd2"));
        c.minusText = QColor(QStringLiteral("#b71c1c"));
        c.iconColor = QColor(QStringLiteral("#3a3f45"));
        c.accentColor = QColor(QStringLiteral("#1976d2"));
    }
    return c;
}

// Keep light QSS minimal so native Windows Vista (and OS styles on Linux)
// retain native button, menu, input, and scrollbar rendering.
QString buildNativeLightStructuralQss()
{
    return QStringLiteral(
        "QWidget#panelHeader { background-color: #f0f0f0; border-top: 1px solid #d8d8d8; border-bottom: 1px solid #c8c8c8; }"
        "QLabel#panelHeaderTitle { font-weight: 600; font-size: 11px; color: #222222; background: transparent; }"
        "QLabel#panelHeaderMeta { font-size: 11px; color: #606060; background: transparent; }"
        "QLabel#emptyHintLabel { font-size: 12px; color: #666c75; background-color: #fafafa; padding: 24px; }"
        "QWidget#searchBar { background-color: #f7f7f7; border-bottom: 1px solid #d0d0d0; }"
        "QWidget#alignToolbar { background-color: #f0f0f0; border-bottom: 1px solid #c8c8c8; }"
        "QWidget#selectiveReplaceBar { background-color: #f0f0f0; border-bottom: 1px solid #c8c8c8; }"
        "QWidget#selectiveReplaceFooter { background-color: #f0f0f0; border-top: 1px solid #c8c8c8; }"
        "QWidget#splitViewFooter { background-color: #f0f0f0; border-top: 1px solid #c8c8c8; }"
        "QWidget#warningBarWidget { background-color: #fff3cd; border-bottom: 1px solid #e6c86e; }"
        "QWidget#warningBarWidget QLabel { color: #5c4300; background: transparent; }"
        "QLabel#statusSegmentClickable { padding: 0 6px; border-left: 1px solid #c8c8c8; }"
        "QWidget#menuCornerWidget { background: transparent; }"
    );
}

QString buildFusionDarkQss()
{
    return QStringLiteral(
        "QWidget#panelHeader { background-color: #2b2b2e; border-top: 1px solid #3c3c40; border-bottom: 1px solid #3c3c40; }"
        "QLabel#panelHeaderTitle { font-weight: 600; font-size: 11px; color: #dcdcdc; background: transparent; }"
        "QLabel#panelHeaderMeta { font-size: 11px; color: #9c9ca2; background: transparent; }"
        "QLabel#emptyHintLabel { font-size: 12px; color: #909096; background-color: #1e1e20; padding: 24px; }"
        "QWidget#searchBar { background-color: #252528; border-bottom: 1px solid #38383c; }"
        "QWidget#alignToolbar { background-color: #262629; border-bottom: 1px solid #3c3c40; }"
        "QWidget#selectiveReplaceBar { background-color: #262629; border-bottom: 1px solid #3c3c40; }"
        "QWidget#selectiveReplaceFooter { background-color: #262629; border-top: 1px solid #3c3c40; }"
        "QWidget#splitViewFooter { background-color: #262629; border-top: 1px solid #3c3c40; }"
        "QWidget#warningBarWidget { background-color: #3c3214; border-bottom: 1px solid #6b561a; }"
        "QWidget#warningBarWidget QLabel { color: #ffe082; background: transparent; }"
        "QLabel#statusSegmentClickable { padding: 0 6px; border-left: 1px solid #3e3e42; }"
        "QWidget#menuCornerWidget { background: transparent; }"

        "QMainWindow, QDialog { background-color: #1f1f21; color: #e0e0e0; }"
        "QMenuBar { background-color: #252528; color: #e0e0e0; border-bottom: 1px solid #3c3c40; }"
        "QMenuBar::item { background: transparent; padding: 3px 8px; }"
        "QMenuBar::item:selected { background-color: #36363a; }"
        "QMenu { background-color: #252528; color: #e0e0e0; border: 1px solid #45454a; padding: 2px; }"
        "QMenu::item { padding: 4px 22px 4px 10px; color: #e0e0e0; }"
        "QMenu::item:selected { background-color: #2b5b84; color: #ffffff; }"
        "QMenu::item:disabled { color: #757578; }"
        "QMenu::separator { height: 1px; background-color: #3c3c40; margin: 3px 6px; }"

        "QToolButton { background: transparent; color: #e0e0e0; border: 1px solid transparent; border-radius: 0px; padding: 2px; }"
        "QToolButton:hover { background-color: #3a3a3f; border-color: #525258; }"
        "QToolButton:checked { background-color: #244766; border-color: #569cd6; }"

        "QCheckBox, QLabel { color: #e0e0e0; background: transparent; }"
        "QCheckBox { spacing: 5px; }"
        "QGroupBox { color: #e0e0e0; border: 1px solid #424246; border-radius: 0px; margin-top: 9px; padding-top: 8px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; color: #dcdcdc; }"

        "QLineEdit, QComboBox, QSpinBox {"
        "  background-color: #2d2d30; color: #e0e0e0; border: 1px solid #48484e;"
        "  border-radius: 0px; padding: 2px 5px; selection-background-color: #2b5b84; selection-color: #ffffff;"
        "}"
        "QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border: 1px solid #569cd6; }"
        "QComboBox QAbstractItemView { background-color: #252528; color: #e0e0e0; selection-background-color: #2b5b84; selection-color: #ffffff; }"

        "QPushButton { background-color: #323236; color: #e0e0e0; border: 1px solid #4c4c52; border-radius: 0px; padding: 2px 8px; }"
        "QPushButton:hover { background-color: #3e3e43; border-color: #64646c; }"
        "QPushButton:pressed { background-color: #29292c; }"
        "QPushButton:disabled { background-color: #27272a; color: #68686d; border-color: #3a3a3e; }"
        "QPushButton#headerButton { padding: 1px 5px; font-size: 11px; }"
        "QPushButton#warningActionButton { background-color: #ffc107; color: #000000; border: 1px solid #c99700; padding: 1px 6px; font-size: 11px; border-radius: 0px; }"

        "QTableWidget { background-color: #1e1e20; color: #e2e2e2; gridline-color: #303034; border: none; }"
        "QTableWidget::item { padding: 2px 4px; }"
        "QTableWidget::item:selected { background-color: rgba(100, 181, 246, 52); color: #ffffff; }"
        "QHeaderView::section { background-color: #2b2b2e; color: #dcdcdc; padding: 3px 6px; border: none; border-right: 1px solid #3c3c40; border-bottom: 1px solid #3c3c40; font-weight: 600; font-size: 11px; }"

        "QTabWidget::pane { border: 1px solid #3c3c40; background-color: #1f1f21; }"
        "QTabBar::tab { background-color: #28282b; color: #b8b8be; padding: 5px 12px; border: 1px solid #3c3c40; border-bottom: none; margin-right: 1px; font-size: 11px; }"
        "QTabBar::tab:selected { background-color: #1f1f21; color: #ffffff; font-weight: 600; }"
        "QTabBar::tab:hover:!selected { background-color: #323236; }"

        "QScrollBar:vertical { background: #222225; width: 12px; margin: 0; border-left: 1px solid #333337; }"
        "QScrollBar::handle:vertical { background: #4a4a50; min-height: 22px; margin: 2px; border-radius: 0px; }"
        "QScrollBar::handle:vertical:hover { background: #64646c; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar:horizontal { background: #222225; height: 12px; margin: 0; border-top: 1px solid #333337; }"
        "QScrollBar::handle:horizontal { background: #4a4a50; min-width: 22px; margin: 2px; border-radius: 0px; }"
        "QScrollBar::handle:horizontal:hover { background: #64646c; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }"

        "QSplitter::handle { background-color: #38383c; }"
        "QStatusBar { background-color: #252528; color: #c0c0c6; border-top: 1px solid #3c3c40; font-size: 11px; }"
        "QStatusBar::item { border: none; }"
        "QToolTip { background-color: #2f2f32; color: #e0e0e0; border: 1px solid #55555a; padding: 3px; }"
    );
}

} // namespace

void captureSystemDefaults()
{
    if (g_defaultsCaptured)
        return;

    if (qApp->style())
        g_nativeStyleName = qApp->style()->objectName();

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    g_initialSystemDark = (qApp->styleHints()->colorScheme() == Qt::ColorScheme::Dark);
#else
    g_initialSystemDark = false;
#endif
    g_defaultsCaptured = true;
}

bool resolveIsDark(ThemeMode mode)
{
    if (mode == ThemeMode::Dark)
        return true;
    if (mode == ThemeMode::Light)
        return false;

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    return qApp->styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
    return g_initialSystemDark;
#endif
}

ThemeColors applyTheme(ThemeMode mode)
{
    if (!g_defaultsCaptured)
        captureSystemDefaults();

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (mode == ThemeMode::FollowSystem)
        qApp->styleHints()->unsetColorScheme();
    else
        qApp->styleHints()->setColorScheme(mode == ThemeMode::Dark ? Qt::ColorScheme::Dark
                                                                   : Qt::ColorScheme::Light);
#endif

    const bool darkMode = resolveIsDark(mode);
    ThemeColors colors = buildColors(darkMode);

    if (darkMode) {
        // Native Windows Vista chrome ignores dark palettes; Fusion renders Dark Mode cleanly.
        setAppStyleIfNeeded(QStringLiteral("Fusion"));
        qApp->setPalette(buildDarkPalette());
        qApp->setStyleSheet(buildFusionDarkQss());
    } else {
        setAppStyleIfNeeded(preferredLightStyle());
        // Override QCommonStyle's legacy #d4d0c8 standardPalette() with neutral light grays.
        qApp->setPalette(buildLightPalette());
        qApp->setStyleSheet(buildNativeLightStructuralQss());
    }

    return colors;
}

QIcon makeActionIcon(ActionIcon kind, const QColor &fg)
{
    if (kind == ActionIcon::None)
        return QIcon();

    QIcon icon;
    for (int scale : {1, 2}) {
        constexpr int logicalSize = 16;
        QPixmap pm(logicalSize * scale, logicalSize * scale);
        pm.setDevicePixelRatio(static_cast<qreal>(scale));
        pm.fill(Qt::transparent);

        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(Qt::NoBrush);

        switch (kind) {
        case ActionIcon::Search: {
            p.setPen(QPen(fg, 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawEllipse(QPointF(6.8, 6.8), 4.0, 4.0);
            p.drawLine(QPointF(9.9, 9.9), QPointF(13.6, 13.6));
            break;
        }
        case ActionIcon::Extract: {
            // Folded document outline with short text lines + exiting right arrow.
            p.setPen(QPen(fg, 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF pageBody[] = {
                QPointF(7.2, 2.4),
                QPointF(2.2, 2.4),
                QPointF(2.2, 13.6),
                QPointF(9.4, 13.6),
                QPointF(9.4, 10.6),
            };
            p.drawPolyline(pageBody, 5);
            p.drawLine(QPointF(7.2, 2.4), QPointF(9.4, 4.6));
            p.drawLine(QPointF(9.4, 4.6), QPointF(9.4, 5.6));

            p.setPen(QPen(fg, 1.15, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(4.0, 5.6), QPointF(6.5, 5.6));
            p.drawLine(QPointF(4.0, 10.6), QPointF(6.8, 10.6));

            p.setPen(QPen(fg, 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(7.6, 8.1), QPointF(13.8, 8.1));
            const QPointF arrowHead[] = {
                QPointF(11.5, 5.9),
                QPointF(13.8, 8.1),
                QPointF(11.5, 10.3),
            };
            p.drawPolyline(arrowHead, 3);
            break;
        }
        case ActionIcon::Merge: {
            // Two horizontal lines converging cleanly into one right arrow.
            p.setPen(QPen(fg, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF topBranch[] = {
                QPointF(2.2, 4.6),
                QPointF(5.8, 4.6),
                QPointF(8.8, 8.0),
            };
            const QPointF bottomBranch[] = {
                QPointF(2.2, 11.4),
                QPointF(5.8, 11.4),
                QPointF(8.8, 8.0),
            };
            p.drawPolyline(topBranch, 3);
            p.drawPolyline(bottomBranch, 3);
            p.drawLine(QPointF(8.8, 8.0), QPointF(13.6, 8.0));
            const QPointF arrowHead[] = {
                QPointF(10.9, 5.3),
                QPointF(13.6, 8.0),
                QPointF(10.9, 10.7),
            };
            p.drawPolyline(arrowHead, 3);
            break;
        }
        case ActionIcon::SplitView: {
            // Dual side-by-side editor panes separated by a center divider.
            p.setPen(QPen(fg, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(8.0, 2.0), QPointF(8.0, 14.0));

            p.setPen(QPen(fg, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawRoundedRect(QRectF(1.8, 3.0, 4.6, 10.0), 0.9, 0.9);
            p.drawRoundedRect(QRectF(9.6, 3.0, 4.6, 10.0), 0.9, 0.9);

            QColor lineColor = fg;
            lineColor.setAlpha(170);
            p.setPen(QPen(lineColor, 0.95, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const qreal ys[3] = {5.4, 8.0, 10.6};
            const qreal ws[3] = {2.2, 1.8, 2.2};
            for (int i = 0; i < 3; ++i) {
                p.drawLine(QPointF(3.0, ys[i]), QPointF(3.0 + ws[i], ys[i]));
                p.drawLine(QPointF(10.8, ys[i]), QPointF(10.8 + ws[i], ys[i]));
            }
            break;
        }
        case ActionIcon::DeleteAll: {
            // Classic monochrome trash bin with handle, lid, tapered body, and ribs.
            p.setPen(QPen(fg, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF handle[] = {
                QPointF(5.9, 4.0),
                QPointF(5.9, 2.4),
                QPointF(10.1, 2.4),
                QPointF(10.1, 4.0),
            };
            p.drawPolyline(handle, 4);

            p.setPen(QPen(fg, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(2.6, 4.2), QPointF(13.4, 4.2));

            p.setPen(QPen(fg, 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF body[] = {
                QPointF(3.9, 4.2),
                QPointF(4.6, 12.8),
                QPointF(5.4, 13.6),
                QPointF(10.6, 13.6),
                QPointF(11.4, 12.8),
                QPointF(12.1, 4.2),
            };
            p.drawPolyline(body, 6);

            QColor ribColor = fg;
            ribColor.setAlpha(185);
            p.setPen(QPen(ribColor, 1.05, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(6.5, 6.4), QPointF(6.7, 11.4));
            p.drawLine(QPointF(8.0, 6.4), QPointF(8.0, 11.4));
            p.drawLine(QPointF(9.5, 6.4), QPointF(9.3, 11.4));
            break;
        }
        case ActionIcon::None:
            break;
        }

        p.end();
        icon.addPixmap(pm);
    }

    return icon;
}

} // namespace ThemeManager

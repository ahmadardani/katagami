#ifndef KATAGAMI_THEMEMANAGER_H
#define KATAGAMI_THEMEMANAGER_H

#include <QColor>
#include <QIcon>
#include <QString>

enum class ThemeMode {
    FollowSystem = 0,
    Light = 1,
    Dark = 2
};

struct ThemeColors {
    bool darkMode = false;

    // Unified neutral background shared by all editor panels
    QColor editorBg;
    QColor editorText;
    QColor gutterBg;
    QColor gutterText;
    QColor gutterBorder;
    QColor searchHighlight;
    QColor searchCurrent;
    QColor warningLine;
    QColor replacedLine;
    QColor activeSyncLine;

    // Align table semantic colors
    QColor tableBg;
    QColor tableAltBg;
    QColor tableText;
    QColor tableMutedText;
    QColor warnBg;
    QColor warnText;
    QColor errorBg;
    QColor errorText;
    QColor okText;
    QColor plusBg;
    QColor plusBorder;
    QColor plusHover;
    QColor plusText;
    QColor minusBg;
    QColor minusBorder;
    QColor minusHover;
    QColor minusText;

    // Monochrome icon / accent colors
    QColor iconColor;
    QColor accentColor;
};

enum class ActionIcon {
    None,
    Search,
    Extract,
    Merge,
    SplitView,
    DeleteAll
};

namespace ThemeManager {

void captureSystemDefaults();
bool resolveIsDark(ThemeMode mode);
ThemeColors applyTheme(ThemeMode mode);
QIcon makeActionIcon(ActionIcon kind, const QColor &fg);

} // namespace ThemeManager

#endif // KATAGAMI_THEMEMANAGER_H

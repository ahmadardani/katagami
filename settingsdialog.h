#ifndef KATAGAMI_SETTINGSDIALOG_H
#define KATAGAMI_SETTINGSDIALOG_H

#include "thememanager.h"

#include <QDialog>
#include <QString>

class QCheckBox;
class QComboBox;
class QFontComboBox;
class QSpinBox;

struct AppSettings {
    // Filters & extraction options
    bool removeRubyText = true;
    bool keepInlineTags = true;
    bool stripRubyOutput = false;
    bool preserveIdeographicIndent = true;
    bool warnLineCountMismatch = true;

    // Panel workflow
    bool syncLinesEnabled = true;
    bool alwaysShowSearchBar = false;
    bool wordWrap = true;

    // Appearance
    ThemeMode themeMode = ThemeMode::Light;
    QString editorFontFamily;
    int editorFontSize = 10;

    static AppSettings defaults();
    static AppSettings load();
    void save() const;
};

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(const AppSettings &current, QWidget *parent = nullptr);

    AppSettings settings() const;

signals:
    void settingsApplied(const AppSettings &updated);

private slots:
    void restoreDefaults();
    void applyNow();

private:
    void applyToControls(const AppSettings &s);

    // Tab 1: Filters & Options
    QCheckBox *chkRemoveRuby_ = nullptr;
    QCheckBox *chkKeepInline_ = nullptr;
    QCheckBox *chkStripRubyOut_ = nullptr;
    QCheckBox *chkPreserveIdeographic_ = nullptr;
    QCheckBox *chkWarnLineMismatch_ = nullptr;
    QCheckBox *chkSyncLines_ = nullptr;
    QCheckBox *chkAlwaysShowSearch_ = nullptr;
    QCheckBox *chkWordWrap_ = nullptr;

    // Tab 2: Appearance
    QComboBox *cmbThemeMode_ = nullptr;
    QFontComboBox *cmbFontFamily_ = nullptr;
    QSpinBox *spinFontSize_ = nullptr;
};

#endif // KATAGAMI_SETTINGSDIALOG_H

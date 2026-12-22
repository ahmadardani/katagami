#include "settingsdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

AppSettings AppSettings::defaults()
{
    AppSettings s;
    const QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    s.editorFontFamily = fixedFont.family();
    s.editorFontSize = 10;
    s.themeMode = ThemeMode::Light;
    s.alwaysShowSearchBar = false;
    return s;
}

AppSettings AppSettings::load()
{
    const AppSettings def = defaults();
    AppSettings s;
    QSettings store;
    store.beginGroup(QStringLiteral("Preferences"));

    s.removeRubyText = store.value(QStringLiteral("defaultRemoveRubyText"), def.removeRubyText).toBool();
    s.keepInlineTags = store.value(QStringLiteral("defaultKeepInlineTags"), def.keepInlineTags).toBool();
    s.stripRubyOutput = store.value(QStringLiteral("defaultStripRubyOutput"), def.stripRubyOutput).toBool();
    s.preserveIdeographicIndent = store.value(QStringLiteral("preserveIdeographicIndent"), def.preserveIdeographicIndent).toBool();
    s.warnLineCountMismatch = store.value(QStringLiteral("warnLineCountMismatch"), def.warnLineCountMismatch).toBool();
    s.syncLinesEnabled = store.value(QStringLiteral("syncLinesEnabled"), def.syncLinesEnabled).toBool();
    s.alwaysShowSearchBar = store.value(QStringLiteral("alwaysShowSearchBar"), def.alwaysShowSearchBar).toBool();
    s.wordWrap = store.value(QStringLiteral("wordWrap"), def.wordWrap).toBool();

    if (store.contains(QStringLiteral("themeMode"))) {
        const int modeInt = store.value(QStringLiteral("themeMode"), static_cast<int>(def.themeMode)).toInt();
        if (modeInt >= static_cast<int>(ThemeMode::FollowSystem) &&
            modeInt <= static_cast<int>(ThemeMode::Dark)) {
            s.themeMode = static_cast<ThemeMode>(modeInt);
        }
    }

    s.editorFontFamily = store.value(QStringLiteral("editorFontFamily"), def.editorFontFamily).toString();
    s.editorFontSize = store.value(QStringLiteral("editorFontSize"), def.editorFontSize).toInt();
    store.endGroup();
    return s;
}

void AppSettings::save() const
{
    QSettings store;
    store.beginGroup(QStringLiteral("Preferences"));
    store.setValue(QStringLiteral("defaultRemoveRubyText"), removeRubyText);
    store.setValue(QStringLiteral("defaultKeepInlineTags"), keepInlineTags);
    store.setValue(QStringLiteral("defaultStripRubyOutput"), stripRubyOutput);
    store.setValue(QStringLiteral("preserveIdeographicIndent"), preserveIdeographicIndent);
    store.setValue(QStringLiteral("warnLineCountMismatch"), warnLineCountMismatch);
    store.setValue(QStringLiteral("syncLinesEnabled"), syncLinesEnabled);
    store.setValue(QStringLiteral("alwaysShowSearchBar"), alwaysShowSearchBar);
    store.setValue(QStringLiteral("wordWrap"), wordWrap);
    store.setValue(QStringLiteral("themeMode"), static_cast<int>(themeMode));
    store.setValue(QStringLiteral("editorFontFamily"), editorFontFamily);
    store.setValue(QStringLiteral("editorFontSize"), editorFontSize);
    store.endGroup();
}

SettingsDialog::SettingsDialog(const AppSettings &current, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Settings"));
    setMinimumWidth(460);

    auto *mainLayout = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);

    // ---- Tab 1: Filters & Options ----
    auto *filtersTab = new QWidget(tabs);
    auto *filtersTabLayout = new QVBoxLayout(filtersTab);

    auto *parserGroup = new QGroupBox(tr("HTML Filters && Extraction"), filtersTab);
    auto *parserLayout = new QVBoxLayout(parserGroup);

    chkRemoveRuby_ = new QCheckBox(
        tr("Strip ruby annotations (<rt>/<rp>) during extract"), parserGroup);
    chkRemoveRuby_->setToolTip(
        tr("Skips reading guides (such as furigana) while keeping the base text."));

    chkKeepInline_ = new QCheckBox(
        tr("Keep inline tags as [1]\u2026[/1] placeholders"), parserGroup);
    chkKeepInline_->setToolTip(
        tr("Replaces inline tags (span, em, class, etc.) with numbered markers restored on merge."));

    chkStripRubyOut_ = new QCheckBox(
        tr("Strip <ruby> tags in final HTML output"), parserGroup);
    chkStripRubyOut_->setToolTip(
        tr("Removes any remaining <ruby>, <rt>, and <rp> markup from merged HTML."));

    chkPreserveIdeographic_ = new QCheckBox(
        tr("Preserve leading ideographic space (U+3000)"), parserGroup);
    chkPreserveIdeographic_->setToolTip(
        tr("Hides fullwidth paragraph indentation from extracted text and restores it on merge."));

    chkWarnLineMismatch_ = new QCheckBox(
        tr("Warn when extracted and translation line counts differ"), parserGroup);

    parserLayout->addWidget(chkRemoveRuby_);
    parserLayout->addWidget(chkKeepInline_);
    parserLayout->addWidget(chkStripRubyOut_);
    parserLayout->addWidget(chkPreserveIdeographic_);
    parserLayout->addWidget(chkWarnLineMismatch_);

    auto *workflowGroup = new QGroupBox(tr("Panels && Workflow"), filtersTab);
    auto *wfLayout = new QVBoxLayout(workflowGroup);

    chkSyncLines_ = new QCheckBox(
        tr("Synchronize active line across all 4 panels (Ctrl+L)"), workflowGroup);

    chkAlwaysShowSearch_ = new QCheckBox(
        tr("Always show Find bar inside each panel"), workflowGroup);
    chkAlwaysShowSearch_->setToolTip(
        tr("When unchecked, panels stay clean and the search icon or Ctrl+F opens the Find bar."));

    chkWordWrap_ = new QCheckBox(tr("Enable word wrap"), workflowGroup);

    wfLayout->addWidget(chkSyncLines_);
    wfLayout->addWidget(chkAlwaysShowSearch_);
    wfLayout->addWidget(chkWordWrap_);

    filtersTabLayout->addWidget(parserGroup);
    filtersTabLayout->addWidget(workflowGroup);
    filtersTabLayout->addStretch();

    // ---- Tab 2: Appearance ----
    auto *appearanceTab = new QWidget(tabs);
    auto *appLayout = new QVBoxLayout(appearanceTab);

    auto *themeGroup = new QGroupBox(tr("Color Scheme"), appearanceTab);
    auto *themeForm = new QFormLayout(themeGroup);

    cmbThemeMode_ = new QComboBox(themeGroup);
    cmbThemeMode_->addItem(tr("Follow System"), static_cast<int>(ThemeMode::FollowSystem));
    cmbThemeMode_->addItem(tr("Light"), static_cast<int>(ThemeMode::Light));
    cmbThemeMode_->addItem(tr("Dark"), static_cast<int>(ThemeMode::Dark));

    auto *lblThemeNote = new QLabel(
        tr("Light uses the native OS style (Windows Vista on Windows). Dark switches to Fusion."),
        themeGroup);
    lblThemeNote->setWordWrap(true);
    lblThemeNote->setObjectName(QStringLiteral("panelHeaderMeta"));

    themeForm->addRow(tr("Color scheme:"), cmbThemeMode_);
    themeForm->addRow(QString(), lblThemeNote);

    auto *editorGroup = new QGroupBox(tr("Editor Font"), appearanceTab);
    auto *editorForm = new QFormLayout(editorGroup);

    cmbFontFamily_ = new QFontComboBox(editorGroup);
    cmbFontFamily_->setFontFilters(QFontComboBox::MonospacedFonts);

    spinFontSize_ = new QSpinBox(editorGroup);
    spinFontSize_->setRange(8, 24);
    spinFontSize_->setSuffix(tr(" pt"));

    editorForm->addRow(tr("Font family:"), cmbFontFamily_);
    editorForm->addRow(tr("Font size:"), spinFontSize_);

    appLayout->addWidget(themeGroup);
    appLayout->addWidget(editorGroup);
    appLayout->addStretch();

    tabs->addTab(filtersTab, tr("Filters && Options"));
    tabs->addTab(appearanceTab, tr("Appearance"));

    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel |
            QDialogButtonBox::Apply | QDialogButtonBox::RestoreDefaults,
        this);

    mainLayout->addWidget(tabs);
    mainLayout->addWidget(buttonBox);

    applyToControls(current);

    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &SettingsDialog::applyNow);
    connect(buttonBox->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
            this, &SettingsDialog::restoreDefaults);
}

void SettingsDialog::applyToControls(const AppSettings &s)
{
    chkRemoveRuby_->setChecked(s.removeRubyText);
    chkKeepInline_->setChecked(s.keepInlineTags);
    chkStripRubyOut_->setChecked(s.stripRubyOutput);
    chkPreserveIdeographic_->setChecked(s.preserveIdeographicIndent);
    chkWarnLineMismatch_->setChecked(s.warnLineCountMismatch);
    chkSyncLines_->setChecked(s.syncLinesEnabled);
    chkAlwaysShowSearch_->setChecked(s.alwaysShowSearchBar);
    chkWordWrap_->setChecked(s.wordWrap);

    const int modeIdx = cmbThemeMode_->findData(static_cast<int>(s.themeMode));
    if (modeIdx >= 0)
        cmbThemeMode_->setCurrentIndex(modeIdx);

    cmbFontFamily_->setCurrentFont(QFont(s.editorFontFamily));
    spinFontSize_->setValue(s.editorFontSize);
}

void SettingsDialog::restoreDefaults()
{
    applyToControls(AppSettings::defaults());
}

void SettingsDialog::applyNow()
{
    emit settingsApplied(settings());
}

AppSettings SettingsDialog::settings() const
{
    AppSettings s;
    s.removeRubyText = chkRemoveRuby_->isChecked();
    s.keepInlineTags = chkKeepInline_->isChecked();
    s.stripRubyOutput = chkStripRubyOut_->isChecked();
    s.preserveIdeographicIndent = chkPreserveIdeographic_->isChecked();
    s.warnLineCountMismatch = chkWarnLineMismatch_->isChecked();
    s.syncLinesEnabled = chkSyncLines_->isChecked();
    s.alwaysShowSearchBar = chkAlwaysShowSearch_->isChecked();
    s.wordWrap = chkWordWrap_->isChecked();
    s.themeMode = static_cast<ThemeMode>(cmbThemeMode_->currentData().toInt());
    s.editorFontFamily = cmbFontFamily_->currentFont().family();
    s.editorFontSize = spinFontSize_->value();
    return s;
}

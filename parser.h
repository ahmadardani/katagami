#ifndef KATAGAMI_PARSER_H
#define KATAGAMI_PARSER_H

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

namespace Katagami {

struct ParseOptions {
    bool removeRubyText = true;
    bool keepInlineTags = true;
    bool preserveIdeographicIndent = true;
};

struct LineTemplate {
    bool blank = false;
    QString prefix;
    QString suffix;
    QString indent;
    // Preserves insertion order so missing placeholders are restored deterministically.
    QStringList tagOrder;
    QHash<QString, QString> tags;
    // Orphan placeholders preserved internally when keepInlineTags is disabled.
    QSet<QString> hidden;

    int visibleTagCount() const
    {
        return static_cast<int>(tags.size() - hidden.size());
    }
};

struct ParseResult {
    QString extractedText;
    LineTemplate tmpl;
};

struct MergeResult {
    QString htmlLine;
    QStringList missingPlaceholders;
};

// Splits one HTML source line into translatable text (with inline placeholders
// like [1]...[/1] or [2/]) and a reusable structural template.
ParseResult parseLine(const QString &line, const ParseOptions &options);

// Reinserts translated target text back into a previously extracted template.
// Pass nullptr for tmpl when translation has more lines than extracted source.
MergeResult mergeLine(const LineTemplate *tmpl,
                      const QString &translation,
                      bool removeRubyTags,
                      bool preserveIdeographicIndent = true);

// Extracts normalized inline placeholder markers (e.g. [1], [/1], [2/]) from text,
// preserving first-seen order without duplicates. Accepts fullwidth/lenticular brackets.
QStringList extractPlaceholders(const QString &text);

// Returns visible placeholders expected by the line template (or extracted directly
// from sourceText when tmpl is nullptr) that are missing from translation.
QStringList findMissingPlaceholders(const LineTemplate *tmpl,
                                    const QString &sourceText,
                                    const QString &translation);

} // namespace Katagami

#endif // KATAGAMI_PARSER_H

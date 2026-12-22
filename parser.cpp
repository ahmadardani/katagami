#include "parser.h"

#include <QList>
#include <QPair>
#include <QRegularExpression>

namespace Katagami {
namespace {

enum class TagKind {
    Open,
    Close,
    Void,
    Other
};

enum class TokenKind {
    Tag,
    Text
};

struct Token {
    TokenKind kind;
    QString value;
};

struct TagInfo {
    TagKind kind;
    QString name;
};

const QRegularExpression &tagRegex()
{
    static const QRegularExpression re(
        QStringLiteral(R"((<!--.*?-->|<[^>]+>))"),
        QRegularExpression::DotMatchesEverythingOption);
    return re;
}

const QRegularExpression &tagHeaderRegex()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^<\s*(/)?\s*([a-zA-Z][a-zA-Z0-9:-]*))"));
    return re;
}

// Accepts ASCII brackets as well as fullwidth (U+FF3B/U+FF3D) and
// black lenticular (U+3010/U+3011) variants that translators may emit.
const QRegularExpression &placeholderRegex()
{
    static const QRegularExpression re(
        QStringLiteral(R"([\[\x{FF3B}\x{3010}]\s*(/?)\s*(\d+)\s*(/?)\s*[\]\x{FF3D}\x{3011}])"));
    return re;
}

const QRegularExpression &rtStripRegex()
{
    static const QRegularExpression re(
        QStringLiteral(R"(<rt[^>]*>.*?</rt>)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

const QRegularExpression &rpStripRegex()
{
    static const QRegularExpression re(
        QStringLiteral(R"(<rp[^>]*>.*?</rp>)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

const QRegularExpression &rubyStripRegex()
{
    static const QRegularExpression re(
        QStringLiteral(R"(</?ruby[^>]*>)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

const QSet<QString> &voidTags()
{
    static const QSet<QString> tags{
        QStringLiteral("area"),  QStringLiteral("base"),   QStringLiteral("br"),
        QStringLiteral("col"),   QStringLiteral("embed"),  QStringLiteral("hr"),
        QStringLiteral("img"),   QStringLiteral("input"),  QStringLiteral("link"),
        QStringLiteral("meta"),  QStringLiteral("param"),  QStringLiteral("source"),
        QStringLiteral("track"), QStringLiteral("wbr")
    };
    return tags;
}

const QSet<QString> &rubyTags()
{
    static const QSet<QString> tags{
        QStringLiteral("ruby"), QStringLiteral("rb"),  QStringLiteral("rt"),
        QStringLiteral("rp"),   QStringLiteral("rtc")
    };
    return tags;
}

bool isAsciiWhitespace(QChar ch)
{
    return ch == QLatin1Char(' ')  || ch == QLatin1Char('\t') ||
           ch == QLatin1Char('\r') || ch == QLatin1Char('\n') ||
           ch == QLatin1Char('\f') || ch == QLatin1Char('\v');
}

// Ideographic space (U+3000) is intentionally excluded from blank detection
// so paragraph-indent lines are preserved as non-blank text markers.
bool isBlank(const QString &str)
{
    for (QChar ch : str) {
        if (!isAsciiWhitespace(ch))
            return false;
    }
    return true;
}

bool isBlankText(const Token &tok)
{
    return tok.kind == TokenKind::Text && isBlank(tok.value);
}

QPair<QString, QString> splitLeadingSpace(const QString &str, bool includeIdeographic)
{
    const QChar ideoSpace(0x3000);
    qsizetype pos = 0;
    const qsizetype len = str.size();
    while (pos < len) {
        const QChar ch = str.at(pos);
        if (isAsciiWhitespace(ch) || (includeIdeographic && ch == ideoSpace))
            ++pos;
        else
            break;
    }
    return {str.left(pos), str.mid(pos)};
}

QString trimTrailingWhitespace(const QString &str)
{
    qsizetype end = str.size();
    while (end > 0 && str.at(end - 1).isSpace())
        --end;
    return str.left(end);
}

TagInfo inspectTag(const QString &tag)
{
    if (tag.startsWith(QLatin1String("<!")) || tag.startsWith(QLatin1String("<?")))
        return {TagKind::Other, QString()};

    const QRegularExpressionMatch match = tagHeaderRegex().match(tag);
    if (!match.hasMatch())
        return {TagKind::Other, QString()};

    const QString name = match.captured(2).toLower();
    if (!match.captured(1).isEmpty())
        return {TagKind::Close, name};

    if (voidTags().contains(name) || trimTrailingWhitespace(tag).endsWith(QLatin1String("/>")))
        return {TagKind::Void, name};

    return {TagKind::Open, name};
}

QList<Token> tokenize(const QString &line)
{
    QList<Token> tokens;
    QRegularExpressionMatchIterator it = tagRegex().globalMatch(line);
    qsizetype lastPos = 0;

    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const qsizetype start = m.capturedStart();
        const qsizetype end = m.capturedEnd();

        if (start > lastPos)
            tokens.append({TokenKind::Text, line.mid(lastPos, start - lastPos)});
        if (end > start)
            tokens.append({TokenKind::Tag, m.captured(0)});
        lastPos = end;
    }

    if (lastPos < line.size())
        tokens.append({TokenKind::Text, line.mid(lastPos)});

    return tokens;
}

QHash<int, int> matchTagPairs(const QList<Token> &tokens)
{
    QHash<int, int> partner;
    QList<QPair<QString, int>> stack;

    for (int i = 0; i < tokens.size(); ++i) {
        if (tokens.at(i).kind != TokenKind::Tag)
            continue;

        const TagInfo info = inspectTag(tokens.at(i).value);
        if (info.kind == TagKind::Open) {
            stack.append({info.name, i});
        } else if (info.kind == TagKind::Close) {
            for (int k = static_cast<int>(stack.size()) - 1; k >= 0; --k) {
                if (stack.at(k).first == info.name) {
                    const int j = stack.at(k).second;
                    partner.insert(i, j);
                    partner.insert(j, i);
                    stack.resize(k);
                    break;
                }
            }
        }
    }

    return partner;
}

QSet<QString> collectPlaceholderSet(const QString &text)
{
    QSet<QString> found;
    QRegularExpressionMatchIterator it = placeholderRegex().globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        found.insert(QStringLiteral("[%1%2%3]")
                         .arg(m.captured(1), m.captured(2), m.captured(3)));
    }
    return found;
}

} // namespace

ParseResult parseLine(const QString &line, const ParseOptions &options)
{
    if (isBlank(line)) {
        LineTemplate blankTmpl;
        blankTmpl.blank = true;
        return {QString(), blankTmpl};
    }

    const QList<Token> tokens = tokenize(line);
    const int n = static_cast<int>(tokens.size());
    const QHash<int, int> partner = matchTagPairs(tokens);

    // Prefix: leading tags and whitespace-only text tokens.
    int p = 0;
    while (p < n && (tokens.at(p).kind == TokenKind::Tag || isBlankText(tokens.at(p))))
        ++p;

    // Suffix: trailing tags and whitespace-only text tokens.
    int s = n;
    while (s > p && (tokens.at(s - 1).kind == TokenKind::Tag || isBlankText(tokens.at(s - 1))))
        --s;

    // Keep tag pairs from being split across prefix/suffix and inner text.
    // Example: <p><span class="x">A</span>B</p> pulls <span> into inner text.
    bool changed = true;
    while (changed && p < s) {
        changed = false;
        for (int i = 0; i < p; ++i) {
            if (tokens.at(i).kind == TokenKind::Tag && partner.contains(i)) {
                const int pairIdx = partner.value(i);
                if (p <= pairIdx && pairIdx < s) {
                    p = i;
                    changed = true;
                    break;
                }
            }
        }
        for (int i = s; i < n; ++i) {
            if (tokens.at(i).kind == TokenKind::Tag && partner.contains(i)) {
                const int pairIdx = partner.value(i);
                if (p <= pairIdx && pairIdx < s) {
                    s = i + 1;
                    changed = true;
                    break;
                }
            }
        }
    }

    LineTemplate tmpl;
    for (int i = 0; i < p; ++i)
        tmpl.prefix += tokens.at(i).value;
    for (int i = s; i < n; ++i)
        tmpl.suffix += tokens.at(i).value;

    QHash<int, int> numOf;
    int counter = 0;
    QString out;
    QString skipTag;

    for (int i = p; i < s; ++i) {
        const Token &tok = tokens.at(i);
        if (tok.kind == TokenKind::Text) {
            if (skipTag.isEmpty())
                out += tok.value;
            continue;
        }

        const TagInfo info = inspectTag(tok.value);
        if (!skipTag.isEmpty()) {
            if (info.kind == TagKind::Close && info.name == skipTag)
                skipTag.clear();
            continue;
        }

        // Ruby annotations are not converted into placeholders because target
        // translations generally do not require source reading guides.
        if (rubyTags().contains(info.name)) {
            if (info.kind == TagKind::Open &&
                (info.name == QLatin1String("rp") ||
                 (info.name == QLatin1String("rt") && options.removeRubyText))) {
                skipTag = info.name;
            } else if (info.name == QLatin1String("rt") && info.kind == TagKind::Open) {
                out += QLatin1Char('(');
            } else if (info.name == QLatin1String("rt") && info.kind == TagKind::Close) {
                out += QLatin1Char(')');
            }
            continue;
        }

        QString placeholder;
        bool isOrphan = false;

        if (info.kind == TagKind::Open) {
            ++counter;
            numOf.insert(i, counter);
            placeholder = QStringLiteral("[%1]").arg(counter);
            const bool hasPartner = partner.contains(i);
            const int pairIdx = hasPartner ? partner.value(i) : -1;
            isOrphan = !hasPartner || !(p <= pairIdx && pairIdx < s);
        } else if (info.kind == TagKind::Close) {
            if (partner.contains(i) && numOf.contains(partner.value(i))) {
                placeholder = QStringLiteral("[/%1]").arg(numOf.value(partner.value(i)));
            } else {
                ++counter;
                placeholder = QStringLiteral("[/%1]").arg(counter);
                isOrphan = true;
            }
        } else {
            ++counter;
            placeholder = QStringLiteral("[%1/]").arg(counter);
        }

        if (options.keepInlineTags) {
            tmpl.tagOrder.append(placeholder);
            tmpl.tags.insert(placeholder, tok.value);
            out += placeholder;
        } else if (isOrphan) {
            // Preserve unmatched tags whose partners live on other lines so the
            // merged HTML remains balanced. Re-applied silently during merge.
            tmpl.tagOrder.append(placeholder);
            tmpl.tags.insert(placeholder, tok.value);
            tmpl.hidden.insert(placeholder);
        }
    }

    const auto leadSplit = splitLeadingSpace(out, options.preserveIdeographicIndent);
    tmpl.indent = leadSplit.first;

    return {leadSplit.second, tmpl};
}

MergeResult mergeLine(const LineTemplate *tmpl,
                      const QString &translation,
                      bool removeRubyTags,
                      bool preserveIdeographicIndent)
{
    if (!tmpl)
        return {translation, {}};

    if (tmpl->blank)
        return {QString(), {}};

    QString trans = translation;
    // Restore original leading indent without duplicating it if kept by translator.
    if (!tmpl->indent.isEmpty())
        trans = tmpl->indent + splitLeadingSpace(trans, preserveIdeographicIndent).second;

    QSet<QString> used;
    QString body;

    if (!tmpl->tags.isEmpty()) {
        QRegularExpressionMatchIterator it = placeholderRegex().globalMatch(trans);
        qsizetype lastPos = 0;

        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            const qsizetype start = m.capturedStart();
            const qsizetype end = m.capturedEnd();

            if (start > lastPos)
                body += trans.mid(lastPos, start - lastPos);

            const QString key = QStringLiteral("[%1%2%3]")
                                    .arg(m.captured(1), m.captured(2), m.captured(3));
            if (tmpl->tags.contains(key)) {
                used.insert(key);
                body += tmpl->tags.value(key);
            } else {
                body += m.captured(0);
            }
            lastPos = end;
        }

        if (lastPos < trans.size())
            body += trans.mid(lastPos);
    } else {
        body = trans;
    }

    // Reinsert any missing placeholders: openers at start, voids/closers at end.
    QStringList missing;
    QString openers;
    QString voids;
    QString closers;

    for (const QString &key : tmpl->tagOrder) {
        if (used.contains(key))
            continue;
        missing.append(key);
        const QString &rawTag = tmpl->tags.value(key);
        if (key.startsWith(QLatin1String("[/")))
            closers += rawTag;
        else if (key.endsWith(QLatin1String("/]")))
            voids += rawTag;
        else
            openers += rawTag;
    }

    if (!missing.isEmpty())
        body = openers + body + voids + closers;

    QString line = tmpl->prefix + body + tmpl->suffix;

    if (removeRubyTags && !line.isEmpty()) {
        line.remove(rtStripRegex());
        line.remove(rpStripRegex());
        line.remove(rubyStripRegex());
    }

    QStringList warnings;
    for (const QString &key : missing) {
        if (!tmpl->hidden.contains(key))
            warnings.append(key);
    }

    return {line, warnings};
}

QStringList extractPlaceholders(const QString &text)
{
    QStringList ordered;
    QSet<QString> seen;
    QRegularExpressionMatchIterator it = placeholderRegex().globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString key = QStringLiteral("[%1%2%3]")
                                .arg(m.captured(1), m.captured(2), m.captured(3));
        if (!seen.contains(key)) {
            seen.insert(key);
            ordered.append(key);
        }
    }
    return ordered;
}

QStringList findMissingPlaceholders(const LineTemplate *tmpl,
                                    const QString &sourceText,
                                    const QString &translation)
{
    QStringList expected;
    if (tmpl) {
        if (tmpl->blank)
            return {};
        for (const QString &key : tmpl->tagOrder) {
            if (!tmpl->hidden.contains(key))
                expected.append(key);
        }
    } else {
        expected = extractPlaceholders(sourceText);
    }

    if (expected.isEmpty())
        return {};

    const QSet<QString> used = collectPlaceholderSet(translation);
    QStringList missing;
    for (const QString &key : expected) {
        if (!used.contains(key))
            missing.append(key);
    }
    return missing;
}

} // namespace Katagami

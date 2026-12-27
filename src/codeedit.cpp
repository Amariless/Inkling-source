#include "codeedit.h"
#include "members.h"

#include <QHash>
#include <QScrollBar>
#include <QTextDocument>
#include <QTextLayout>
#include <algorithm>

namespace code {

using syntax::Kind;

namespace {

bool wordChar(QChar c) { return c.isLetterOrNumber() || c == u'_'; }

// The Kind of every character of a line.
QByteArray kinds(const QTextBlock &b)
{
    QByteArray out(b.length(), char(syntax::Plain));
    for (const syntax::Span &sp : syntax::spansOf(b)) {
        for (int i = qMax(0, sp.start), e = qMin(int(out.size()), sp.start + sp.length); i < e; ++i)
            out[i] = char(sp.kind);
    }
    return out;
}

int leading(QStringView line)
{
    int i = 0;
    while (i < line.size() && (line[i] == u' ' || line[i] == u'\t'))
        ++i;
    return i;
}

QString indentOf(const QString &line) { return line.left(leading(line)); }

int columns(QStringView indent, int tab)
{
    int n = 0;
    for (QChar c : indent)
        n = c == u'\t' ? (n / tab + 1) * tab : n + 1;
    return n;
}

// The line up to a column without its comments, and with its strings blanked:
// brackets in them open nothing.
QString codeText(const QTextBlock &b, int upTo = -1)
{
    QString t = b.text();
    const QByteArray k = kinds(b);
    for (int i = 0; i < t.size(); ++i) {
        if (k[i] == char(syntax::Comment))
            t[i] = u' ';
        else if (k[i] == char(syntax::String))
            t[i] = u'x';
    }
    if (upTo >= 0)
        t.truncate(upTo);
    while (!t.isEmpty() && t.back().isSpace())
        t.chop(1);
    return t;
}

Qt::CaseSensitivity caseOf(const syntax::Traits &t) { return t.noCase ? Qt::CaseInsensitive : Qt::CaseSensitive; }

// The first word of a line, hyphens included for languages like COBOL.
QString firstWord(const QString &line, const syntax::Traits &t)
{
    int i = leading(line), e = i;
    while (e < line.size() && (wordChar(line[e]) || (t.dashWords && line[e] == u'-')))
        ++e;
    return line.mid(i, e - i);
}

bool hasWord(const QString &line, const QString &word, Qt::CaseSensitivity cs)
{
    for (int i = -1; (i = int(line.indexOf(word, i + 1, cs))) >= 0;) {
        const int e = i + int(word.size());
        if ((i == 0 || !wordChar(line[i - 1])) && (e == line.size() || !wordChar(line[e])))
            return true;
    }
    return false;
}

bool closesBlock(const QString &line, const syntax::Traits &t)
{
    const QString w = firstWord(line, t);
    return !w.isEmpty() && t.closes.contains(w, caseOf(t));
}

// A tag left open at the end of the line: <div class="a">
bool opensTag(const QString &line, bool markup)
{
    if (!line.endsWith(u'>') || line.endsWith(u"/>") || line.endsWith(u"->") || line.endsWith(u"=>"))
        return false;
    const int lt = int(line.lastIndexOf(u'<'));
    if (lt < 0 || lt + 1 >= line.size() || !line[lt + 1].isLetter() || (lt > 0 && !markup && wordChar(line[lt - 1]))) // Array<int>
        return false;
    int e = lt + 1;
    while (e < line.size() && (wordChar(line[e]) || QStringView(u"-:.").contains(line[e])))
        ++e;
    static const QStringList empty = {
        QStringLiteral("area"), QStringLiteral("base"), QStringLiteral("br"), QStringLiteral("col"), QStringLiteral("embed"),
        QStringLiteral("hr"), QStringLiteral("img"), QStringLiteral("input"), QStringLiteral("link"), QStringLiteral("meta"),
        QStringLiteral("param"), QStringLiteral("source"), QStringLiteral("track"), QStringLiteral("wbr")};
    return !empty.contains(line.mid(lt + 1, e - lt - 1).toLower());
}

// line: as codeText() gives it.
bool opensBlock(const QString &line, int lang)
{
    if (line.isEmpty())
        return false;
    const syntax::Traits &t = syntax::traits(lang);
    const QChar last = line.back();
    if ((t.brackets && (last == u'{' || last == u'(' || last == u'[')) || (t.colonIndent && last == u':'))
        return true;
    if (syntax::isMarkup(lang))
        return opensTag(line, true);
    if (t.tags && opensTag(line, false))
        return true;
    const Qt::CaseSensitivity cs = caseOf(t);
    int from = int(line.size());
    while (from > 0 && wordChar(line[from - 1]))
        --from;
    const bool closed = t.closes.contains(line.mid(from), cs) && from > leading(line); // "if x then y end"
    if (closed && !t.opens.contains(u'$' + line.mid(from), cs))
        return false;
    const QString trimmed = line.trimmed();
    for (const QString &o : t.opens) {
        const QString w = o.mid(1);
        if (o[0] == u'^') {
            const QString spaced = QString(w).replace(u'-', u' ');
            for (const QString &x : {w, spaced})
                if (trimmed.startsWith(x, cs) && (trimmed.size() == x.size() || !wordChar(trimmed[x.size()])) && !hasWord(trimmed, QStringLiteral("end"), cs))
                    return true;
        } else if (o[0] == u'$') {
            if (line.endsWith(w, cs)) {
                const int at = int(line.size() - w.size());
                if (at == 0 || !wordChar(w[0]) || !wordChar(line[at - 1]))
                    return true;
            }
        } else if (hasWord(line, w, cs)) { // '~': anywhere, when nothing closes it
            if (std::none_of(t.closes.cbegin(), t.closes.cend(), [&](const QString &c) { return hasWord(line, c, cs); }))
                return true;
        }
    }
    return false;
}

void setIndent(QTextCursor &c, const QString &indent)
{
    const QTextBlock b = c.block();
    const QString now = indentOf(b.text());
    if (now == indent)
        return;
    QTextCursor e(b);
    e.setPosition(b.position() + int(now.size()), QTextCursor::KeepAnchor);
    e.insertText(indent);
}

QString outdented(const QString &indent, const QString &unit)
{
    if (indent.endsWith(unit))
        return indent.left(indent.size() - unit.size());
    if (indent.endsWith(u'\t'))
        return indent.left(indent.size() - 1);
    int n = int(indent.size());
    for (int k = 0; k < unit.size() && n > 0 && indent[n - 1] == u' '; ++k)
        --n;
    return indent.left(n);
}

QChar partner(QChar c)
{
    switch (c.unicode()) {
    case u'(': return u')';
    case u'[': return u']';
    case u'{': return u'}';
    case u')': return u'(';
    case u']': return u'[';
    case u'}': return u'{';
    default: return {};
    }
}

} // namespace

Kind kindAt(const QTextBlock &b, int col)
{
    for (const syntax::Span &sp : syntax::spansOf(b)) {
        if (col >= sp.start && col < sp.start + sp.length)
            return sp.kind;
    }
    return syntax::Plain;
}

bool quoted(const QTextBlock &b, int col)
{
    const QString line = b.text();
    if (col <= 0 || line.isEmpty())
        return b.previous().isValid() && !line.isEmpty() && kindAt(b, 0) == syntax::Comment
            && kindAt(b.previous(), b.previous().length() - 2) == syntax::Comment;
    const Kind before = kindAt(b, col - 1);
    if (before != syntax::String && before != syntax::Comment)
        return false;
    if (col < line.size())
        return kindAt(b, col) == before;
    if (before == syntax::Comment)
        return !line.endsWith(u"*/") && !line.endsWith(u"-->");
    // At the end of the line: closed when it ends with the quote that opened it.
    const QChar q = line.back();
    if (q != u'"' && q != u'\'' && q != u'`')
        return true;
    const QByteArray k = kinds(b);
    int from = col - 1;
    while (from > 0 && k[from - 1] == char(syntax::String))
        --from;
    return col - from < 2;
}

int languageAt(const QTextBlock &b, int col, int fileLang)
{
    if (fileLang < 0 || !b.isValid())
        return fileLang;
    const QTextBlock p = b.previous();
    const int state = p.isValid() && p.userState() >= 0 ? p.userState() : syntax::startState(fileLang);
    QList<syntax::Span> ignored;
    const QString line = b.text().left(qMin(col, 20000));
    return syntax::languageAt(fileLang, syntax::highlightLine(fileLang, line, state, &ignored));
}

QString indentUnit(const QTextDocument *doc, int lang, int width, bool spaces)
{
    int tabs = 0, before = 0, seen = 0, lines = 0;
    int steps[9] = {};
    for (QTextBlock b = doc->begin(); b.isValid() && seen < 300 && lines < 3000; b = b.next(), ++lines) {
        const QString t = b.text();
        const int n = leading(t);
        if (n == t.size() || t[n] == u'*') // empty, or inside a /* comment
            continue;
        if (n && t[0] == u'\t') {
            ++tabs;
            ++seen;
            before = 0;
            continue;
        }
        if (n > before && n - before <= 8)
            ++steps[n - before];
        seen += n > 0;
        before = n;
    }
    int best = 0, total = 0;
    for (int i = 2; i <= 8; ++i) {
        total += steps[i];
        if (steps[i] > steps[best])
            best = i;
    }
    if (tabs && tabs >= total)
        return QStringLiteral("\t");
    if (best)
        return QString(best, u' ');
    const syntax::Traits &t = syntax::traits(lang);
    if (t.tabs)
        return QStringLiteral("\t");
    return QString(t.twoSpaces && !spaces ? 2 : width, u' ');
}

void newLine(QTextCursor &c, int fileLang, const QString &unit)
{
    if (c.hasSelection())
        c.removeSelectedText();
    QTextBlock b = c.block();
    int col = c.positionInBlock();
    const int lang = languageAt(b, col, fileLang);
    const syntax::Traits &t = syntax::traits(lang);
    const bool inside = quoted(b, col);
    if (!inside && b.text().mid(col).trimmed().isEmpty()) {
        alignClosingWord(c, fileLang);
        b = c.block();
        col = c.positionInBlock();
    }
    const QString line = b.text(), before = line.left(col), after = line.mid(col);
    QString indent = indentOf(before);

    if (t.starComments && (inside || (after.isEmpty() && kindAt(b, col - 1) == syntax::Comment))) {
        const QString tr = before.trimmed();
        const bool first = tr.startsWith(u"/*");
        if ((first || tr.startsWith(u'*')) && tr.indexOf(u"*/", first ? 2 : 0) < 0) {
            const QString lead = indent + (first ? QStringLiteral(" ") : QString());
            c.insertText(u'\n' + lead + QStringLiteral("* "));
            if (tr == u"/**" && after.isEmpty() && !b.next().next().text().trimmed().startsWith(u'*')) {
                const int at = c.position();
                c.insertText(u'\n' + lead + QStringLiteral("*/"));
                c.setPosition(at);
            }
            return;
        }
    }
    if (inside) {
        c.insertText(u'\n' + indent);
        return;
    }
    if (indent.size() == before.size()) {
        // Nothing written yet: the line keeps its indentation, to come back to it.
        c.insertText(u'\n' + indent);
        return;
    }
    const QString codeLine = codeText(b, col);
    const bool opens = opensBlock(codeLine, lang);
    const int gap = leading(after);
    if (gap) { // what goes down starts at the indentation
        c.setPosition(c.position() + gap, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }
    const QStringView rest = QStringView(after).mid(gap);
    const bool pair = !codeLine.isEmpty() && !rest.isEmpty() && !partner(codeLine.back()).isNull()
        && QStringView(u"([{").contains(codeLine.back()) && rest.front() == partner(codeLine.back());
    if (pair || (before.trimmed().endsWith(u'>') && rest.startsWith(u"</") && opensTag(before.trimmed(), true))) {
        c.insertText(u'\n' + indent + unit);
        const int at = c.position();
        c.insertText(u'\n' + indent);
        c.setPosition(at);
        return;
    }
    if (opens) {
        indent += unit;
    } else if (t.colonIndent && rest.isEmpty()) {
        static const QStringList ends = {QStringLiteral("return"), QStringLiteral("break"), QStringLiteral("continue"),
                                         QStringLiteral("pass"), QStringLiteral("raise")};
        int depth = 0;
        for (QChar ch : codeLine)
            depth += QStringView(u"([{").contains(ch) ? 1 : QStringView(u")]}").contains(ch) ? -1 : 0;
        if (depth <= 0 && ends.contains(firstWord(codeLine, t)))
            indent = outdented(indent, unit);
    }
    c.insertText(u'\n' + indent);
}

bool alignClosingWord(QTextCursor &c, int fileLang)
{
    const QTextBlock b = c.block();
    const int col = c.positionInBlock();
    const QString before = b.text().left(col);
    if (c.hasSelection() || before.trimmed().isEmpty())
        return false;
    const syntax::Traits &t = syntax::traits(languageAt(b, 0, fileLang));
    if (t.closes.isEmpty() || !t.closes.contains(before.trimmed(), caseOf(t)) || kindAt(b, col - 1) == syntax::String
        || kindAt(b, col - 1) == syntax::Comment)
        return false;
    const int here = columns(indentOf(before), 8);
    int closed = 0, lines = 0;
    for (QTextBlock p = b.previous(); p.isValid() && lines < 3000; p = p.previous(), ++lines) {
        const QString text = codeText(p);
        const int n = leading(text);
        if (n == text.size())
            continue;
        const int w = columns(QStringView(text).left(n), 8);
        if (w > here)
            continue;
        const bool opens = opensBlock(text, fileLang);
        if (w < here) {
            if (opens)
                setIndent(c, text.left(n));
            return opens;
        }
        if (opens && !closed)
            return false; // already at its level
        closed -= opens;
        closed += closesBlock(text, t);
    }
    return false;
}

void alignClosingBracket(QTextCursor &c)
{
    const QTextBlock b = c.block();
    const int col = c.positionInBlock();
    if (col < 1 || leading(b.text()) != col - 1)
        return;
    const int open = matchingBracket(c.document(), c.position() - 1);
    if (open >= 0)
        setIndent(c, indentOf(c.document()->findBlock(open).text()));
}

bool backspaceIndent(QTextCursor &c, const QString &unit)
{
    if (c.hasSelection() || unit == u"\t")
        return false;
    const int col = c.positionInBlock(), n = int(unit.size());
    const QString before = c.block().text().left(col);
    if (col == 0 || leading(before) != col || before.contains(u'\t'))
        return false;
    c.setPosition(c.position() - ((col - 1) % n + 1), QTextCursor::KeepAnchor);
    c.removeSelectedText();
    return true;
}

void indentTab(QTextCursor &c, const QString &unit)
{
    c.beginEditBlock();
    c.removeSelectedText();
    const int n = int(unit.size());
    c.insertText(unit == u"\t" ? unit : QString(n - c.positionInBlock() % n, u' ')); // to the next stop
    c.endEditBlock();
}

bool indentLines(QTextCursor &c, bool outdent, const QString &unit)
{
    QTextDocument *doc = c.document();
    const QTextBlock first = doc->findBlock(c.selectionStart());
    QTextBlock last = doc->findBlock(c.selectionEnd());
    if (last != first && c.selectionEnd() == last.position()) // it only touches the last one
        last = last.previous();
    const bool several = last != first;
    if (!outdent && !several) {
        // Part of a line is replaced; the whole of it goes further in.
        const int from = c.selectionStart() - first.position(), to = c.selectionEnd() - first.position();
        if (!c.hasSelection() || from > leading(first.text()) || to < first.length() - 1)
            return false;
    }
    const bool selected = c.hasSelection();
    QTextCursor e(doc);
    e.beginEditBlock();
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QString text = b.text(), now = indentOf(text);
        e.setPosition(b.position());
        if (outdent) {
            // From the end: a tab after spaces is what sets it further in.
            const QString less = outdented(now, unit);
            e.setPosition(b.position() + int(less.size()));
            e.setPosition(b.position() + int(now.size()), QTextCursor::KeepAnchor);
            e.removeSelectedText();
        } else if (now.size() < text.size() || !several) {
            e.insertText(unit);
        }
        if (b == last)
            break;
    }
    e.endEditBlock();
    if (selected) {
        c.setPosition(first.position());
        c.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    }
    return true;
}

QString pasted(const QTextCursor &c, QString text, int fileLang)
{
    QTextCursor at = c;
    at.setPosition(c.selectionStart());
    const QTextBlock b = at.block();
    const int col = at.positionInBlock();
    const QString mine = b.text().left(col), theirs = indentOf(text);
    if (mine.isEmpty() || theirs.isEmpty() || leading(mine) != col || theirs.size() == text.size() || text[theirs.size()] == u'\n'
        || text[theirs.size()] == u'\r' || languageAt(b, col, fileLang) < 0 || quoted(b, col))
        return text;
    QStringList lines = text.replace(QLatin1String("\r\n"), QLatin1String("\n")).split(u'\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (lines[i].startsWith(theirs))
            lines[i] = (i ? mine : QString()) + lines[i].mid(theirs.size());
    }
    return lines.join(u'\n');
}

int matchingBracket(const QTextDocument *doc, int pos)
{
    QTextBlock b = doc->findBlock(pos);
    if (!b.isValid())
        return -1;
    const int col = pos - b.position();
    const QString line = b.text();
    if (col >= line.size() || partner(line[col]).isNull())
        return -1;
    const QChar mine = line[col], other = partner(mine);
    const bool forward = QStringView(u"([{").contains(mine);
    auto isCode = [](char k) { return k != char(syntax::String) && k != char(syntax::Comment); };
    if (!isCode(char(kindAt(b, col))))
        return -1;
    int depth = 0, i = col;
    for (int lines = 0; b.isValid() && lines < 5000; ++lines) {
        const QString t = b.text();
        if (t.contains(mine) || t.contains(other)) {
            const QByteArray k = kinds(b);
            if (i < 0)
                i = forward ? 0 : int(t.size()) - 1;
            for (; i >= 0 && i < t.size(); i += forward ? 1 : -1) {
                if ((t[i] != mine && t[i] != other) || !isCode(k[i]))
                    continue;
                depth += t[i] == mine ? 1 : -1;
                if (depth == 0)
                    return b.position() + i;
            }
        }
        i = -1;
        b = forward ? b.next() : b.previous();
    }
    return -1;
}

QString closingTag(const QTextCursor &c, int fileLang)
{
    const QTextBlock b = c.block();
    const int col = c.positionInBlock();
    const int lang = languageAt(b, 0, fileLang);
    if (!syntax::traits(lang).tags || quoted(b, col))
        return {};
    const QString before = b.text().left(col) + u'>';
    if (!opensTag(before, syntax::isMarkup(lang)))
        return {};
    const int lt = int(before.lastIndexOf(u'<'));
    if (before.indexOf(u'>', lt) != col)
        return {}; // "a > b" in the text after a tag
    int e = lt + 1;
    while (wordChar(before[e]) || QStringView(u"-:.").contains(before[e]))
        ++e;
    return QStringLiteral("</") + before.mid(lt + 1, e - lt - 1) + u'>';
}

bool toggleComment(QTextCursor &c, int fileLang)
{
    const QTextDocument *doc = c.document();
    const QTextBlock first = doc->findBlock(c.selectionStart());
    QTextBlock last = doc->findBlock(c.selectionEnd());
    if (last != first && c.selectionEnd() == last.position())
        last = last.previous(); // the selection ends where the next line begins
    const syntax::Traits &t = syntax::traits(languageAt(first, 0, fileLang));
    if (t.lineComment.isEmpty() && t.blockOpen.isEmpty())
        return false;
    int least = INT_MAX;
    bool all = true, any = false;
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QString s = b.text();
        if (const int n = leading(s); n < s.size()) {
            any = true;
            least = qMin(least, n);
            all = all && !t.lineComment.isEmpty() && QStringView(s).mid(n).startsWith(t.lineComment);
        }
        if (b == last)
            break;
    }
    if (!any)
        return false;
    QTextCursor e(first);
    e.beginEditBlock();
    if (!t.lineComment.isEmpty()) {
        for (QTextBlock b = first; b.isValid(); b = b.next()) {
            const QString s = b.text();
            const int n = leading(s);
            if (n < s.size()) {
                if (all) {
                    int len = int(t.lineComment.size());
                    if (n + len < s.size() && s[n + len] == u' ')
                        ++len;
                    e.setPosition(b.position() + n);
                    e.setPosition(b.position() + n + len, QTextCursor::KeepAnchor);
                    e.removeSelectedText();
                } else {
                    e.setPosition(b.position() + least);
                    e.insertText(t.lineComment + u' ');
                }
            }
            if (b == last)
                break;
        }
    } else {
        // Only block comments: one around all the lines.
        const QString a = first.text(), z = last.text();
        const int from = first.position() + leading(a);
        int to = last.position() + int(z.size());
        while (to > from && doc->characterAt(to - 1).isSpace())
            --to;
        QTextCursor whole(first);
        whole.setPosition(from);
        whole.setPosition(to, QTextCursor::KeepAnchor);
        const QString s = whole.selectedText();
        if (s.startsWith(t.blockOpen) && s.endsWith(t.blockClose) && s.size() >= t.blockOpen.size() + t.blockClose.size()) {
            int end = int(t.blockClose.size()), start = int(t.blockOpen.size());
            if (s.size() > start + end && s[s.size() - end - 1] == u' ')
                ++end;
            if (s.size() > start + end && s[start] == u' ')
                ++start;
            e.setPosition(to - end);
            e.setPosition(to, QTextCursor::KeepAnchor);
            e.removeSelectedText();
            e.setPosition(from);
            e.setPosition(from + start, QTextCursor::KeepAnchor);
            e.removeSelectedText();
        } else {
            e.setPosition(to);
            e.insertText(u' ' + t.blockClose);
            e.setPosition(from);
            e.insertText(t.blockOpen + u' ');
        }
    }
    e.endEditBlock();
    return true;
}

// --- suggestions ---------------------------------------------------------------

namespace {

// Names used in the text around the caret, with what they look like.
QHash<QString, Kind> namesAround(const QTextBlock &at, int skip, bool dashes)
{
    QHash<QString, Kind> out;
    QTextBlock b = at;
    for (int i = 0; i < 1500 && b.previous().isValid(); ++i)
        b = b.previous();
    auto part = [dashes](QChar c) { return wordChar(c) || (dashes && c == u'-'); };
    for (int lines = 0; b.isValid() && lines < 3000 && out.size() < 20000; b = b.next(), ++lines) {
        const QString t = b.text();
        if (t.size() > 5000)
            continue;
        const QByteArray k = kinds(b);
        for (int i = 0; i < t.size(); ++i) {
            if (!wordChar(t[i]))
                continue;
            int e = i;
            while (e < t.size() && part(t[e]))
                ++e;
            const Kind kind = Kind(k[i]);
            const bool name = kind == syntax::Plain || kind == syntax::Type || kind == syntax::Function || kind == syntax::Variable
                || kind == syntax::Constant || kind == syntax::Attribute || kind == syntax::Tag;
            if (name && !t[i].isDigit() && e - i > 2 && e - i < 80 && b.position() + i != skip) {
                Kind &known = out[t.mid(i, e - i)];
                if (known == syntax::Plain)
                    known = kind;
            }
            i = e;
        }
    }
    return out;
}

} // namespace

bool afterDot(const QTextCursor &c, int fileLang)
{
    const QTextBlock b = c.block();
    const int col = c.positionInBlock();
    return memberDot(b.text(), col, languageAt(b, col, fileLang)) >= 0;
}

Typed suggestions(const QTextCursor &c, int fileLang, int minLength, const QString &path)
{
    Typed out;
    const QTextBlock b = c.block();
    const int col = c.positionInBlock();
    const QString line = b.text();
    if (fileLang < 0 || c.hasSelection() || col > 20000 || (col < line.size() && wordChar(line[col])))
        return out;
    const QTextBlock p = b.previous();
    QList<syntax::Span> spans;
    const int state = syntax::highlightLine(fileLang, line.left(col), p.isValid() && p.userState() >= 0 ? p.userState() : syntax::startState(fileLang), &spans);
    const int lang = syntax::languageAt(fileLang, state);
    const syntax::Traits &t = syntax::traits(lang);
    int from = col;
    while (from > 0 && (wordChar(line[from - 1]) || (t.dashWords && line[from - 1] == u'-')))
        --from;
    const QList<syntax::Word> &known = syntax::words(lang);
    if (from > 0 && QStringView(u"\\@:#.").contains(line[from - 1])) {
        // \section, @click: part of the word when the language has some like that
        const QString sign = line.mid(from - 1, 1);
        if (std::any_of(known.cbegin(), known.cend(), [&](const syntax::Word &w) { return w.text.startsWith(sign) && w.text.size() > 1 && w.text[1].isLetter(); }))
            --from;
    }
    const QString typed = line.mid(from, col - from);
    const bool markup = syntax::isMarkup(lang);
    const bool member = !markup && memberDot(line, from, lang) >= 0;
    if ((typed.size() < minLength && !member) || (!typed.isEmpty() && typed[0].isDigit()))
        return out;
    // Nothing to suggest while writing a text or a comment.
    const Kind here = from < col ? kindAt(b, from) : col > 0 ? kindAt(b, col - 1) : syntax::Plain;
    if ((here == syntax::Comment || here == syntax::String) && (from < col || quoted(b, col)))
        return out;

    if (member) {
        const Members found = membersAt(b, from, fileLang, lang, path);
        QList<Members::Member> all;
        for (const Members::Member &m : found.all) {
            // Those of other things are only a guess: once there is a letter.
            if (!m.name.startsWith(typed, Qt::CaseInsensitive) || (m.rank >= 4 && !found.known && typed.isEmpty()))
                continue;
            if (m.name != typed)
                all.append(m);
        }
        std::sort(all.begin(), all.end(), [&](const Members::Member &a, const Members::Member &z) {
            const int ra = a.rank + (a.name.startsWith(typed) ? 0 : 20), rz = z.rank + (z.name.startsWith(typed) ? 0 : 20);
            if (ra != rz)
                return ra < rz;
            const int by = a.name.compare(z.name, Qt::CaseInsensitive);
            return by ? by < 0 : a.name < z.name;
        });
        for (const Members::Member &m : all.mid(0, 400))
            out.words.append({m.name, m.kind});
        out.start = b.position() + from;
        out.text = typed;
        return out;
    }

    const QChar before = from > 0 ? line[from - 1] : QChar();
    const bool tagName = markup && (before == u'<' || (before == u'/' && from > 1 && line[from - 2] == u'<'));
    const bool attribute = markup && !tagName && syntax::insideTag(fileLang, state);
    if (markup && !tagName && !attribute)
        return out; // the text of the page
    bool css = false, value = false;
    if (!markup && !known.isEmpty()) {
        css = known.size() > 20 && std::count_if(known.cbegin(), known.cend(), [](const syntax::Word &w) { return w.kind == syntax::Attribute; }) > 20;
        if (css) {
            const QString head = line.left(from);
            value = head.lastIndexOf(u':') > qMax(head.lastIndexOf(u'{'), head.lastIndexOf(u';'));
        }
    }

    // Lower is better: same letters first, then what the file uses.
    struct Found {
        QString text;
        Kind kind;
        int rank;
    };
    QList<Found> found;
    QSet<QString> seen;
    const bool upper = t.noCase && typed.size() > 1 && typed == typed.toUpper() && typed != typed.toLower();
    auto offer = [&](QString word, Kind kind, bool mine) {
        if (!mine && upper)
            word = word.toUpper();
        if (!word.startsWith(typed, Qt::CaseInsensitive) || seen.contains(word))
            return;
        if (word == typed || (t.noCase && word.size() == typed.size()))
            return;
        seen.insert(word);
        found.append({word, kind, (word.startsWith(typed) ? 0 : 2) + (mine ? 0 : 1)});
    };
    if (t.nameWords && !markup) {
        const QHash<QString, Kind> names = namesAround(b, b.position() + from, t.dashWords);
        for (auto it = names.cbegin(); it != names.cend(); ++it)
            offer(it.key(), it.value(), true);
    }
    for (const syntax::Word &w : known) {
        if (markup && (tagName ? w.kind != syntax::Tag : w.kind != syntax::Attribute))
            continue;
        if (css && value == (w.kind == syntax::Attribute))
            continue;
        offer(w.text, w.kind, false);
    }
    std::sort(found.begin(), found.end(), [](const Found &a, const Found &z) {
        if (a.rank != z.rank)
            return a.rank < z.rank;
        const int by = a.text.compare(z.text, Qt::CaseInsensitive);
        return by ? by < 0 : a.text < z.text;
    });
    for (const Found &f : std::as_const(found)) {
        // The name of a type or function in the file is known by the language too.
        out.words.append({f.text, f.kind});
        if (out.words.size() == 100)
            break;
    }
    out.start = b.position() + from;
    out.text = typed;
    return out;
}

Popup::Popup(QWidget *editor)
    : QListWidget(editor)
{
    setObjectName(QStringLiteral("Suggest"));
    setFocusPolicy(Qt::NoFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerItem);
    setUniformItemSizes(true);
    setCursor(Qt::ArrowCursor);
    hide();
}

void Popup::show(const Typed &typed, const QRect &where, const QFont &font, const syntax::Palette &palette)
{
    m_typed = typed;
    m_moved = false;
    if (typed.words.isEmpty()) {
        hide();
        return;
    }
    setFont(font);
    clear();
    int widest = 0;
    const QFontMetrics fm(font);
    for (const syntax::Word &w : typed.words) {
        auto *item = new QListWidgetItem(w.text, this);
        if (palette.colors[w.kind].isValid())
            item->setForeground(palette.colors[w.kind]);
        widest = qMax(widest, fm.horizontalAdvance(w.text));
    }
    setCurrentRow(-1); // none is chosen yet: Enter is a new line, Tab takes the first
    ensurePolished(); // the style decides how tall a row is
    const int rows = qMin(8, count()), frame = 10; // its border and padding, as in the theme
    const QWidget *around = parentWidget();
    const int w = qBound(140, widest + 48, qMax(140, qMin(460, around->width() - 16)));
    const int h = rows * sizeHintForRow(0) + frame;
    int y = where.bottom() + 4;
    if (y + h > around->height() - 4 && where.top() - 4 - h >= 0)
        y = where.top() - 4 - h;
    setGeometry(qBound(4, where.left() - 9, qMax(4, around->width() - w - 8)), y, w, h);
    scrollToTop();
    QListWidget::show();
    raise();
}

bool Popup::handleKey(int key)
{
    const int n = count(), row = m_moved ? currentRow() : -1;
    int to = row;
    switch (key) {
    case Qt::Key_Down: to = (row + 1) % n; break;
    case Qt::Key_Up: to = row > 0 ? row - 1 : n - 1; break;
    case Qt::Key_PageDown: to = qMin(n - 1, row + 8); break;
    case Qt::Key_PageUp: to = qMax(0, row - 8); break;
    default: return false;
    }
    m_moved = true;
    setCurrentRow(to);
    return true;
}

} // namespace code

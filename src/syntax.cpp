#include "syntax.h"
#include "mdcodec.h"
#include "spell.h"
#include "textops.h"

#include <QElapsedTimer>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QPlainTextDocumentLayout>
#include <QTextBlock>

#include <algorithm>
#include <iterator>

namespace syntax {
namespace {

enum Engine { Generic, Markup, Css, Json, Yaml, Ini, Diff, Latex, Php, Make, Csv, ProseText };

using Flags = quint64;
enum Flag : Flags {
    NoCase = 1ull << 0,          // keywords are case-insensitive
    HashPreproc = 1ull << 1,     // "#include" lines
    PascalTypes = 1ull << 2,     // Capitalised identifiers are types
    Annotations = 1ull << 3,     // @Override, @decorator
    DollarVars = 1ull << 4,      // $name, ${name}
    BacktickMulti = 1ull << 5,   // `template` strings that span lines
    BacktickLine = 1ull << 6,    // `quoted` on a single line
    Triple = 1ull << 7,          // """text blocks"""
    TripleSingle = 1ull << 8,    // '''text blocks'''
    NoSingleQuote = 1ull << 9,   // ' does not start a string
    HashWordStart = 1ull << 10,  // # opens a comment only after whitespace
    PercentVars = 1ull << 11,    // %name%, %%i
    DashIdents = 1ull << 12,     // Get-ChildItem, -Force
    StringPrefix = 1ull << 13,   // r"", f"", b"", @"", $""
    NoEscapes = 1ull << 14,      // backslash does not escape
    PhpTags = 1ull << 15,        // <?php ?>
    Common = 1ull << 16,         // shown first in the language menu
    TwoSpaces = 1ull << 17,      // usual indent: two spaces
    TabIndent = 1ull << 18,      // usual indent: a tab
    MultiStrings = 1ull << 19,   // "strings" and 'strings' may span lines
    DollarInterp = 1ull << 20,   // "a $name and ${name}"
    DollarBrace = 1ull << 21,    // "a ${name}" only
    HashInterp = 1ull << 22,     // "a #{name}"
    ParenInterp = 1ull << 23,    // "a \(name)"
    BraceFmt = 1ull << 24,       // "a {} and {name}"
    PrintfFmt = 1ull << 25,      // "%d of %s"
    RegexLit = 1ull << 26,       // /expression/
    Jsx = 1ull << 27,            // <Tag> between the code
    Nested = 1ull << 28,         // block comments nest
    LispLike = 1ull << 29,       // (function argument)
    PrimeIdents = 1ull << 30,    // foldl' is a name
    CharQuotes = 1ull << 31,     // 'a' is a character, 'a a lifetime or a type
    PostQuote = 1ull << 32,      // after a name ' is an operator (transpose, attribute)
    Heredoc = 1ull << 33,        // <<EOF
    LongBrackets = 1ull << 34,   // [[ text ]]
    NixStrings = 1ull << 35,     // '' text ''
    RawCpp = 1ull << 36,         // R"(text)" and 1'000
    AtVars = 1ull << 37,         // @name
    ColonSyms = 1ull << 38,      // :symbol and key:
    Pod = 1ull << 39,            // =begin … =end
    PerlQuotes = 1ull << 40,     // qw(a b), s/a/b/
    PercentWords = 1ull << 41,   // %name
    FirstWord = 1ull << 42,      // the first word of a line is the command
    Labels = 1ull << 43,         // name: at the start of a line
    DotDirective = 1ull << 44,   // .global
    BacktickDirective = 1ull << 45, // `define
    BangDirectives = 1ull << 46, // !include
    StarComment = 1ull << 47,    // a line that starts with * is a comment
    VimQuote = 1ull << 48,       // " opens a comment, or a string
    QuoteComments = 1ull << 49,  // "text" is a comment
    KeyEquals = 1ull << 50,      // name = value
    KeyColon = 1ull << 51,       // name: value
    BracketSections = 1ull << 52, // [Section]
    StarSections = 1ull << 53,   // *** Section ***
    ColonVars = 1ull << 54,      // g:name
    QuestionVars = 1ull << 55,   // ?name
    HashAttr = 1ull << 56,       // #[Attribute]
    ColonIndent = 1ull << 57,    // a line that ends in ":" opens a block
    Prose = 1ull << 58,          // text with marks: wrapped and spell checked
    SlashComments = 1ull << 59,  // // in CSS dialects
    Templates = 1ull << 60,      // {{ }}, {% %}, <% %> in markup
    AtDirectives = 1ull << 61,   // @if in markup
    BraceTemplates = 1ull << 62, // {expression} in markup
    BigIdents = 1ull << 63,      // reserved
};

struct Def {
    const char *id, *name, *aliases, *files;
    Engine engine;
    Flags flags;
    const char *keywords, *types, *constants, *builtins;
    const char *lineComments, *blockOpen, *blockClose;
    const char *opens = "", *closes = "";
};

constexpr Flags CFamily = PascalTypes | StringPrefix;
constexpr Flags RustLike = CharQuotes | HashAttr;
constexpr Flags RubyLike = AtVars | ColonSyms | RegexLit | HashInterp | MultiStrings | Heredoc | Pod;

#include "languages.inc"

struct Lang {
    QString id, name;
    QStringList aliases, files;
    Engine engine;
    Flags flags;
    QSet<QString> keywords, types, constants, builtins;
    QStringList lineComments, blockOpen, blockClose, opens, closes;
    bool dotWords = false; // .true.
    bool has(Flags f) const { return flags & f; }
};

QSet<QString> words(const char *s, bool lower)
{
    QSet<QString> out;
    for (const QString &w : QString::fromUtf8(s).split(u' ', Qt::SkipEmptyParts))
        out.insert(lower ? w.toLower() : w);
    return out;
}

const QList<Lang> &langs()
{
    static const QList<Lang> list = [] {
        auto split = [](const char *s) { return QString::fromUtf8(s).split(u' ', Qt::SkipEmptyParts); };
        QList<Lang> l;
        l.reserve(std::size(kDefs));
        for (const Def &d : kDefs) {
            const bool lower = d.flags & NoCase;
            Lang g;
            g.id = QString::fromLatin1(d.id);
            g.name = QString::fromUtf8(d.name);
            g.aliases = split(d.aliases);
            g.files = split(d.files);
            g.engine = d.engine;
            g.flags = d.flags;
            g.keywords = words(d.keywords, lower);
            g.types = words(d.types, lower);
            g.constants = words(d.constants, lower);
            g.builtins = words(d.builtins, lower);
            g.lineComments = split(d.lineComments);
            g.blockOpen = split(d.blockOpen);
            g.blockClose = split(d.blockClose);
            g.opens = split(d.opens);
            g.closes = split(d.closes);
            g.dotWords = g.constants.contains(QStringLiteral(".true."));
            l.append(g);
        }
        std::sort(l.begin(), l.end(), [](const Lang &a, const Lang &b) { return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
        return l;
    }();
    return list;
}

int byId(QStringView id)
{
    static const QHash<QString, int> index = [] {
        QHash<QString, int> h;
        for (int i = 0; i < langs().size(); ++i)
            h.insert(langs()[i].id, i);
        return h;
    }();
    return index.value(id.toString(), -1);
}

// --- Scanning helpers --------------------------------------------------------

using Out = QList<Span>;

inline void add(Out *out, int a, int b, Kind k)
{
    if (b <= a || k == Plain)
        return;
    if (!out->isEmpty() && out->constLast().kind == k && out->constLast().start + out->constLast().length == a)
        out->last().length += b - a;
    else
        out->append({a, b - a, k});
}

inline bool identStart(QChar c) { return c.isLetter() || c == u'_'; }
inline bool identChar(QChar c) { return c.isLetterOrNumber() || c == u'_'; }

// A comment, with the notes left in it (TODO, FIXME) and its @tags apart.
void addComment(QStringView s, int a, int b, Out *out)
{
    add(out, a, b, Comment);
    for (int i = a; i < b; ++i) {
        const bool tag = s[i] == u'@';
        if ((!tag && !s[i].isUpper()) || (i > a && (identChar(s[i - 1]) || (tag && !s[i - 1].isSpace() && s[i - 1] != u'*' && s[i - 1] != u'{'))))
            continue;
        int e = i + 1;
        while (e < b && identChar(s[e]))
            ++e;
        const QStringView w = s.mid(i, e - i);
        if (tag ? w.size() > 2 && w[1].isLower() : w == u"TODO" || w == u"FIXME" || w == u"XXX" || w == u"HACK" || w == u"BUG" || w == u"NOTE")
            add(out, i, e, Meta);
        i = e - 1;
    }
}

// Index just past the closing quote, or -1 when the line ends first.
int scanString(QStringView s, int i, QChar q, bool escapes)
{
    for (int j = i + 1; j < s.size(); ++j) {
        if (escapes && s[j] == u'\\') {
            ++j;
            continue;
        }
        if (s[j] == q)
            return j + 1;
    }
    return -1;
}

// Index just past `delim` searching from `from`, or -1.
int findClose(QStringView s, int from, QStringView delim, bool escapes)
{
    for (int j = from; j + delim.size() <= s.size(); ++j) {
        if (escapes && s[j] == u'\\') {
            ++j;
            continue;
        }
        if (s.mid(j, delim.size()) == delim)
            return j + int(delim.size());
    }
    return -1;
}

// Index of the bracket that closes the one at i, skipping strings, or -1.
int matching(QStringView s, int i, int end)
{
    const QChar open = s[i];
    const QChar close = open == u'(' ? u')' : open == u'[' ? u']' : open == u'<' ? u'>' : open == u'{' ? u'}' : open;
    int depth = 0;
    for (int j = i; j < end; ++j) {
        const QChar c = s[j];
        if (c == u'\\') {
            ++j;
        } else if (open != close && j > i && open == u'{' && (c == u'"' || c == u'\'' || c == u'`')) {
            const int e = c == u'`' ? findClose(s, j + 1, u"`", true) : scanString(s, j, c, true);
            if (e > 0 && e <= end)
                j = e - 1;
        } else if (c == close && (open != close || j > i)) {
            if (open == close || --depth == 0)
                return j;
        } else if (c == open) {
            ++depth;
        }
    }
    return -1;
}

// A template string ends at its `; those inside ${…} belong to the code there.
int templateEnd(QStringView s, int from)
{
    for (int j = from; j < s.size(); ++j) {
        if (s[j] == u'\\') {
            ++j;
        } else if (s[j] == u'`') {
            return j + 1;
        } else if (s[j] == u'$' && j + 1 < s.size() && s[j + 1] == u'{') {
            const int close = matching(s, j + 1, int(s.size()));
            if (close > 0)
                j = close;
        }
    }
    return -1;
}

int scanNumber(QStringView s, int i, bool ticks = false)
{
    const int n = int(s.size());
    int j = i;
    auto sep = [&](int k) { return s[k] == u'_' || (ticks && s[k] == u'\'' && k + 1 < n && s[k + 1].isLetterOrNumber()); };
    if (s[j] == u'0' && j + 1 < n && QStringView(u"xXbBoO").contains(s[j + 1])) {
        j += 2;
        while (j < n && (s[j].isLetterOrNumber() || sep(j)))
            ++j;
        return j;
    }
    while (j < n && (s[j].isDigit() || sep(j)))
        ++j;
    if (j + 1 < n && s[j] == u'.' && s[j + 1].isDigit()) {
        ++j;
        while (j < n && (s[j].isDigit() || sep(j)))
            ++j;
    }
    if (j < n && (s[j] == u'e' || s[j] == u'E')) {
        int k = j + 1;
        if (k < n && (s[k] == u'+' || s[k] == u'-'))
            ++k;
        if (k < n && s[k].isDigit()) {
            j = k;
            while (j < n && s[j].isDigit())
                ++j;
        }
    }
    while (j < n && s[j].isLetterOrNumber()) // 1.5f, 10L, 2m, 3px, 5u32...
        ++j;
    return j;
}

bool hasLower(QStringView w)
{
    for (QChar c : w)
        if (c.isLower())
            return true;
    return false;
}

bool isAllCaps(QStringView w)
{
    bool letter = false;
    for (QChar c : w) {
        if (c.isLower())
            return false;
        letter |= c.isLetter();
    }
    return letter;
}

bool isOperator(QChar c) { return QStringView(u"+-*/%=<>!&|^~?:").contains(c); }

// What closes a string that may go on in the next line.
enum Delim { DBacktick, DTriple, DTripleSingle, DDouble, DSingle, DLong, DNix, DRaw };
const QString kDelims[] = {QStringLiteral("`"),  QStringLiteral("\"\"\""), QStringLiteral("'''"), QStringLiteral("\""),
                           QStringLiteral("'"),  QStringLiteral("]]"),     QStringLiteral("''"),  QStringLiteral(")\"")};

// State between lines for the generic scanner, in 13 bits: what is open in the
// low four and then, for a comment, which kind (2) and how deep (4); for a
// string, its delimiter (3); for a heredoc, a hash of the word that ends it (9).
// For the elements of JSX, how many are open (6) and whether a tag is (1).
enum { InComment = 1, InString = 2, InHeredoc = 3, InPod = 4, InRawHeredoc = 5, InJsx = 6 };

int wordHash(QStringView w)
{
    uint h = 0;
    for (QChar c : w)
        h = h * 31 + c.unicode();
    return int((h ^ (h >> 9) ^ (h >> 18)) & 0x1ff);
}

int scanGeneric(const Lang &L, QStringView s, int state, Out *out, int depth = 0, int *stop = nullptr);

// Code inside a string: "${here}".
void scanInner(const Lang &L, QStringView s, int a, int b, Out *out, int depth)
{
    if (b <= a)
        return;
    out->append({a, b - a, Plain});
    if (depth > 3)
        return;
    Out inner;
    scanGeneric(L, s.mid(a, b - a), 0, &inner, depth + 1);
    for (const Span &sp : std::as_const(inner))
        out->append({sp.start + a, sp.length, sp.kind});
}

// Text between quotes, with its escapes and the variables inside it.
void addString(const Lang &L, QStringView s, int a, int b, int delim, bool raw, bool format, Out *out, int depth)
{
    add(out, a, b, String);
    const bool escapes = !raw && !L.has(NoEscapes) && delim != DNix && delim != DLong && delim != DRaw;
    // 'single quotes' keep their text as it is in shells and the like.
    const bool literal = raw || ((delim == DSingle || delim == DTripleSingle) && L.has(DollarInterp | HashInterp | Heredoc)
                                 && !L.has(PascalTypes | Annotations));
    const bool dollar = !literal && L.has(DollarInterp);
    const bool dollarBrace = !literal && (dollar || L.has(DollarBrace) || (delim == DBacktick && L.has(BacktickMulti) && L.has(RegexLit)));
    const bool braces = !raw && (format || (L.has(BraceFmt) && delim == DDouble));
    for (int j = a; j < b; ++j) {
        const QChar c = s[j];
        if (c == u'\\' && L.has(ParenInterp) && j + 1 < b && s[j + 1] == u'(') {
            const int close = matching(s, j + 1, b);
            if (close > 0) {
                add(out, j, j + 2, Meta);
                scanInner(L, s, j + 2, close, out, depth);
                add(out, close, close + 1, Meta);
                j = close;
            }
        } else if (c == u'\\' && escapes && j + 1 < b) {
            int e = j + 2;
            const QChar x = s[j + 1];
            if (literal && x != u'\\' && x != u'\'')
                continue;
            if ((x == u'u' || x == u'x') && e < b && s[e] == u'{') {
                const int close = int(s.indexOf(u'}', e));
                if (close > 0 && close < b)
                    e = close + 1;
            } else if (x == u'x' || x == u'u' || x == u'U') {
                const int most = e + (x == u'x' ? 2 : x == u'u' ? 4 : 8);
                while (e < qMin(b, most) && QStringView(u"0123456789abcdefABCDEF").contains(s[e]))
                    ++e;
            } else if (x.isDigit()) {
                while (e < qMin(b, j + 4) && s[e].isDigit())
                    ++e;
            }
            add(out, j, e, Constant);
            j = e - 1;
        } else if (c == u'$' && j + 1 < b && s[j + 1] == u'{' && dollarBrace) {
            const int close = matching(s, j + 1, b);
            const int e = close < 0 ? b : close;
            if (L.has(DollarVars) && !L.has(Annotations)) {
                add(out, j, qMin(b, e + 1), Variable); // a shell's ${name:-default}
            } else {
                add(out, j, j + 2, Meta);
                scanInner(L, s, j + 2, e, out, depth);
                add(out, e, qMin(b, e + 1), Meta);
            }
            j = e;
        } else if (c == u'$' && dollar && j + 1 < b && (identStart(s[j + 1]) || (L.has(DollarVars) && QStringView(u"@#?*!$0123456789").contains(s[j + 1])))) {
            int e = j + 2;
            if (identStart(s[j + 1]))
                while (e < b && identChar(s[e]))
                    ++e;
            add(out, j, e, Variable);
            j = e - 1;
        } else if (c == u'#' && L.has(HashInterp) && !literal && j + 1 < b && s[j + 1] == u'{') {
            const int close = matching(s, j + 1, b);
            const int e = close < 0 ? b : close;
            add(out, j, j + 2, Meta);
            scanInner(L, s, j + 2, e, out, depth);
            add(out, e, qMin(b, e + 1), Meta);
            j = e;
        } else if (c == u'{' && braces) {
            if (j + 1 < b && s[j + 1] == u'{') {
                ++j;
                continue;
            }
            const int close = matching(s, j, b);
            if (close < 0 || (!format && s.mid(j, close - j).contains(u' ')))
                continue;
            add(out, j, j + 1, Meta);
            if (format)
                scanInner(L, s, j + 1, close, out, depth);
            else
                add(out, j + 1, close, Variable);
            add(out, close, close + 1, Meta);
            j = close;
        } else if (c == u'%' && L.has(PrintfFmt) && j + 1 < b) {
            int e = j + 1;
            while (e < b && QStringView(u"-+#0123456789.*lhzjtqL").contains(s[e]))
                ++e;
            if (e < b && QStringView(u"diouxXeEfFgGaAcspnvTqr").contains(s[e])) {
                add(out, j, e + 1, Constant);
                j = e;
            } else if (e < b && s[e] == u'%') {
                j = e;
            }
        }
    }
}

int scanGeneric(const Lang &L, QStringView s, int state, Out *out, int depth, int *stop)
{
    static const QSet<QString> fnDecl = {QStringLiteral("def"), QStringLiteral("fn"), QStringLiteral("func"), QStringLiteral("defp"),
                                         QStringLiteral("function"), QStringLiteral("fun"), QStringLiteral("sub"), QStringLiteral("proc"),
                                         QStringLiteral("procedure"), QStringLiteral("defmacro"), QStringLiteral("macro"), QStringLiteral("cpdef"),
                                         QStringLiteral("method"), QStringLiteral("subroutine"), QStringLiteral("task"), QStringLiteral("defn"),
                                         QStringLiteral("defun"), QStringLiteral("theorem"), QStringLiteral("lemma")};
    static const QSet<QString> typeDecl = {QStringLiteral("class"), QStringLiteral("struct"), QStringLiteral("interface"),
                                           QStringLiteral("enum"), QStringLiteral("trait"), QStringLiteral("type"),
                                           QStringLiteral("record"), QStringLiteral("union"), QStringLiteral("protocol"),
                                           QStringLiteral("extension"), QStringLiteral("object"), QStringLiteral("module"),
                                           QStringLiteral("defmodule"), QStringLiteral("contract"), QStringLiteral("message"),
                                           QStringLiteral("service"), QStringLiteral("entity"), QStringLiteral("package"), QStringLiteral("actor"),
                                           QStringLiteral("newtype"), QStringLiteral("typedef"), QStringLiteral("model"), QStringLiteral("namespace")};
    const int n = int(s.size());
    const bool esc = !L.has(NoEscapes);
    const bool nested = L.has(Nested);
    const auto cs = L.has(NoCase) ? Qt::CaseInsensitive : Qt::CaseSensitive;
    int i = 0;
    int after = 0;       // the state for the next line when this one ends: an open heredoc
    if (stop)
        *stop = -1;

    // From inside a block comment: where it ends, or -1.
    auto closeComment = [&](int from, int kind, int *level) {
        const QString &close = L.blockClose[kind], &open = L.blockOpen[kind];
        for (int j = from; j < n; ++j) {
            if (s.mid(j).startsWith(close)) {
                j += int(close.size());
                if (*level == 0)
                    return j;
                --*level;
                --j;
            } else if (nested && s.mid(j).startsWith(open)) {
                *level = qMin(15, *level + 1);
                j += int(open.size()) - 1;
            }
        }
        return -1;
    };

    if ((state & 0xf) == InComment) {
        const int kind = qMin((state >> 4) & 3, int(L.blockClose.size()) - 1);
        int level = (state >> 6) & 0xf;
        const int e = kind < 0 ? 0 : closeComment(0, kind, &level);
        if (e < 0) {
            addComment(s, 0, n, out);
            return InComment | (kind << 4) | (level << 6);
        }
        addComment(s, 0, e, out);
        i = e;
    } else if ((state & 0xf) == InString) {
        const int d = (state >> 4) & 7;
        const int e = d == DBacktick && L.has(RegexLit) ? templateEnd(s, 0) : findClose(s, 0, kDelims[d], esc && d != DNix && d != DLong && d != DRaw);
        addString(L, s, 0, e < 0 ? n : e, d, false, false, out, depth);
        if (e < 0)
            return state;
        i = e;
    } else if ((state & 0xf) == InHeredoc || (state & 0xf) == InRawHeredoc) {
        int a = 0;
        while (a < n && s[a].isSpace())
            ++a;
        int e = a;
        while (e < n && identChar(s[e]))
            ++e;
        const bool ends = e > a && wordHash(s.mid(a, e - a)) == ((state >> 4) & 0x1ff)
            && (e == n || (L.has(PhpTags) && !s[e].isSpace()));
        if (!ends) {
            addString(L, s, 0, n, DDouble, (state & 0xf) == InRawHeredoc, false, out, depth);
            return state;
        }
        add(out, a, e, Meta);
        i = e;
    } else if ((state & 0xf) == InPod) {
        add(out, 0, n, Comment);
        return s.startsWith(u"=cut") || s.startsWith(u"=end") ? 0 : InPod;
    }

    int decl = 0;             // 1: a function name follows, 2: a type name follows
    bool lineStart = i == 0;  // only blanks so far
    bool operand = false;     // the last thing was a value: a / after it divides
    if (lineStart && depth == 0) {
        int a = 0;
        while (a < n && s[a].isSpace())
            ++a;
        const QStringView line = s.mid(a);
        if (a == 0 && s.startsWith(u"#!") && s.size() > 2 && !L.has(HashPreproc)) {
            add(out, 0, n, Comment); // which program runs it
            return 0;
        }
        if (L.has(Pod) && a == 0 && n > 1 && s[0] == u'=' && s[1].isLetter()) {
            add(out, 0, n, Comment);
            return s.startsWith(u"=cut") ? 0 : InPod;
        }
        if (L.has(StarComment) && line.startsWith(u'*')) {
            addComment(s, a, n, out);
            return 0;
        }
        if ((L.has(StarSections) && a == 0 && line.startsWith(u"***")) || (L.has(BracketSections) && line.startsWith(u'['))) {
            add(out, a, n, Type);
            return 0;
        }
        if (L.has(HashPreproc) && line.startsWith(u'#') && !line.startsWith(u"#[")) {
            // #include <file>, #define NAME value // comment
            int e = a + 1;
            while (e < n && s[e].isSpace())
                ++e;
            while (e < n && identChar(s[e]))
                ++e;
            add(out, a, e, Meta);
            if (line.mid(1).trimmed().startsWith(u"include") || line.mid(1).trimmed().startsWith(u"import")) {
                int q = e;
                while (q < n && s[q].isSpace())
                    ++q;
                if (q < n && s[q] == u'<') {
                    const int close = int(s.indexOf(u'>', q));
                    e = close < 0 ? n : close + 1;
                    add(out, q, e, String);
                }
            }
            i = e;
            lineStart = false;
        } else if (L.has(FirstWord | Labels | DotDirective | BangDirectives) && a < n) {
            int e = a;
            if (s[e] == u'.' || s[e] == u'!' || s[e] == u'$')
                ++e;
            while (e < n && (identChar(s[e]) || s[e] == u'-' || (s[e] == u'.' && e + 1 < n && identChar(s[e + 1]))))
                ++e;
            const bool named = e > a && (identStart(s[a]) || s[a] == u'.' || s[a] == u'!' || s[a] == u'$' || (L.has(Labels) && s[a].isDigit()));
            const QStringView w = s.mid(a, e - a);
            if (named && L.has(Labels) && e < n && s[e] == u':') {
                add(out, a, e, Function);
                i = e;
                lineStart = false;
            } else if (named && ((L.has(DotDirective) && w[0] == u'.') || (L.has(BangDirectives) && w[0] == u'!'))) {
                add(out, a, e, Meta);
                i = e;
                lineStart = false;
            } else if (named && L.has(FirstWord) && identStart(w[0]) && !(L.has(KeyColon) && e < n && s[e] == u':')
                       && !L.keywords.contains(w.toString()) && !(L.has(KeyEquals) && s.mid(e).trimmed().startsWith(u'='))
                       && !std::any_of(L.lineComments.cbegin(), L.lineComments.cend(), [&](const QString &t) { return w.compare(t, cs) == 0; })) {
                add(out, a, e, Keyword);
                i = e;
                lineStart = false;
            }
        }
    }

    // JSX: the text of an element is not code, but what is in its {braces} is.
    const bool jsx = L.has(Jsx) && depth == 0;
    int elements = 0, braces = 0, tagBraces = 0;
    bool inTag = false, closingTag = false, elementText = false;
    QList<int> backToText; // the braces open where a } ends the code
    if (jsx && (state & 0xf) == InJsx) {
        elements = (state >> 4) & 0x3f;
        inTag = (state >> 10) & 1;
        elementText = !inTag;
    }
    while (i < n) {
        if (jsx) {
            if (elementText) {
                while (i < n && s[i] != u'<' && s[i] != u'{' && s[i] != u'}')
                    ++i;
                if (i == n)
                    break;
                elementText = false;
                operand = lineStart = false;
                if (s[i] == u'{') {
                    backToText.append(braces++);
                    ++i;
                    continue;
                }
            }
            if (s[i] == u'{') {
                ++braces;
            } else if (s[i] == u'}') {
                --braces;
                if (!backToText.isEmpty() && backToText.constLast() == braces) {
                    backToText.removeLast();
                    elementText = true;
                    ++i;
                    continue;
                }
            }
            if (inTag && braces == tagBraces && (s[i] == u'>' || (s[i] == u'/' && i + 1 < n && s[i + 1] == u'>'))) {
                const bool alone = s[i] == u'/';
                i += alone ? 2 : 1;
                inTag = false;
                // "<string>value" in TypeScript opens nothing.
                const QStringView after = s.mid(i);
                if (alone || closingTag || !(after.trimmed().isEmpty() || after.contains(u"</") || after.startsWith(u'{')))
                    elements = qMax(0, elements - 1);
                elementText = elements > 0;
                operand = true;
                continue;
            }
        }
        const QChar c = s[i];
        if (c.isSpace()) {
            ++i;
            continue;
        }
        const QStringView rest = s.mid(i);
        bool block = false;
        for (int k = 0; k < L.blockOpen.size() && k < 4; ++k) {
            if (!rest.startsWith(L.blockOpen[k]))
                continue;
            int level = 0;
            const int e = closeComment(i + int(L.blockOpen[k].size()), k, &level);
            addComment(s, i, e < 0 ? n : e, out);
            if (e < 0)
                return after ? after : InComment | (k << 4) | (level << 6);
            i = e;
            block = true;
            break;
        }
        if (block)
            continue;
        if (L.has(HashAttr) && c == u'#' && (rest.startsWith(u"#[") || rest.startsWith(u"#!["))) {
            const int close = matching(s, i + (rest[1] == u'[' ? 1 : 2), n);
            const int e = close < 0 ? n : close + 1;
            add(out, i, e, Meta);
            i = e;
            continue;
        }
        bool comment = false;
        for (const QString &t : L.lineComments) {
            if (!rest.startsWith(t, cs))
                continue;
            if (t[0].isLetter() && ((i > 0 && identChar(s[i - 1])) || (i + t.size() < n && identChar(s[i + t.size()]))))
                continue;
            if (t == u"#" && L.has(HashWordStart) && i > 0) {
                if (!s[i - 1].isSpace())
                    continue;
                if (L.has(Labels) && s.left(i).trimmed().endsWith(u',')) // an ARM number: #10
                    continue;
            }
            if (t == u"//" && L.has(FirstWord) && i > 0 && s[i - 1] == u':') // an address
                continue;
            if (t == u"\"" && L.has(VimQuote) && !lineStart && scanString(s, i, u'"', true) > 0)
                continue;
            comment = true;
            break;
        }
        if (comment) {
            int e = n;
            if (stop) {
                const int close = int(s.indexOf(u"?>", i));
                e = close < 0 ? n : close;
            }
            addComment(s, i, e, out);
            i = e;
            continue;
        }
        const bool first = lineStart;
        lineStart = false;

        if (L.has(PhpTags) && (rest.startsWith(u"<?php") || rest.startsWith(u"<?=") || rest.startsWith(u"?>"))) {
            const int len = rest.startsWith(u"<?php") ? 5 : rest.startsWith(u"<?=") ? 3 : 2;
            add(out, i, i + len, Meta);
            i += len;
            if (len == 2 && stop) {
                *stop = i;
                return 0;
            }
            continue;
        }
        if (L.has(Heredoc) && c == u'<' && rest.startsWith(L.has(PhpTags) ? u"<<<" : u"<<")) {
            const bool shell = L.has(BacktickLine), php = L.has(PhpTags);
            int j = i + (php ? 3 : 2);
            const bool dash = j < n && (s[j] == u'-' || s[j] == u'~');
            if (dash)
                ++j;
            while ((shell || php) && j < n && s[j] == u' ')
                ++j;
            const QChar q = j < n && (s[j] == u'"' || s[j] == u'\'') ? s[j] : QChar();
            if (!q.isNull())
                ++j;
            int e = j;
            while (e < n && identChar(s[e]))
                ++e;
            if (e > j && !s[j].isDigit() && (q.isNull() || (e < n && s[e] == q)) && (shell || php || (operand ? (dash || !q.isNull()) && s[j].isUpper() : dash || !q.isNull() || s[j].isUpper()))) {
                const int end = q.isNull() ? e : e + 1;
                add(out, i, end, Meta);
                after = (q == u'\'' || (shell && !q.isNull()) ? InRawHeredoc : InHeredoc) | (wordHash(s.mid(j, e - j)) << 4);
                i = end;
                continue;
            }
            if (shell && rest.startsWith(u"<<<")) {
                add(out, i, i + 3, Operator);
                i += 3;
                continue;
            }
        }
        if ((L.has(Triple) && rest.startsWith(u"\"\"\"")) || (L.has(TripleSingle) && rest.startsWith(u"'''"))) {
            const int d = c == u'"' ? DTriple : DTripleSingle;
            const int e = findClose(s, i + 3, kDelims[d], esc);
            addString(L, s, i, e < 0 ? n : e, d, false, false, out, depth);
            if (e < 0)
                return InString | (d << 4);
            i = e;
            operand = true;
            continue;
        }
        if (c == u'`' && L.has(BacktickMulti | BacktickLine)) {
            const int e = L.has(RegexLit) ? templateEnd(s, i + 1) : findClose(s, i + 1, kDelims[DBacktick], esc && !L.has(TabIndent));
            addString(L, s, i, e < 0 ? n : e, DBacktick, L.has(TabIndent), false, out, depth);
            if (e < 0)
                return after ? after : L.has(BacktickMulti) ? InString : 0;
            i = e;
            operand = true;
            continue;
        }
        if (c == u'`' && L.has(BacktickDirective)) {
            int e = i + 1;
            while (e < n && identChar(s[e]))
                ++e;
            add(out, i, e, Meta);
            i = e;
            continue;
        }
        if (c == u'[' && L.has(LongBrackets) && i + 1 < n && (s[i + 1] == u'[' || s[i + 1] == u'=')) {
            int j = i + 1;
            while (j < n && s[j] == u'=')
                ++j;
            if (j < n && s[j] == u'[') {
                const QString close = u']' + QString(j - i - 1, u'=') + u']';
                const int e = findClose(s, j + 1, close, false);
                add(out, i, e < 0 ? n : e, String);
                if (e < 0)
                    return InString | (DLong << 4);
                i = e;
                operand = true;
                continue;
            }
        }
        if (c == u'\'' && L.has(NixStrings) && rest.startsWith(u"''")) {
            const int e = findClose(s, i + 2, kDelims[DNix], false);
            addString(L, s, i, e < 0 ? n : e, DNix, false, false, out, depth);
            if (e < 0)
                return InString | (DNix << 4);
            i = e;
            continue;
        }
        if (c == u'\'' && i > 0 && L.has(PostQuote) && (identChar(s[i - 1]) || QStringView(u")]}'.").contains(s[i - 1]))) {
            add(out, i, i + 1, Operator);
            ++i;
            continue;
        }
        if (c == u'\'' && L.has(CharQuotes)) {
            // 'a' and '\n' are characters; 'a with no closing quote is a lifetime.
            int e = -1;
            if (i + 1 < n && s[i + 1] == u'\\')
                e = scanString(s, i, u'\'', true);
            else if (i + 2 < n && s[i + 2] == u'\'')
                e = i + 3;
            else if (i + 3 < n && s[i + 1].isHighSurrogate() && s[i + 3] == u'\'')
                e = i + 4;
            if (e > 0) {
                addString(L, s, i, e, DSingle, false, false, out, depth);
            } else {
                e = i + 1;
                while (e < n && identChar(s[e]))
                    ++e;
                add(out, i, e, Meta);
            }
            i = e;
            operand = true;
            continue;
        }
        if (c == u'\'' && L.has(PrimeIdents) && !(i + 1 < n && s[i + 1] == u'\\') && !(i + 2 < n && s[i + 2] == u'\'')) {
            ++i;
            continue;
        }
        if (c == u'\'' && L.has(Jsx) && i > 0 && i + 1 < n && s[i - 1].isLetter() && s[i + 1].isLetter()) {
            ++i; // the apostrophe of a text between tags
            continue;
        }
        if (c == u'"' || (c == u'\'' && !L.has(NoSingleQuote))) {
            const int d = c == u'"' ? DDouble : DSingle;
            if (c == u'"' && L.has(QuoteComments)) {
                const int e = scanString(s, i, c, false);
                addComment(s, i, e < 0 ? n : e, out);
                i = e < 0 ? n : e;
                continue;
            }
            // A string that goes on: allowed, or with a backslash at the end.
            const bool raw = L.has(BacktickLine) && L.has(HashWordStart) && c == u'\'';
            const int e = scanString(s, i, c, esc && !raw);
            addString(L, s, i, e < 0 ? n : e, d, raw, false, out, depth);
            if (e < 0)
                return after ? after : (L.has(MultiStrings) || (esc && s.endsWith(u'\\'))) ? InString | (d << 4) : 0;
            i = e;
            operand = true;
            continue;
        }
        if (L.has(StringPrefix) && (c == u'@' || c == u'$')) {
            int q = i + 1;
            if (q < n && (s[q] == u'@' || s[q] == u'$') && s[q] != c)
                ++q;
            if (q < n && s[q] == u'"') {
                const bool raw = rest.left(q - i).contains(u'@') && !L.has(PrintfFmt);
                int e = scanString(s, q, u'"', !raw);
                if (e < 0)
                    e = n;
                addString(L, s, i, e, DDouble, raw && !rest.left(q - i).contains(u'$'), rest.left(q - i).contains(u'$'), out, depth);
                i = e;
                operand = true;
                continue;
            }
        }
        if (c.isDigit() || (c == u'.' && i + 1 < n && s[i + 1].isDigit() && !operand)) {
            int e = scanNumber(s, i, L.has(RawCpp));
            if (L.has(PostQuote) && e + 1 < n && s[e] == u'\'' && s[e + 1].isLetter()) { // 8'hFF
                ++e;
                while (e < n && identChar(s[e]))
                    ++e;
            }
            add(out, i, e, Number);
            i = e;
            operand = true;
            continue;
        }
        if (L.dotWords && c == u'.' && i + 1 < n && s[i + 1].isLetter()) {
            const int close = int(s.indexOf(u'.', i + 1));
            if (close > 0) {
                const bool constant = L.constants.contains(s.mid(i, close + 1 - i).toString().toLower());
                add(out, i, close + 1, constant ? Constant : Operator); // .true., .and.
                i = close + 1;
                continue;
            }
        }
        if (c == u'<' && L.has(Jsx) && i + 1 < n && (s[i + 1] == u'/' || (!operand && (s[i + 1].isLetter() || s[i + 1] == u'>')))) {
            int j = i + (s[i + 1] == u'/' ? 2 : 1), e = j;
            while (e < n && (identChar(s[e]) || s[e] == u'.' || s[e] == u'-' || s[e] == u':'))
                ++e;
            const QStringView then = s.mid(e);
            if (jsx && !then.startsWith(u',') && !then.startsWith(u" extends ") && !then.startsWith(u">(")) { // not <T>(x)
                closingTag = s[i + 1] == u'/';
                elements = qMin(63, elements + !closingTag);
                inTag = true;
                tagBraces = braces;
            }
            add(out, j, e, Tag);
            i = qMax(e, i + 1);
            operand = false;
            continue;
        }
        if (c == u'/' && L.has(RegexLit) && !operand && i + 1 < n && !s[i + 1].isSpace() && s[i + 1] != u'/' && s[i + 1] != u'>') {
            bool set = false;
            int e = -1;
            for (int j = i + 1; j < n; ++j) {
                if (s[j] == u'\\')
                    ++j;
                else if (s[j] == u'[')
                    set = true;
                else if (s[j] == u']')
                    set = false;
                else if (s[j] == u'/' && !set) {
                    e = j + 1;
                    break;
                }
            }
            if (e > 0) {
                while (e < n && s[e].isLetter())
                    ++e;
                add(out, i, e, Meta);
                i = e;
                operand = true;
                continue;
            }
        }
        if (c == u'%' && L.has(ColonSyms) && L.has(Pod) && !operand && i + 1 < n) { // %w[a b]
            const int j = i + (QStringView(u"wWiIqQr").contains(s[i + 1]) ? 2 : 1);
            if (j < n && QStringView(u"[({<|").contains(s[j])) {
                const int close = matching(s, j, n);
                const int e = close < 0 ? n : close + 1;
                add(out, i, e, String);
                i = e;
                operand = true;
                continue;
            }
        }
        if (c == u'~' && L.has(ColonSyms) && i + 2 < n && s[i + 1].isLetter() && QStringView(u"/[({<|\"'").contains(s[i + 2])) { // ~r/…/
            const int close = matching(s, i + 2, n);
            const int e = close < 0 ? n : close + 1;
            add(out, i, e, Meta);
            i = e;
            operand = true;
            continue;
        }
        if (L.has(DollarVars) && c == u'$' && i + 1 < n) {
            int e = i + 1;
            if (s[e] == u'{') {
                const int close = matching(s, e, n);
                e = close < 0 ? n : close + 1;
            } else if (s[e] == u'(' && L.has(BacktickLine)) { // $(command): what is inside is code
                add(out, i, i + 1, Variable);
                ++i;
                operand = false;
                continue;
            } else if (identStart(s[e])) {
                while (e < n && identChar(s[e]))
                    ++e;
            } else if (s[e].isDigit() || QStringView(u"@#?*!$-&").contains(s[e])) {
                ++e;
            }
            if (e > i + 1) {
                add(out, i, e, Variable);
                i = e;
                operand = true;
                continue;
            }
        }
        if (L.has(PercentVars) && c == u'%' && i + 1 < n) {
            int e = -1;
            if (s[i + 1] == u'%' && i + 2 < n && identChar(s[i + 2])) {
                e = i + 3;
            } else if (s[i + 1].isDigit() || s[i + 1] == u'~') {
                e = i + 2;
                while (e < n && s[e].isLetterOrNumber())
                    ++e;
            } else {
                const int close = int(s.indexOf(u'%', i + 1));
                if (close > i + 1 && !s.mid(i + 1, close - i - 1).contains(u' '))
                    e = close + 1;
            }
            if (e > 0) {
                add(out, i, e, Variable);
                i = e;
                continue;
            }
        }
        if ((c == u'@' && L.has(AtVars)) || (c == u'%' && L.has(PercentWords)) || (c == u'?' && L.has(QuestionVars))) {
            int e = i + 1;
            if (c == u'@' && e < n && s[e] == u'@')
                ++e;
            if (!operand && e < n && (identStart(s[e]) || (c == u'%' && L.has(Labels | StarComment)))) {
                while (e < n && identChar(s[e]))
                    ++e;
                if (e > i + 1) {
                    add(out, i, e, Variable);
                    i = e;
                    operand = true;
                    continue;
                }
            }
        }
        if (L.has(ColonSyms | LispLike) && c == u':' && i + 1 < n && (identStart(s[i + 1]) || s[i + 1] == u'"')
            && (i == 0 || (s[i - 1] != u':' && !identChar(s[i - 1]) && s[i - 1] != u')'))) {
            int e = s[i + 1] == u'"' ? scanString(s, i + 1, u'"', true) : i + 1;
            if (e < 0)
                e = n;
            while (e < n && (identChar(s[e]) || (L.has(LispLike) && (s[e] == u'-' || s[e] == u'/'))))
                ++e;
            add(out, i, e, Constant);
            i = e;
            operand = true;
            continue;
        }
        if (L.has(Annotations) && c == u'@' && i + 1 < n && identStart(s[i + 1])) {
            int e = i + 1;
            while (e < n && (identChar(s[e]) || (s[e] == u'.' && e + 1 < n && identChar(s[e + 1]))))
                ++e;
            add(out, i, e, Meta);
            i = e;
            continue;
        }
        if (L.has(LispLike)) {
            static const QStringView stops = u" \t()[]{}\"';,`";
            if (c == u'#' && i + 2 < n && s[i + 1] == u'\\') { // #\a
                int e = i + 3;
                while (e < n && !stops.contains(s[e]))
                    ++e;
                add(out, i, e, String);
                i = e;
                continue;
            }
            if (!stops.contains(c)) {
                int e = i + 1;
                while (e < n && !stops.contains(s[e]))
                    ++e;
                const QString w = s.mid(i, e - i).toString();
                int j = i - 1;
                while (j >= 0 && s[j].isSpace())
                    --j;
                const bool head = j >= 0 && s[j] == u'(' && !(j > 0 && (s[j - 1] == u'\'' || s[j - 1] == u'('));
                bool number = false;
                (void)w.toDouble(&number);
                Kind k = Plain;
                if (number)
                    k = Number;
                else if (L.keywords.contains(w))
                    k = Keyword;
                else if (L.constants.contains(w))
                    k = Constant;
                else if (L.types.contains(w))
                    k = Type;
                else if (decl || head || L.builtins.contains(w))
                    k = Function;
                decl = k == Keyword && (w.startsWith(u"def") || w == u"fn" || w == u"func") ? 1 : 0;
                add(out, i, e, k);
                i = e;
                continue;
            }
            decl = 0;
            ++i;
            continue;
        }
        const bool dashWord = L.has(DashIdents) && c == u'-' && i + 1 < n && s[i + 1].isLetter()
            && (i == 0 || s[i - 1].isSpace() || s[i - 1] == u'(');
        if (identStart(c) || dashWord || (c == u'#' && L.has(ParenInterp) && i + 1 < n && s[i + 1].isLetter())) {
            int e = i + 1;
            while (e < n
                   && (identChar(s[e]) || (s[e] == u'\'' && L.has(PrimeIdents))
                       || (s[e] == u'-' && L.has(DashIdents) && e + 1 < n && s[e + 1].isLetter())))
                ++e;
            if (e < n && (s[e] == u'!' || s[e] == u'?') && L.has(ColonSyms) && !(e + 1 < n && s[e + 1] == u'='))
                ++e; // save!, empty?
            const QStringView w = s.mid(i, e - i);
            if (c == u'#') {
                add(out, i, e, Meta); // #if, #available
                i = e;
                continue;
            }
            if (L.has(StringPrefix) && e < n && (s[e] == u'"' || s[e] == u'\'') && w.size() <= 3) {
                bool prefix = true;
                for (QChar p : w)
                    prefix &= QStringView(u"rRbBfFuUL8cs").contains(p);
                if (prefix || w == u"R") {
                    const bool raw = w.contains(u'r', Qt::CaseInsensitive), format = w.contains(u'f', Qt::CaseInsensitive) || w == u"s";
                    if (L.has(RawCpp) && w.endsWith(u'R')) {
                        const int open = int(s.indexOf(u'(', e));
                        const QString close = open < 0 ? QString() : u')' + s.mid(e + 1, open - e - 1).toString() + u'"';
                        const int se = open < 0 ? n : findClose(s, open + 1, close, false);
                        add(out, i, se < 0 ? n : se, String);
                        if (se < 0)
                            return close.size() == 2 ? InString | (DRaw << 4) : 0;
                        i = se;
                        continue;
                    }
                    const QStringView tail = s.mid(e);
                    if (L.has(Triple) && (tail.startsWith(u"\"\"\"") || tail.startsWith(u"'''"))) {
                        const int d = s[e] == u'"' ? DTriple : DTripleSingle;
                        const int se = findClose(s, e + 3, kDelims[d], !raw);
                        add(out, i, e, Meta);
                        addString(L, s, e, se < 0 ? n : se, d, raw && !format, format, out, depth);
                        if (se < 0)
                            return InString | (d << 4);
                        i = se;
                        operand = true;
                        continue;
                    }
                    int se = scanString(s, e, s[e], esc && !raw);
                    if (se < 0 && L.has(MultiStrings) && s[e] == u'"') {
                        addString(L, s, i, n, DDouble, raw, format, out, depth);
                        return InString | (DDouble << 4);
                    }
                    if (se < 0)
                        se = n;
                    addString(L, s, i, se, s[e] == u'"' ? DDouble : DSingle, raw && !format, format, out, depth);
                    i = se;
                    operand = true;
                    continue;
                }
            }
            if (L.has(PerlQuotes) && e < n && !identChar(s[e]) && !QStringView(u",;=)").contains(s[e]) && !operand
                && (w == u"q" || w == u"qq" || w == u"qw" || w == u"qr" || w == u"m" || w == u"s" || w == u"tr" || w == u"y")) {
                int open = e;
                while (open < n && s[open].isSpace())
                    ++open;
                if (open < n && (open == e || QStringView(u"({[").contains(s[open]))) {
                    int close = matching(s, open, n);
                    if (close > 0 && (w == u"s" || w == u"tr" || w == u"y")) {
                        const bool pair = QStringView(u"({[<").contains(s[open]);
                        int again = pair ? close + 1 : close;
                        while (pair && again < n && s[again].isSpace())
                            ++again;
                        if (again < n)
                            close = matching(s, again, n);
                    }
                    int end = close < 0 ? n : close + 1;
                    while (end < n && s[end].isLetter() && w[0] != u'q')
                        ++end;
                    add(out, i, end, w[0] == u'q' && w != u"qr" ? String : Meta);
                    i = end;
                    operand = true;
                    continue;
                }
            }
            if (L.has(ColonVars) && w.size() == 1 && e + 1 < n && s[e] == u':' && identStart(s[e + 1])) { // g:name
                while (e + 1 < n && identChar(s[e + 1]))
                    ++e;
                ++e;
                const QString v = s.mid(i, e - i).toString();
                add(out, i, e, L.constants.contains(v) ? Constant : Variable);
                i = e;
                operand = true;
                continue;
            }
            const QString key = L.has(NoCase) ? w.toString().toLower() : w.toString();
            const bool member = i > 0 && s[i - 1] == u'.' && !(i > 1 && s[i - 2] == u'.') && key != u"class" && key != u"await";
            int j = e;
            while (j < n && s[j] == u' ')
                ++j;
            const QChar next = j < n ? s[j] : QChar();
            const QChar next2 = j + 1 < n ? s[j + 1] : QChar();
            Kind k = Plain;
            int nextDecl = 0;
            if (dashWord) {
                k = Operator; // PowerShell -eq, -Force
            } else if (L.has(ColonSyms) && e < n && s[e] == u':' && !(e + 1 < n && s[e + 1] == u':') && !(e + 1 < n && identChar(s[e + 1]))) {
                k = Constant; // key: value
            } else if (L.has(KeyColon) && next == u':' && next2 != u':' && (first || !L.has(FirstWord))) {
                k = Attribute;
            } else if (L.has(KeyEquals) && next == u'=' && next2 != u'=' && next2 != u'~') {
                k = Attribute;
            } else if (L.has(Jsx) && e < n && s[e] == u'=' && e + 1 < n && (s[e + 1] == u'"' || s[e + 1] == u'{') && !member) {
                k = Attribute; // className="…"
            } else if (member) {
                k = next == u'(' ? Function : (L.has(PascalTypes) && w[0].isUpper() && hasLower(w)) ? Type : Plain;
            } else if (decl == 1 && !L.keywords.contains(key)) {
                k = Function;
            } else if (L.keywords.contains(key)) {
                k = Keyword;
                nextDecl = fnDecl.contains(key) ? 1 : typeDecl.contains(key) ? 2 : 0;
            } else if (L.types.contains(key)) {
                k = Type;
            } else if (L.constants.contains(key)) {
                k = Constant;
            } else if (decl == 2) {
                k = Type;
            } else if (next == u'(') {
                k = Function;
            } else if (L.has(HashAttr) && L.has(CharQuotes) && next == u'!' && next2 != u'=') {
                k = Meta; // println!
                e = j + 1;
            } else if (L.builtins.contains(key)) {
                k = Function;
            } else if (L.has(DashIdents) && w.contains(u'-')) {
                k = Function; // Get-ChildItem
            } else if (L.has(PascalTypes) && w[0].isUpper() && hasLower(w)) {
                k = Type;
            } else if (w.size() > 1 && isAllCaps(w) && !L.has(NoCase)) {
                k = Constant;
            }
            operand = k != Keyword && k != Operator;
            decl = nextDecl;
            add(out, i, e, k);
            i = e;
            continue;
        }
        // "func (r *Type) Name": the name of a Go method comes after its receiver.
        if (decl == 1 && c == u'(' && L.id == u"go") {
            const int close = matching(s, i, n);
            if (close > 0) {
                Out inner;
                scanGeneric(L, s.mid(i + 1, close - i - 1), 0, &inner, depth + 1);
                for (const Span &sp : std::as_const(inner))
                    out->append({sp.start + i + 1, sp.length, sp.kind});
                i = close + 1;
                continue;
            }
        }
        decl = 0;
        operand = c == u')' || c == u']' || c == u'}';
        if (isOperator(c))
            add(out, i, i + 1, Operator);
        ++i;
    }
    if (jsx && !after && !stop && backToText.isEmpty() && (inTag || (elementText && elements)))
        return InJsx | (elements << 4) | (int(inTag) << 10);
    return after;
}

// --- HTML / XML ------------------------------------------------------------------

// State between lines, in 15 bits: what is open in the low three; then, inside
// the tag that opens a <script> or a <style>, which language follows (2); and
// inside one of them, that language in the top two with its own state below.
enum { MText, MComment, MTag, MDouble, MSingle, MCdata, MTplComment, MTplCode };
enum { EmbedNone, EmbedJs, EmbedCss, EmbedTs };

int embedLang(int embed)
{
    static const int js = byId(u"javascript"), css = byId(u"scss"), ts = byId(u"typescript");
    return embed == EmbedJs ? js : embed == EmbedCss ? css : embed == EmbedTs ? ts : -1;
}

int scanLine(const Lang &L, QStringView s, int state, Out *out);

void appendShifted(Out *out, const Out &from, int by)
{
    for (const Span &sp : from)
        out->append({sp.start + by, sp.length, sp.kind});
}

// The code of a template: {{ value }}, {% if %}, <% code %>.
const Lang &templateLang(const Lang &L)
{
    static const int ruby = byId(u"ruby"), python = byId(u"python"), js = byId(u"javascript"), php = byId(u"php");
    return langs()[L.id == u"erb" ? ruby : L.id == u"jinja" ? python : L.id == u"blade" ? php : js];
}

int scanMarkup(const Lang &L, QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    const bool html = !L.keywords.isEmpty();
    int i = 0;
    int embed = (state >> 13) & 3;
    int inner = embed ? state & 0x1fff : 0;
    int pending = embed ? 0 : (state >> 3) & 3;
    int m = embed ? int(MText) : state & 7;
    auto pack = [&] { return embed ? (embed << 13) | (inner & 0x1fff) : m | (pending << 3); };
    auto code = [&](int a, int b) {
        if (b <= a)
            return;
        out->append({a, b - a, Plain});
        Out in;
        scanGeneric(templateLang(L), s.mid(a, b - a), 0, &in, 1);
        appendShifted(out, in, a);
    };
    if (n == 0 && embed)
        inner = scanLine(langs()[embedLang(embed)], s, inner, out);
    while (i < n) {
        if (embed) {
            const QStringView close = embed == EmbedCss ? u"</style" : u"</script";
            const int e = int(s.indexOf(close, i, Qt::CaseInsensitive));
            const int end = e < 0 ? n : e;
            Out in;
            inner = scanLine(langs()[embedLang(embed)], s.mid(i, end - i), inner, &in);
            appendShifted(out, in, i);
            i = end;
            if (e < 0)
                return pack();
            embed = inner = 0;
            m = MText;
        }
        // A template may stand anywhere: in the text, in a tag, in a value.
        const QStringView rest = s.mid(i);
        if (L.has(Templates) && m != MComment && m != MTplComment && m != MTplCode && m != MCdata) {
            const QStringView open = rest.startsWith(u"{{") ? u"{{" : rest.startsWith(u"{%") ? u"{%" : rest.startsWith(u"<%") ? u"<%" : u"";
            if (!open.isEmpty() && !(!L.blockOpen.isEmpty() && rest.startsWith(L.blockOpen[0]))) {
                const QStringView close = open == u"{{" ? u"}}" : open == u"{%" ? u"%}" : u"%>";
                int a = i + 2;
                while (a < n && QStringView(u"{=-!@#/^&>").contains(s[a]) && a < i + 4)
                    ++a;
                if (rest.startsWith(u"<%--")) {
                    const int e = findClose(s, i + 4, u"--%>", false);
                    addComment(s, i, e < 0 ? n : e, out);
                    i = e < 0 ? n : e;
                    continue;
                }
                const int e = findClose(s, a, close, false);
                add(out, i, a, Meta);
                if (e < 0) {
                    code(a, n);
                    if (open == u"<%" && m == MText) {
                        m = MTplCode;
                        return pack();
                    }
                    i = n;
                    continue;
                }
                code(a, e - 2);
                add(out, e - 2, e, Meta);
                i = e;
                continue;
            }
        }
        switch (m) {
        case MTplCode: {
            const int e = findClose(s, i, u"%>", false);
            code(i, e < 0 ? n : e - 2);
            if (e < 0)
                return pack();
            add(out, e - 2, e, Meta);
            i = e;
            m = MText;
            break;
        }
        case MTplComment:
        case MComment:
        case MCdata: {
            const int e = findClose(s, i, m == MComment ? u"-->" : m == MCdata ? u"]]>" : QStringView(L.blockClose[0]), false);
            if (m == MCdata)
                add(out, i, e < 0 ? n : e, String);
            else
                addComment(s, i, e < 0 ? n : e, out);
            if (e < 0)
                return pack();
            i = e;
            m = MText;
            break;
        }
        case MDouble:
        case MSingle: {
            const int e = int(s.indexOf(m == MDouble ? u'"' : u'\'', i));
            int stop = e < 0 ? n : e + 1;
            if (L.has(Templates)) // up to a template in the middle of the value
                for (const QStringView t : {QStringView(u"{{"), QStringView(u"{%"), QStringView(u"<%")})
                    if (const int at = int(s.indexOf(t, i)); at > i && at < stop)
                        stop = at;
            add(out, i, stop, String);
            i = stop;
            if (e >= 0 && stop == e + 1)
                m = MTag;
            break;
        }
        case MTag: {
            const QChar c = s[i];
            if (c.isSpace() || c == u'=') {
                ++i;
            } else if (c == u'>') {
                ++i;
                m = MText;
                embed = pending;
                pending = inner = 0;
            } else if ((c == u'/' || c == u'?') && i + 1 < n && s[i + 1] == u'>') {
                i += 2;
                m = MText;
                pending = 0;
            } else if (c == u'"' || c == u'\'') {
                const int e = int(s.indexOf(c, i + 1));
                const QStringView value = s.mid(i + 1, (e < 0 ? n : e) - i - 1);
                if (pending == EmbedJs && (value == u"ts" || value == u"tsx" || value == u"typescript"))
                    pending = EmbedTs;
                else if (pending == EmbedJs && value.startsWith(u"text/") && !value.contains(u"script"))
                    pending = EmbedNone; // a template kept in a <script>
                add(out, i, i + 1, String);
                ++i;
                m = c == u'"' ? MDouble : MSingle;
            } else if (c == u'{' && L.has(BraceTemplates)) {
                const int close = matching(s, i, n);
                add(out, i, i + 1, Meta);
                code(i + 1, close < 0 ? n : close);
                if (close > 0)
                    add(out, close, close + 1, Meta);
                i = close < 0 ? n : close + 1;
            } else {
                int e = i;
                while (e < n && !s[e].isSpace() && !QStringView(u"=>/\"'").contains(s[e]) && !(e > i && s[e] == u'<'))
                    ++e;
                if (e == i)
                    e = i + 1;
                add(out, i, e, Attribute);
                i = e;
            }
            break;
        }
        default: {
            const QChar c = s[i];
            if (L.has(Templates) && !L.blockOpen.isEmpty() && L.blockOpen[0] != u"<!--" && rest.startsWith(L.blockOpen[0])) {
                const int e = findClose(s, i + int(L.blockOpen[0].size()), L.blockClose[0], false);
                addComment(s, i, e < 0 ? n : e, out);
                if (e < 0) {
                    m = MTplComment;
                    return pack();
                }
                i = e;
            } else if (c == u'&') {
                int e = i + 1;
                while (e < n && e - i < 12 && (s[e].isLetterOrNumber() || s[e] == u'#'))
                    ++e;
                if (e < n && s[e] == u';') {
                    add(out, i, e + 1, Constant);
                    i = e + 1;
                } else {
                    ++i;
                }
            } else if (c == u'@' && L.has(AtDirectives) && i + 1 < n && s[i + 1].isLetter() && (i == 0 || !identChar(s[i - 1]))) {
                int e = i + 1;
                while (e < n && (identChar(s[e]) || (s[e] == u'.' && e + 1 < n && identChar(s[e + 1]))))
                    ++e;
                add(out, i, e, Keyword);
                if (e < n && s[e] == u'(') {
                    const int close = matching(s, e, n);
                    code(e + 1, close < 0 ? n : close);
                    e = close < 0 ? n : close + 1;
                }
                i = e;
            } else if (c == u'{' && L.has(BraceTemplates)) {
                const int close = matching(s, i, n);
                int a = i + 1;
                if (a < n && QStringView(u"#:/@").contains(s[a])) {
                    while (a < n && !s[a].isSpace() && s[a] != u'}')
                        ++a;
                    add(out, i, a, Keyword);
                } else {
                    add(out, i, a, Meta);
                }
                code(a, close < 0 ? n : close);
                if (close > 0)
                    add(out, close, close + 1, Meta);
                i = close < 0 ? n : close + 1;
            } else if (c == u'<') {
                if (rest.startsWith(u"<!--")) {
                    const int e = findClose(s, i + 4, u"-->", false);
                    addComment(s, i, e < 0 ? n : e, out);
                    if (e < 0) {
                        m = MComment;
                        return pack();
                    }
                    i = e;
                } else if (rest.startsWith(u"<![CDATA[")) {
                    add(out, i, i + 9, Meta);
                    i += 9;
                    m = MCdata;
                } else if (rest.startsWith(u"<!") || rest.startsWith(u"<?")) {
                    int j = i + 2;
                    while (j < n && identChar(s[j]))
                        ++j;
                    add(out, i, j, Meta);
                    i = j;
                    m = MTag;
                } else {
                    int j = i + 1;
                    const bool closing = j < n && s[j] == u'/';
                    if (closing)
                        ++j;
                    if (j < n && identStart(s[j])) {
                        int e = j;
                        while (e < n && (identChar(s[e]) || s[e] == u':' || s[e] == u'-' || s[e] == u'.'))
                            ++e;
                        add(out, j, e, Tag);
                        const QStringView tag = s.mid(j, e - j);
                        pending = closing || !(html || L.id == u"xml") ? 0
                            : tag.compare(u"style", html ? Qt::CaseInsensitive : Qt::CaseSensitive) == 0 ? int(EmbedCss)
                            : html && tag.compare(u"script", Qt::CaseInsensitive) == 0 ? int(EmbedJs) : 0;
                        i = e;
                        m = MTag;
                    } else {
                        ++i;
                    }
                }
            } else {
                ++i;
            }
        }
        }
    }
    return pack();
}

// PHP lives inside a page: outside <?php … ?> the text is HTML (bit 15).
constexpr int kPhpHtml = 0x8000;

int scanPhp(const Lang &L, QStringView s, int state, Out *out)
{
    static const int html = byId(u"html");
    const int n = int(s.size());
    bool page = state & kPhpHtml;
    int markup = page ? state & 0x7fff : 0, code = page ? 0 : state;
    int i = 0;
    do {
        Out in;
        if (page) {
            int open = i;
            while (open < n && !(s.mid(open).startsWith(u"<?") && !s.mid(open).startsWith(u"<?xml")))
                ++open;
            markup = scanMarkup(langs()[html], s.mid(i, open - i), markup, &in);
            appendShifted(out, in, i);
            i = open;
            if (i < n) {
                page = false;
                code = 0;
            }
        } else {
            int stop = -1;
            code = scanGeneric(L, s.mid(i), code, &in, 0, &stop);
            appendShifted(out, in, i);
            if (stop < 0)
                break;
            i += stop;
            page = true;
        }
    } while (i < n);
    return page ? kPhpHtml | markup : code;
}

// --- CSS, SCSS, Less -------------------------------------------------------------

int scanCss(const Lang &L, QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    int depth = (state >> 4) & 0xf;
    bool comment = state & 1;
    bool value = false, property = false;
    // A "{" later on the line means a selector, not a declaration.
    const bool selectorLine = s.contains(u'{');
    // Without braces the indentation says what is inside a rule.
    if (L.id == u"sass" || (L.id == u"stylus" && !selectorLine))
        depth = n > 0 && s[0].isSpace() ? 1 : 0;
    int i = 0;
    while (i < n) {
        if (comment) {
            const int e = findClose(s, i, u"*/", false);
            if (e < 0) {
                addComment(s, i, n, out);
                return 1 | (depth << 4);
            }
            addComment(s, i, e, out);
            i = e;
            comment = false;
            continue;
        }
        const QChar c = s[i];
        const QStringView rest = s.mid(i);
        if (c.isSpace()) {
            ++i;
        } else if (rest.startsWith(u"/*")) {
            comment = true;
            add(out, i, i + 2, Comment);
            i += 2;
        } else if (rest.startsWith(u"//") && L.has(SlashComments) && !(i > 0 && s[i - 1] == u':')) {
            addComment(s, i, n, out);
            break;
        } else if (rest.startsWith(u"url(") && !(i > 0 && identChar(s[i - 1])) && !rest.mid(4).trimmed().startsWith(u'"')
                   && !rest.mid(4).trimmed().startsWith(u'\'')) {
            const int close = int(s.indexOf(u')', i));
            add(out, i, i + 3, Function);
            add(out, i + 4, close < 0 ? n : close, String);
            i = close < 0 ? n : close + 1;
        } else if (c == u'"' || c == u'\'') {
            int e = scanString(s, i, c, true);
            if (e < 0)
                e = n;
            add(out, i, e, String);
            i = e;
        } else if (c == u'{' || c == u'}' || c == u';') {
            if (c == u'{')
                depth = qMin(15, depth + 1);
            else if (c == u'}')
                depth = qMax(0, depth - 1);
            value = property = false;
            ++i;
        } else if (c == u'@' || c == u'!') {
            int e = i + 1;
            while (e < n && (identChar(s[e]) || s[e] == u'-'))
                ++e;
            add(out, i, e, Keyword);
            i = e;
        } else if (c == u'$' || (c == u'-' && i + 1 < n && s[i + 1] == u'-')) {
            int e = i + (c == u'$' ? 1 : 2);
            while (e < n && (identChar(s[e]) || s[e] == u'-'))
                ++e;
            add(out, i, e, Variable);
            property = !value;
            i = e;
        } else if (c == u'#') {
            int e = i + 1;
            while (e < n && (identChar(s[e]) || s[e] == u'-'))
                ++e;
            add(out, i, e, value ? Number : Type);
            i = e;
        } else if (c.isDigit() || ((c == u'.' || c == u'-' || c == u'+') && i + 1 < n && s[i + 1].isDigit() && value)) {
            int e = i + 1;
            while (e < n && (s[e].isDigit() || s[e] == u'.'))
                ++e;
            while (e < n && (s[e].isLetter() || s[e] == u'%'))
                ++e;
            add(out, i, e, Number);
            i = e;
        } else if (c == u'.' && !value && i + 1 < n && (identStart(s[i + 1]) || s[i + 1] == u'-')) {
            int e = i + 1;
            while (e < n && (identChar(s[e]) || s[e] == u'-'))
                ++e;
            add(out, i, e, Type);
            i = e;
        } else if (c == u':') {
            if (property && !value) {
                value = true;
                ++i;
                continue;
            }
            int e = i + 1;
            if (e < n && s[e] == u':')
                ++e;
            const int st = e;
            while (e < n && (identChar(s[e]) || s[e] == u'-'))
                ++e;
            add(out, i, e > st ? e : i + 1, e > st ? Meta : Plain);
            i = qMax(e, i + 1);
        } else if (identStart(c) || c == u'-') {
            int e = i + 1;
            while (e < n && (identChar(s[e]) || s[e] == u'-'))
                ++e;
            int j = e;
            while (j < n && s[j] == u' ')
                ++j;
            Kind k = Plain;
            if (j < n && s[j] == u'(') {
                k = Function;
            } else if (value) {
                k = L.types.contains(s.mid(i, e - i).toString()) ? Constant : Plain;
            } else if (depth > 0 && j < n && s[j] == u':' && !selectorLine) {
                k = Attribute;
                property = true;
            } else {
                k = Tag;
            }
            add(out, i, e, k);
            i = e;
        } else {
            ++i;
        }
    }
    return (comment ? 1 : 0) | (depth << 4);
}

// --- JSON ------------------------------------------------------------------------

int scanJson(QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    int i = 0;
    if (state == InComment) {
        const int e = findClose(s, 0, u"*/", false);
        if (e < 0) {
            add(out, 0, n, Comment);
            return InComment;
        }
        add(out, 0, e, Comment);
        i = e;
    }
    while (i < n) {
        const QChar c = s[i];
        const QStringView rest = s.mid(i);
        if (rest.startsWith(u"//")) {
            add(out, i, n, Comment);
            break;
        }
        if (rest.startsWith(u"/*")) {
            const int e = findClose(s, i + 2, u"*/", false);
            if (e < 0) {
                add(out, i, n, Comment);
                return InComment;
            }
            add(out, i, e, Comment);
            i = e;
        } else if (c == u'"' || c == u'\'') {
            int e = scanString(s, i, c, true);
            if (e < 0)
                e = n;
            int j = e;
            while (j < n && s[j].isSpace())
                ++j;
            add(out, i, e, j < n && s[j] == u':' ? Attribute : String);
            i = e;
        } else if (c.isDigit() || (c == u'-' && i + 1 < n && s[i + 1].isDigit())) {
            const int e = scanNumber(s, c == u'-' ? i + 1 : i);
            add(out, i, e, Number);
            i = e;
        } else if (identStart(c)) {
            int e = i + 1;
            while (e < n && identChar(s[e]))
                ++e;
            const QStringView w = s.mid(i, e - i);
            add(out, i, e, (w == u"true" || w == u"false" || w == u"null") ? Constant : Plain);
            i = e;
        } else {
            ++i;
        }
    }
    return 0;
}

// --- YAML and INI / TOML ---------------------------------------------------------

bool isNumberWord(QStringView v)
{
    bool ok = false;
    (void)v.toDouble(&ok);
    if (!ok)
        (void)v.toLongLong(&ok, 0);
    return ok;
}

bool isConstantWord(QStringView v)
{
    static const QSet<QString> words = {
        QStringLiteral("true"), QStringLiteral("false"), QStringLiteral("yes"), QStringLiteral("no"),
        QStringLiteral("on"), QStringLiteral("off"), QStringLiteral("null"), QStringLiteral("~"),
        QStringLiteral("none"), QStringLiteral("nan"), QStringLiteral("inf")};
    return words.contains(v.toString().toLower());
}

// Scalar values after a key: strings, numbers, constants and trailing comments.
void scanValue(QStringView s, int i, Out *out, bool yaml, bool bareStrings)
{
    const int n = int(s.size());
    while (i < n) {
        const QChar c = s[i];
        if (c.isSpace() || QStringView(u"[]{},=").contains(c)) {
            ++i;
            continue;
        }
        if ((c == u'#' || (!yaml && c == u';')) && (i == 0 || s[i - 1].isSpace())) {
            addComment(s, i, n, out);
            return;
        }
        if (c == u'"' || c == u'\'') {
            int e = scanString(s, i, c, c == u'"');
            if (e < 0)
                e = n;
            int k = e;
            while (k < n && s[k] == u' ')
                ++k;
            const bool key = k < n && s[k] == (yaml ? u':' : u'=') && s.left(i).contains(u'{');
            add(out, i, e, key ? Attribute : String);
            i = e;
            continue;
        }
        if (yaml && c == u'$' && i + 2 < n && s[i + 1] == u'{') { // ${{ github.ref }}
            const int close = matching(s, i + 1, n);
            add(out, i, close < 0 ? n : close + 1, Variable);
            i = close < 0 ? n : close + 1;
            continue;
        }
        if (yaml && (c == u'&' || c == u'*' || c == u'!') && i + 1 < n && !s[i + 1].isSpace()) {
            int e = i + 1;
            while (e < n && !s[e].isSpace())
                ++e;
            add(out, i, e, c == u'!' ? Meta : Variable);
            i = e;
            continue;
        }
        if (yaml && (c == u'|' || c == u'>')) {
            add(out, i, i + 1, Operator);
            ++i;
            continue;
        }
        const bool flow = !yaml || s.left(i).contains(u'{') || s.left(i).contains(u'[');
        int e = i;
        while (e < n && !(e > i && s[e] == u'#' && s[e - 1].isSpace()) && !(flow && QStringView(u",]}=").contains(s[e]))
               && !(yaml && s[e] == u'$' && e + 1 < n && s[e + 1] == u'{') && !(flow && yaml && s[e] == u':' && e + 1 < n && s[e + 1] == u' ')
               && !(!yaml && s[e].isSpace()))
            ++e;
        int t = e;
        while (t > i && s[t - 1].isSpace())
            --t;
        const QStringView v = s.mid(i, t - i);
        // 2024-01-02T10:00
        const bool date = v.size() >= 10 && v[4] == u'-' && v[7] == u'-' && v[0].isDigit() && v[3].isDigit() && v[5].isDigit() && v[9].isDigit();
        int k = e;
        while (k < n && s[k] == u' ')
            ++k;
        const bool key = flow && k < n && s[k] == (yaml ? u':' : u'=') && s.left(i).contains(u'{');
        add(out, i, t, key ? Attribute : date || isNumberWord(v) ? Number : isConstantWord(v) ? Constant : bareStrings ? String : Plain);
        i = qMax(e, i + 1);
    }
}

// state: 1 and the indentation (plus one) of the key whose block of text goes on.
int scanYaml(QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    int indent = 0;
    while (indent < n && s[indent].isSpace())
        ++indent;
    if (state & 1) {
        if (indent == n)
            return state;
        if (indent >= (state >> 1)) {
            add(out, 0, n, String);
            return state;
        }
    }
    if (s.startsWith(u"---") || s.startsWith(u"...") || (n > 0 && s[0] == u'%')) {
        add(out, 0, n, Meta);
        return 0;
    }
    int i = indent;
    int parent = indent;
    while (i < n && s[i] == u'-' && (i + 1 == n || s[i + 1] == u' ')) {
        add(out, i, i + 1, Operator);
        parent = i;
        ++i;
        while (i < n && s[i].isSpace())
            ++i;
    }
    if (i < n && s[i] == u'#') {
        addComment(s, i, n, out);
        return 0;
    }
    int keyEnd = -1;
    if (i < n && (s[i] == u'"' || s[i] == u'\'')) {
        const int e = scanString(s, i, s[i], s[i] == u'"');
        if (e > 0 && e < n && s[e] == u':')
            keyEnd = e;
    } else {
        for (int j = i; j < n; ++j) {
            if ((s[j] == u'#' && j > 0 && s[j - 1].isSpace()) || (j == i && QStringView(u"[]{}\"'|>&*!").contains(s[j])))
                break;
            if (s[j] == u':' && (j + 1 == n || s[j + 1].isSpace())) {
                keyEnd = j;
                break;
            }
        }
    }
    if (keyEnd > i) {
        parent = i;
        add(out, i, keyEnd, Attribute);
        add(out, keyEnd, keyEnd + 1, Operator);
        i = keyEnd + 1;
    }
    scanValue(s, i, out, true, true);
    // "key: |" or "- >-": the lines below, further in, are text.
    const QStringView value = s.mid(i).trimmed();
    if (!value.isEmpty() && (value[0] == u'|' || value[0] == u'>')) {
        int k = 1;
        while (k < value.size() && QStringView(u"+-0123456789").contains(value[k]))
            ++k;
        if (k == value.size() || value.mid(k).trimmed().startsWith(u'#'))
            return 1 | (qMin(parent + 1, 4000) << 1);
    }
    return 0;
}

int scanIni(const Lang &L, QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    int i = 0;
    if ((state & 0xf) == InString) { // a TOML """text"""
        const int e = findClose(s, 0, kDelims[(state >> 4) & 7], true);
        add(out, 0, e < 0 ? n : e, String);
        if (e < 0)
            return state;
        scanValue(s, e, out, false, false);
        return 0;
    }
    while (i < n && s[i].isSpace())
        ++i;
    if (i == n)
        return 0;
    if (s[i] == u';' || s[i] == u'#' || (s[i] == u'!' && L.id == u"ini")) {
        addComment(s, i, n, out);
        return 0;
    }
    if (s[i] == u'[') {
        const int close = int(s.lastIndexOf(u']'));
        const int e = close < i ? n : close + 1;
        const QStringView inside = s.mid(i, e - i);
        if (!inside.contains(u',') && !inside.contains(u'=')) {
            add(out, i, e, Type);
            scanValue(s, e, out, false, false);
            return 0;
        }
        scanValue(s, i, out, false, false);
        return 0;
    }
    const bool quoted = s[i] == u'"' || s[i] == u'\'';
    const int from = quoted ? qMax(i, scanString(s, i, s[i], true)) : i;
    int eq = int(s.indexOf(u'=', from));
    const int colon = L.id == u"toml" ? -1 : int(s.indexOf(u':', from));
    if (eq < 0 || (colon >= 0 && colon < eq && colon + 1 < n && s[colon + 1].isSpace()))
        eq = colon;
    if (eq < 0 || s[i] == u'{' || (quoted && !s.mid(from, eq - from).trimmed().isEmpty())) {
        scanValue(s, i, out, false, false); // continuation of a TOML array
        return 0;
    }
    int k = eq;
    while (k > i && s[k - 1].isSpace())
        --k;
    add(out, i, k, Attribute);
    add(out, eq, eq + 1, Operator);
    int v = eq + 1;
    while (v < n && s[v].isSpace())
        ++v;
    if (L.has(Triple) && (s.mid(v).startsWith(u"\"\"\"") || s.mid(v).startsWith(u"'''"))) {
        const int d = s[v] == u'"' ? DTriple : DTripleSingle;
        const int e = findClose(s, v + 3, kDelims[d], d == DTriple);
        add(out, v, e < 0 ? n : e, String);
        if (e < 0)
            return InString | (d << 4);
        v = e;
    }
    scanValue(s, v, out, false, false);
    return 0;
}

// LaTeX. A block of math starts with state 0; a document with LtxText, where
// numbers and signs only count between dollars.
enum { LtxText = 1, LtxMath = 2 };

int scanLatex(QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    for (int i = 0; i < n;) {
        const QChar c = s[i];
        const bool math = !(state & LtxText) || (state & LtxMath);
        if (c == u'%') {
            addComment(s, i, n, out);
            break;
        }
        if (c == u'\\') {
            int k = i + 1;
            while (k < n && (s[k].isLetter() || s[k] == u'@'))
                ++k;
            if (k == i + 1 && k < n)
                ++k; // \{ \, \\ ...
            const QStringView w = s.mid(i, k - i);
            add(out, i, k, Keyword);
            i = k;
            if ((w == u"\\begin" || w == u"\\end") && i < n && s[i] == u'{') {
                const int close = int(s.indexOf(u'}', i));
                if (close > 0) {
                    add(out, i + 1, close, Type);
                    static const QStringList maths = {QStringLiteral("equation"), QStringLiteral("align"), QStringLiteral("gather"),
                                                      QStringLiteral("multline"), QStringLiteral("eqnarray"), QStringLiteral("math"),
                                                      QStringLiteral("displaymath")};
                    QString env = s.mid(i + 1, close - i - 1).toString();
                    if (env.endsWith(u'*'))
                        env.chop(1);
                    if ((state & LtxText) && maths.contains(env))
                        state = w == u"\\begin" ? state | LtxMath : state & ~LtxMath;
                    i = close + 1;
                }
            } else if ((state & LtxText) && (w == u"\\[" || w == u"\\(")) {
                state |= LtxMath;
            } else if ((state & LtxText) && (w == u"\\]" || w == u"\\)")) {
                state &= ~LtxMath;
            }
        } else if (c == u'$' && (state & LtxText)) {
            const int k = i + 1 < n && s[i + 1] == u'$' ? i + 2 : i + 1;
            add(out, i, k, Meta);
            state ^= LtxMath;
            i = k;
        } else if (c.isDigit() && math) {
            int k = i;
            while (k < n && (s[k].isDigit() || s[k] == u'.'))
                ++k;
            add(out, i, k, Number);
            i = k;
        } else if (QStringView(u"{}[]^_&=+-<>").contains(c) && (math || c == u'{' || c == u'}' || c == u'&')) {
            add(out, i, i + 1, Operator);
            ++i;
        } else {
            ++i;
        }
    }
    return s.trimmed().isEmpty() ? state & ~LtxMath : state; // no formula goes past an empty line
}

int scanDiff(QStringView s, Out *out)
{
    const int n = int(s.size());
    if (s.startsWith(u"+++") || s.startsWith(u"---") || s.startsWith(u"@@"))
        add(out, 0, n, Meta);
    else if (s.startsWith(u"diff ") || s.startsWith(u"index "))
        add(out, 0, n, Keyword);
    else if (s.startsWith(u'+') || s.startsWith(u'>'))
        add(out, 0, n, Inserted);
    else if (s.startsWith(u'-') || s.startsWith(u'<'))
        add(out, 0, n, Deleted);
    return 0;
}

// --- Makefiles -------------------------------------------------------------------

int scanMake(const Lang &L, QStringView s, int state, Out *out)
{
    const int n = int(s.size());
    const bool goesOn = s.endsWith(u'\\');
    const bool recipe = s.startsWith(u'\t') || (state & 2);
    int i = 0;
    while (i < n && s[i].isSpace())
        ++i;
    if (!recipe && !(state & 1)) {
        int e = i;
        while (e < n && (s[e].isLetter() || s[e] == u'-'))
            ++e;
        const QString w = s.mid(i, e - i).toString();
        if (L.keywords.contains(w) || w == u"-include") {
            add(out, i, e, Keyword);
            i = e;
        }
        // NAME = value, or target: what it needs.
        int depth = 0;
        for (int j = i; j < n && i < n && s[i] != u'#'; ++j) {
            if (s[j] == u'(' || s[j] == u'{')
                ++depth;
            else if (s[j] == u')' || s[j] == u'}')
                --depth;
            if (depth > 0 || (s[j] != u'=' && s[j] != u':'))
                continue;
            int op = j;
            const bool assign = s[j] == u'=' || s.mid(j).startsWith(u":=") || s.mid(j).startsWith(u"::=");
            if (s[j] == u'=' && j > i && QStringView(u"?+!").contains(s[j - 1]))
                --op;
            int k = op;
            while (k > i && s[k - 1].isSpace())
                --k;
            int a = i;
            while (a < k && s[a].isSpace())
                ++a;
            add(out, a, k, assign ? Attribute : Function);
            const int end = assign ? int(s.indexOf(u'=', j)) + 1 : j + 1;
            add(out, op, end, Operator);
            if (s.mid(a, k - a).contains(u'$')) // $(OBJ): …
                i = a;
            else
                i = end;
            break;
        }
    } else if (recipe && !(state & 2)) {
        while (i < n && QStringView(u"@-+").contains(s[i])) {
            add(out, i, i + 1, Operator);
            ++i;
        }
    }
    while (i < n) {
        const QChar c = s[i];
        if (c == u'\\') {
            i += 2;
        } else if (c == u'#' && (i == 0 || s[i - 1].isSpace())) {
            addComment(s, i, n, out);
            break;
        } else if (c == u'$' && i + 1 < n) {
            if (s[i + 1] == u'(' || s[i + 1] == u'{') {
                int e = i + 2;
                while (e < n && (identChar(s[e]) || s[e] == u'-' || s[e] == u'.'))
                    ++e;
                if (e < n && s[e].isSpace() && L.builtins.contains(s.mid(i + 2, e - i - 2).toString())) {
                    add(out, i, i + 2, Variable);
                    add(out, i + 2, e, Function);
                    i = e;
                } else {
                    const int close = matching(s, i + 1, n);
                    add(out, i, close < 0 ? n : close + 1, Variable);
                    i = close < 0 ? n : close + 1;
                }
            } else {
                add(out, i, i + 2, Variable);
                i += 2;
            }
        } else if ((c == u'"' || c == u'\'') && recipe) {
            const int e = scanString(s, i, c, true);
            add(out, i, e < 0 ? n : e, String);
            i = e < 0 ? n : e;
        } else {
            ++i;
        }
    }
    return goesOn ? 1 | (recipe ? 2 : 0) : 0;
}

// --- CSV: each column in its colour ----------------------------------------------

int scanCsv(QStringView s, int state, Out *out)
{
    static const Kind kinds[] = {Plain, Function, String, Type, Keyword, Meta, Variable, Constant};
    const int n = int(s.size());
    int column = state & 7;
    bool quoted = state & 8;
    QChar sep = QChar(state >> 4);
    if (!quoted || sep.isNull()) {
        qsizetype most = 0;
        sep = u',';
        for (const QChar c : {QChar(u','), QChar(u';'), QChar(u'\t'), QChar(u'|')})
            if (const qsizetype k = s.count(c); k > most) {
                most = k;
                sep = c;
            }
    }
    int from = 0;
    for (int i = 0; i <= n; ++i) {
        if (i < n && s[i] == u'"')
            quoted = !quoted;
        if (i == n || (s[i] == sep && !quoted)) {
            add(out, from, i, kinds[column & 7]);
            if (i < n)
                add(out, i, i + 1, Comment);
            from = i + 1;
            if (i < n)
                ++column;
        }
    }
    return quoted ? 8 | (column & 7) | (sep.unicode() << 4) : 0;
}

// --- Markdown, AsciiDoc, Org, reStructuredText, Typst: text with marks -----------

// state: 1 inside a block kept as it is, 2 inside a comment, 4 in a header of data.
int scanProse(const Lang &L, QStringView s, int state, Out *out)
{
    enum { Md, Adoc, OrgMode, Rst, Typst };
    const int kind = L.id == u"markdown" ? Md : L.id == u"asciidoc" ? Adoc : L.id == u"org" ? OrgMode : L.id == u"typst" ? Typst : Rst;
    const int n = int(s.size());
    int a = 0;
    while (a < n && s[a].isSpace())
        ++a;
    const QStringView t = s.mid(a);
    if (state & 0x1000) { // the first line of the file
        state = 0;
        if (kind == Md && s.trimmed() == u"---") {
            add(out, 0, n, Meta);
            return 4;
        }
    }
    if (state == 4) {
        if (t.startsWith(u"---")) {
            add(out, 0, n, Meta);
            return 0;
        }
        scanYaml(s, 0, out);
        return 4;
    }
    if (state == 1) {
        const bool end = kind == Adoc ? t.startsWith(u"----") || t.startsWith(u"....") : kind == OrgMode ? t.startsWith(u"#+end", Qt::CaseInsensitive)
            : t.startsWith(u"```") || t.startsWith(u"~~~");
        add(out, 0, n, end ? Meta : String);
        return end ? 0 : 1;
    }
    if (state == 2) {
        const int e = findClose(s, 0, L.blockClose[0], false);
        addComment(s, 0, e < 0 ? n : e, out);
        return e < 0 ? 2 : 0;
    }
    if (state >= 16) { // reStructuredText: a literal block, by its indentation
        if (t.isEmpty() || a >= (state >> 4)) {
            add(out, 0, n, String);
            return state;
        }
    }
    if (t.isEmpty())
        return 0;
    auto isRule = [&](QStringView marks) {
        const QChar c = t[0];
        if (t.size() < 3 || !marks.contains(c))
            return false;
        for (QChar x : t.trimmed())
            if (x != c)
                return false;
        return true;
    };
    int i = a;
    if ((kind == Md || kind == Typst) && (t.startsWith(u"```") || t.startsWith(u"~~~"))) {
        add(out, 0, n, Meta);
        return t.size() > 3 && t.mid(3).contains(u"```") ? 0 : 1;
    }
    if (kind == Adoc && (t.startsWith(u"----") || t.startsWith(u"....")) && isRule(u"-.")) {
        add(out, 0, n, Meta);
        return 1;
    }
    if (!L.blockOpen.isEmpty() && t.startsWith(L.blockOpen[0])) {
        const int e = findClose(s, a + int(L.blockOpen[0].size()), L.blockClose[0], false);
        addComment(s, a, e < 0 ? n : e, out);
        if (e < 0)
            return 2;
        i = e;
    }
    if (kind == OrgMode && t.startsWith(u"#+")) {
        const int colon = int(s.indexOf(u':', a));
        add(out, a, colon < 0 ? n : colon + 1, Meta);
        return t.startsWith(u"#+begin_src", Qt::CaseInsensitive) || t.startsWith(u"#+begin_example", Qt::CaseInsensitive) ? 1 : 0;
    }
    if (kind == Rst && t.startsWith(u"..") && (t.size() == 2 || t[2] == u' ')) {
        const int dir = int(s.indexOf(u"::", a));
        if (dir < 0 && !t.contains(u'_')) {
            addComment(s, a, n, out);
            return 0;
        }
        add(out, a, a + 2, Operator);
        add(out, a + 3, dir < 0 ? n : dir + 2, Keyword);
        if (dir > 0)
            add(out, dir + 2, n, String);
        return t.contains(u"code") || t.contains(u"math") ? (a + 1) << 4 : 0;
    }
    for (const QString &c : L.lineComments)
        if (t.startsWith(c) && kind != Rst && !(kind == OrgMode && (t.size() > 1 && t[1] != u' '))) {
            addComment(s, a, n, out);
            return 0;
        }
    const QChar mark = kind == Md ? u'#' : kind == OrgMode ? u'*' : u'=';
    if (kind != Rst && t[0] == mark && (a == 0 || kind == Md || kind == Typst)) {
        int e = a;
        while (e < n && s[e] == mark)
            ++e;
        if (e < n && s[e] == u' ') {
            add(out, a, e, Operator);
            add(out, e, n, Function);
            return 0;
        }
    }
    if (isRule(kind == Rst ? u"=-~^\"'#*+`:." : u"-*_=")) {
        add(out, a, n, Operator);
        return 0;
    }
    if (kind == Adoc && t[0] == u':' && t.indexOf(u':', 1) > 0) {
        const int e = int(s.indexOf(u':', a + 1)) + 1;
        add(out, a, e, Attribute);
        return 0;
    }
    if (kind == Adoc && t[0] == u'[' && t.trimmed().endsWith(u']')) {
        add(out, a, n, Meta);
        return 0;
    }
    if (QStringView(u"-*+.").contains(t[0]) || t[0].isDigit() || t[0] == u'>') {
        int e = a;
        while (e < n && !s[e].isSpace())
            ++e;
        const QStringView m = s.mid(a, e - a);
        if (e < n && (m.size() == 1 ? !m[0].isDigit() : m.endsWith(u'.') || m.endsWith(u')') || m == QString(m.size(), m[0]))) {
            add(out, a, e, Operator);
            i = e;
        }
    }
    auto pair = [&](QStringView mark2, Kind k) {
        if (!s.mid(i).startsWith(mark2) || (i > 0 && identChar(s[i - 1])))
            return false;
        const int from = i + int(mark2.size());
        if (from >= n || s[from].isSpace())
            return false;
        const int e = findClose(s, from, mark2, true);
        if (e < 0 || s[e - mark2.size() - 1].isSpace())
            return false;
        add(out, i, e, k);
        i = e;
        return true;
    };
    while (i < n) {
        const QChar c = s[i];
        if (c == u'\\' && kind != OrgMode) {
            i += 2;
            continue;
        }
        bool done = false;
        if (kind == OrgMode)
            done = pair(u"*", Type) || pair(u"/", Type) || pair(u"=", String) || pair(u"~", String);
        else if (kind == Rst || kind == Md)
            done = pair(u"``", String) || pair(u"`", String) || pair(u"**", Type) || pair(u"*", Type) || (kind == Md && (pair(u"__", Type) || pair(u"_", Type)));
        else
            done = pair(u"`", String) || pair(u"**", Type) || pair(u"*", Type) || pair(u"_", Type);
        if (done)
            continue;
        if (kind == Typst && c == u'$') {
            const int e = scanString(s, i, u'$', true);
            add(out, i, e < 0 ? n : e, Number);
            i = e < 0 ? n : e;
            continue;
        }
        if (kind == Typst && c == u'#' && i + 1 < n && identStart(s[i + 1])) {
            int e = i + 1;
            while (e < n && (identChar(s[e]) || s[e] == u'.' || s[e] == u'-'))
                ++e;
            add(out, i, e, Keyword);
            i = e;
            continue;
        }
        if (kind == Typst && c == u'"') {
            const int e = scanString(s, i, c, true);
            add(out, i, e < 0 ? n : e, String);
            i = e < 0 ? n : e;
            continue;
        }
        if (s.mid(i).startsWith(u"http://") || s.mid(i).startsWith(u"https://")) {
            int e = i;
            while (e < n && !s[e].isSpace() && !QStringView(u")]>\"").contains(s[e]))
                ++e;
            add(out, i, e, Meta);
            i = e;
            continue;
        }
        if (kind == Md && c == u']' && i + 1 < n && s[i + 1] == u'(') {
            const int close = matching(s, i + 1, n);
            if (close > 0) {
                add(out, i + 2, close, Meta);
                i = close + 1;
                continue;
            }
        }
        if (kind == Md && c == u'<' && i + 1 < n && (s[i + 1].isLetter() || s[i + 1] == u'/')) {
            const int close = int(s.indexOf(u'>', i));
            if (close > 0) {
                add(out, i, close + 1, Tag);
                i = close + 1;
                continue;
            }
        }
        if (kind == OrgMode && s.mid(i).startsWith(u"[[")) {
            const int e = findClose(s, i, u"]]", false);
            add(out, i, e < 0 ? n : e, Meta);
            i = e < 0 ? n : e;
            continue;
        }
        if (kind == Rst && c == u':' && i + 1 < n && s[i + 1].isLetter()) {
            const int e = int(s.indexOf(u':', i + 1));
            if (e > 0 && !s.mid(i, e - i).contains(u' ')) {
                add(out, i, e + 1, i == a ? Attribute : Meta);
                i = e + 1;
                continue;
            }
        }
        ++i;
    }
    return kind == Rst && t.trimmed().endsWith(u"::") ? (a + 1) << 4 : 0;
}

int scanLine(const Lang &L, QStringView s, int state, Out *out)
{
    switch (L.engine) {
    case Markup:
        return scanMarkup(L, s, state, out);
    case Css:
        return scanCss(L, s, state, out);
    case Json:
        return scanJson(s, state, out);
    case Yaml:
        return scanYaml(s, state, out);
    case Ini:
        return scanIni(L, s, state, out);
    case Diff:
        return scanDiff(s, out);
    case Latex:
        return scanLatex(s, state, out);
    case Php:
        return scanPhp(L, s, state, out);
    case Make:
        return scanMake(L, s, state, out);
    case Csv:
        return scanCsv(s, state, out);
    case ProseText:
        return scanProse(L, s, state, out);
    case Generic:
        break;
    }
    return scanGeneric(L, s, state, out);
}

} // namespace

Palette palette(bool dark)
{
    Palette p;
    auto set = [&p](Kind k, QRgb rgb) { p.colors[k] = QColor(rgb); };
    if (dark) {
        set(Keyword, 0xc678dd);
        set(Type, 0xe5c07b);
        set(String, 0x98c379);
        set(Number, 0xd19a66);
        set(Comment, 0x7f848e);
        set(Function, 0x61afef);
        set(Meta, 0x56b6c2);
        set(Constant, 0xd19a66);
        set(Variable, 0xe06c75);
        set(Tag, 0xe06c75);
        set(Attribute, 0xd19a66);
        set(Operator, 0x56b6c2);
        set(Inserted, 0x98c379);
        set(Deleted, 0xe06c75);
    } else {
        set(Keyword, 0xa626a4);
        set(Type, 0xa86c00);
        set(String, 0x408a3f);
        set(Number, 0x986801);
        set(Comment, 0x8e9099);
        set(Function, 0x3a6fd8);
        set(Meta, 0x0184bc);
        set(Constant, 0x986801);
        set(Variable, 0xd2413a);
        set(Tag, 0xd2413a);
        set(Attribute, 0x986801);
        set(Operator, 0x0184bc);
        set(Inserted, 0x408a3f);
        set(Deleted, 0xd2413a);
    }
    return p;
}

int languageCount() { return int(langs().size()); }

QString languageId(int lang)
{
    return lang >= 0 && lang < languageCount() ? langs()[lang].id : QString();
}

QString languageName(int lang)
{
    return lang >= 0 && lang < languageCount() ? langs()[lang].name : QString();
}

bool isCommon(int lang)
{
    return lang >= 0 && lang < languageCount() && langs()[lang].has(Common);
}

int findLanguage(QStringView fence)
{
    // Info strings may carry attributes: "python title=x", "{.js}".
    QStringView f = fence.trimmed();
    if (f.startsWith(u'{'))
        f = f.mid(1);
    if (f.startsWith(u'.'))
        f = f.mid(1);
    for (qsizetype k = 0; k < f.size(); ++k) {
        if (f[k].isSpace() || f[k] == u'{' || f[k] == u'}' || f[k] == u',') {
            f = f.left(k);
            break;
        }
    }
    if (f.isEmpty())
        return -1;
    static const QHash<QString, int> index = [] {
        QHash<QString, int> h;
        const QList<Lang> &l = langs();
        // An id wins over a name and a name over an alias.
        for (int pass = 0; pass < 3; ++pass)
            for (int i = 0; i < l.size(); ++i)
                for (const QString &k : pass == 0 ? QStringList{l[i].id} : pass == 1 ? QStringList{l[i].name} : l[i].aliases)
                    if (!h.contains(k.toLower()))
                        h.insert(k.toLower(), i);
        return h;
    }();
    return index.value(f.toString().toLower(), -1);
}

QString displayName(QStringView fence)
{
    const int i = findLanguage(fence);
    return i >= 0 ? languageName(i) : fence.trimmed().toString();
}

int languageForName(const QString &fileName)
{
    struct Index {
        QHash<QString, int> suffix, whole;
        QList<std::pair<QString, int>> start;
    };
    static const Index index = [] {
        Index x;
        for (int i = 0; i < langs().size(); ++i)
            for (const QString &f : langs()[i].files) {
                const QString k = f.toLower();
                if (k.endsWith(u'*'))
                    x.start.append({k.chopped(1), i});
                else if (k.startsWith(u'.'))
                    x.suffix.insert(k, i);
                else
                    x.whole.insert(k, i);
            }
        return x;
    }();
    const QString name = fileName.mid(fileName.lastIndexOf(u'/') + 1).toLower();
    if (const auto it = index.whole.constFind(name); it != index.whole.cend())
        return *it;
    // The longest ending wins: "page.blade.php" before ".php".
    for (int dot = int(name.indexOf(u'.')); dot >= 0; dot = int(name.indexOf(u'.', dot + 1)))
        if (const auto it = index.suffix.constFind(name.mid(dot)); it != index.suffix.cend())
            return *it;
    // "Dockerfile", "Dockerfile.dev"; not "Makefile notes.txt".
    for (const auto &[start, lang] : index.start)
        if (name.startsWith(start) && (name.size() == start.size() || name[start.size()] == u'.')
            && !name.endsWith(u".txt") && !name.endsWith(u".md"))
            return lang;
    return -1;
}

int languageForFile(const QString &fileName, const QString &head)
{
    const int lang = languageForName(fileName);
    const QString name = fileName.mid(fileName.lastIndexOf(u'/') + 1).toLower();
    const QStringView text = QStringView(head).trimmed();
    auto has = [&](const char *pattern) {
        return QRegularExpression(QString::fromLatin1(pattern), QRegularExpression::MultilineOption).match(head).hasMatch();
    };
    if (lang < 0) {
        // No known name: the program that runs it, or an XML header.
        if (name.endsWith(u".txt") || name.endsWith(u".md"))
            return -1;
        if (head.startsWith(u"#!")) {
            const QString line = head.left(head.indexOf(u'\n') < 0 ? head.size() : head.indexOf(u'\n'));
            const QStringList parts = line.mid(2).split(u' ', Qt::SkipEmptyParts);
            QString program;
            for (const QString &p : parts) {
                program = p.mid(p.lastIndexOf(u'/') + 1);
                if (program != u"env" && !p.startsWith(u'-') && !p.contains(u'='))
                    break;
            }
            while (!program.isEmpty() && (program.back().isDigit() || program.back() == u'.')) // python3.12
                program.chop(1);
            static const QHash<QString, QString> others = {
                {QStringLiteral("dash"), QStringLiteral("bash")}, {QStringLiteral("ash"), QStringLiteral("bash")},
                {QStringLiteral("busybox"), QStringLiteral("bash")}, {QStringLiteral("bun"), QStringLiteral("typescript")},
                {QStringLiteral("runhaskell"), QStringLiteral("haskell")}, {QStringLiteral("wish"), QStringLiteral("tcl")},
                {QStringLiteral("tclsh"), QStringLiteral("tcl")}, {QStringLiteral("luajit"), QStringLiteral("lua")},
                {QStringLiteral("make"), QStringLiteral("makefile")}, {QStringLiteral("pypy"), QStringLiteral("python")},
                {QStringLiteral("nft"), QStringLiteral("bash")}};
            return findLanguage(others.value(program, program));
        }
        return text.startsWith(u"<?xml") ? byId(u"xml") : -1;
    }
    // Endings that several languages share: the text tells which.
    const QString &id = langs()[lang].id;
    if (name.endsWith(u".h") && has(R"(^\s*(class\s+\w+|namespace\b|template\s*<|using\s+\w|public:|private:|#include\s*<\w+>))"))
        return byId(u"cpp");
    if (name.endsWith(u".h") && has(R"(^\s*(@interface|@protocol|#import)\b)"))
        return byId(u"objective-c");
    if (name.endsWith(u".m") && !name.endsWith(u".mm"))
        return byId(has(R"(^\s*(#import|#include|@interface|@implementation|@import|//))") ? u"objective-c" : u"matlab");
    if (name.endsWith(u".pl") && has(R"(^\s*(:-|[a-z]\w*\(.*\)\s*(:-|\.\s*$)))"))
        return byId(u"prolog");
    if (name.endsWith(u".pro") && has(R"(:-)"))
        return byId(u"prolog");
    if (name.endsWith(u".v")) {
        if (has(R"(^\s*(Require|Theorem|Lemma|Definition|Inductive|Fixpoint|Proof)\b)"))
            return byId(u"coq");
        if (has(R"(^\s*(fn|pub fn|module\s+\w+\s*$|import\s+\w+\s*$))") && !has(R"(\bendmodule\b)"))
            return byId(u"v");
    }
    if (name.endsWith(u".cls") && !text.contains(u'\\'))
        return byId(has(R"(^\s*(public|private|global)\s+.*class\b)") && head.contains(u'{') ? u"java" : u"vb");
    if (name.endsWith(u".pp") && has(R"(=>|^\s*(class|node|define)\s+[\w:'"]+.*\{)"))
        return byId(u"puppet");
    if (name.endsWith(u".fs") && has(R"(^\s*(#version|precision\s|uniform\s|varying\s|void\s+main))"))
        return byId(u"glsl");
    if (name.endsWith(u".ts") && text.startsWith(u'<'))
        return byId(u"xml"); // a Qt translation
    if ((name.endsWith(u".as")) && has(R"(^\s*#include|\bvoid\s+\w+\s*\()"))
        return byId(u"cpp"); // AngelScript
    if (name.endsWith(u".cl") && text.startsWith(u"(") )
        return byId(u"common-lisp");
    if (name.endsWith(u".cl") && text.startsWith(u";"))
        return byId(u"common-lisp");
    if (id == u"xml" && !text.isEmpty() && !text.startsWith(u'<'))
        return name.endsWith(u".dtd") || name.endsWith(u".ent") ? lang : byId(u"ini");
    if (id == u"ini" && !text.isEmpty()) {
        if (text.startsWith(u"<?xml"))
            return byId(u"xml");
        if (text.startsWith(u'{'))
            return byId(u"json");
        if (name.endsWith(u".conf") || name.endsWith(u".service") == false) {
            if (name.endsWith(u".conf") && has(R"(^\s*</?(VirtualHost|Directory|Location|IfModule|Files))"))
                return byId(u"apache");
            if (name.endsWith(u".conf") && has(R"(^\s*(server|http|events|upstream|location)\b[^=]*\{)"))
                return byId(u"nginx");
        }
    }
    if ((id == u"json" && (name.startsWith(u'.') && name.endsWith(u"rc")) && !text.isEmpty() && !text.startsWith(u'{') && !text.startsWith(u'[')
         && !text.startsWith(u"//") && !text.startsWith(u"/*")))
        return byId(u"yaml"); // .eslintrc and the like come in both
    if (id == u"yaml" && text.startsWith(u'{'))
        return byId(u"json");
    if (id == u"html" && has(R"(\{%-?\s*(extends|block|if|for|load|include|set)\b)"))
        return byId(u"jinja");
    if (id == u"html" && text.startsWith(u"<?php"))
        return byId(u"php");
    return lang;
}

int startState(int lang)
{
    if (lang < 0 || lang >= languageCount())
        return 0;
    const Lang &L = langs()[lang];
    return L.engine == Php ? kPhpHtml : L.engine == Latex ? int(LtxText) : L.engine == ProseText ? 0x1000 : 0;
}

int languageAt(int lang, int state)
{
    if (lang < 0 || lang >= languageCount())
        return lang;
    const Lang &L = langs()[lang];
    if (L.engine == Php && (state & kPhpHtml)) {
        const int embed = (state >> 13) & 3;
        return embed ? embedLang(embed) : byId(u"html");
    }
    if (L.engine == Markup && ((state >> 13) & 3))
        return embedLang((state >> 13) & 3);
    return lang;
}

bool insideTag(int lang, int state)
{
    return isMarkup(lang) && (state & 7) == MTag;
}

bool isMarkup(int lang)
{
    return lang >= 0 && lang < languageCount() && langs()[lang].engine == Markup;
}

const Traits &traits(int lang)
{
    static const QList<Traits> all = [] {
        QList<Traits> out;
        for (const Lang &L : langs()) {
            Traits t;
            t.lineComment = L.lineComments.value(0);
            if (L.engine == Css && !L.has(SlashComments))
                t.lineComment.clear();
            t.lineComments = L.lineComments;
            t.blockOpen = L.blockOpen.value(0);
            t.blockClose = L.blockClose.value(0);
            t.opens = L.opens;
            t.closes = L.closes;
            t.colonIndent = L.has(ColonIndent);
            t.prose = L.has(Prose);
            t.tabs = L.has(TabIndent);
            t.twoSpaces = L.has(TwoSpaces) || L.engine == Markup || L.engine == Css || L.engine == Json;
            t.noCase = L.has(NoCase);
            t.singleQuotes = (!L.has(NoSingleQuote | CharQuotes | PrimeIdents) || L.engine == Markup) && L.engine != Csv && L.engine != ProseText
                && L.engine != Diff && L.engine != Latex;
            t.doubleQuotes = L.engine != Csv && L.engine != ProseText && L.engine != Diff && L.engine != Latex && !L.has(VimQuote | QuoteComments)
                && t.lineComment != u"\"";
            t.backticks = L.has(BacktickMulti | BacktickLine);
            t.brackets = L.engine != Csv && L.engine != Diff && L.id != u"ignore";
            t.starComments = t.blockOpen == u"/*";
            t.dashWords = L.has(DashIdents | LispLike) || L.engine == Css || L.engine == Markup;
            t.nameWords = L.engine != Csv && L.engine != Diff && !L.has(Prose);
            t.tags = L.engine == Markup || L.has(Jsx);
            out.append(t);
        }
        return out;
    }();
    static const Traits none;
    return lang >= 0 && lang < all.size() ? all[lang] : none;
}

const QList<Word> &words(int lang)
{
    static QHash<int, QList<Word>> cache;
    if (const auto it = cache.constFind(lang); it != cache.cend())
        return *it;
    QList<Word> out;
    if (lang >= 0 && lang < languageCount()) {
        const Lang &L = langs()[lang];
        QSet<QString> seen;
        auto take = [&](const QSet<QString> &set, Kind k) {
            for (const QString &w : set)
                if (w.size() > 1 && !seen.contains(w)) {
                    seen.insert(w);
                    out.append({w, k});
                }
        };
        const bool css = L.engine == Css;
        take(L.keywords, L.engine == Markup ? Tag : css ? Attribute : Keyword);
        take(L.types, L.engine == Markup ? Attribute : css ? Constant : Type);
        take(L.constants, Constant);
        take(L.builtins, css ? Keyword : Function);
        std::sort(out.begin(), out.end(), [](const Word &a, const Word &b) { return a.text.compare(b.text, Qt::CaseInsensitive) < 0; });
    }
    return *cache.insert(lang, out);
}

int highlightLine(int lang, QStringView line, int state, QList<Span> *out)
{
    if (lang < 0 || lang >= languageCount())
        return 0;
    return scanLine(langs()[lang], line, state, out) & 0xffff;
}

} // namespace syntax

// ============================================================================

namespace {

constexpr char kLargeProp[] = "largeCode"; // the language of a large file, in its document
constexpr int kLongLine = 20000;           // a minified file: colours would cost more than they help

int stateBefore(const QTextBlock &b, int lang)
{
    const QTextBlock p = b.previous();
    return p.isValid() && p.userState() >= 0 ? p.userState() : syntax::startState(lang);
}

QTextCharFormat formatFor(int kind, const QColor &ink)
{
    QTextCharFormat f;
    if (ink.isValid())
        f.setForeground(ink);
    if (kind == syntax::Comment)
        f.setFontItalic(true);
    f.setProperty(syntax::KindProp, kind);
    return f;
}

} // namespace

QList<syntax::Span> syntax::spansOf(const QTextBlock &b)
{
    QList<Span> out;
    if (!b.isValid())
        return out;
    const QVariant large = b.document()->property(kLargeProp);
    if (large.isValid()) {
        const QString text = b.text();
        if (text.size() <= kLongLine)
            highlightLine(large.toInt(), text, stateBefore(b, large.toInt()), &out);
        return out;
    }
    for (const QTextLayout::FormatRange &r : b.layout()->formats()) {
        if (r.format.hasProperty(KindProp))
            out.append({r.start, r.length, Kind(r.format.intProperty(KindProp))});
    }
    return out;
}

LargeHighlighter::LargeHighlighter(QTextDocument *doc)
    : QObject(doc), m_doc(doc), m_lines(doc->blockCount())
{
    m_timer.setInterval(0);
    connect(&m_timer, &QTimer::timeout, this, [this] { advance(12); });
    connect(doc, &QTextDocument::contentsChange, this, &LargeHighlighter::changed);
}

void LargeHighlighter::stop()
{
    m_timer.stop();
    m_doc->disconnect(this);
    m_doc->setProperty(kLargeProp, QVariant());
    clear(m_paintedFrom, m_paintedTo);
}

void LargeHighlighter::setOptions(const syntax::Palette &palette, int language)
{
    for (int k = 0; k < syntax::KindCount; ++k)
        m_formats[k] = formatFor(k, palette.colors[k]);
    if (language != m_language) {
        m_language = language;
        m_doc->setProperty(kLargeProp, language);
        m_next = m_until = 0;
        m_dirty = m_doc->blockCount();
        advance(12);
    } else {
        paint();
    }
}

void LargeHighlighter::show(int first, int last)
{
    if (m_painting || (first == m_first && last == m_last))
        return;
    m_first = first;
    m_last = last;
    paint();
}

void LargeHighlighter::changed(int pos, int, int added)
{
    if (m_painting)
        return;
    const int first = m_doc->findBlock(pos).blockNumber();
    const QTextBlock end = m_doc->findBlock(pos + added);
    const int last = end.isValid() ? end.blockNumber() : m_doc->blockCount() - 1;
    // What is below has moved with the lines that came or went.
    const int moved = m_doc->blockCount() - m_lines;
    m_lines = m_doc->blockCount();
    for (int *line : {&m_next, &m_until, &m_dirty, &m_paintedFrom, &m_paintedTo}) {
        if (*line > first)
            *line = qMax(first, *line + moved);
    }
    if (first < m_next) {
        m_until = qMax(m_next, m_until);
        m_dirty = last;
        m_next = qMax(0, first);
    } else {
        m_dirty = qMax(m_dirty, last);
    }
    advance(8);
}

void LargeHighlighter::advance(int budgetMs)
{
    QElapsedTimer t;
    t.start();
    QTextBlock b = m_doc->findBlockByNumber(m_next);
    int state = b.isValid() ? stateBefore(b, m_language) : 0;
    QList<syntax::Span> spans;
    for (int n = 0; b.isValid(); b = b.next(), ++n) {
        if (n % 64 == 63 && t.elapsed() >= budgetMs)
            break;
        const QString text = b.text();
        if (text.size() <= kLongLine) {
            spans.clear();
            state = syntax::highlightLine(m_language, text, state, &spans);
        }
        const bool same = b.userState() == state;
        b.setUserState(state);
        ++m_next;
        if (same && m_next > m_dirty && m_next < m_until) { // the rest is as it was
            m_next = m_until;
            b = m_doc->findBlockByNumber(m_next - 1);
            state = b.userState();
        }
    }
    if (m_next >= m_doc->blockCount()) {
        m_until = 0;
        m_dirty = 0;
        m_timer.stop();
    } else if (!m_timer.isActive()) {
        m_timer.start();
    }
    paint();
}

void LargeHighlighter::clear(int first, int last)
{
    QTextBlock b = m_doc->findBlockByNumber(qMax(0, first));
    for (int n = qMax(0, first); n <= last && b.isValid(); ++n, b = b.next()) {
        if (!b.layout()->formats().isEmpty())
            b.layout()->clearFormats();
    }
}

void LargeHighlighter::paint()
{
    // Some more than what is seen, for a wheel that turns slowly.
    const int from = qMax(0, m_first - 40), to = qMin(m_last + 40, m_doc->blockCount() - 1);
    if (m_last < 0 || from >= m_next)
        return;
    m_painting = true;
    // Those left behind, once they are many.
    if (m_paintedTo >= m_paintedFrom && (to < m_paintedFrom || from > m_paintedTo || m_paintedTo - m_paintedFrom > 3000)) {
        clear(m_paintedFrom, qMin(m_paintedTo, from - 1));
        clear(qMax(m_paintedFrom, to + 1), m_paintedTo);
        m_paintedFrom = from;
        m_paintedTo = to;
    } else {
        m_paintedFrom = m_paintedTo < m_paintedFrom ? from : qMin(from, m_paintedFrom);
        m_paintedTo = qMax(to, m_paintedTo);
    }
    QTextBlock b = m_doc->findBlockByNumber(from);
    int state = b.isValid() ? stateBefore(b, m_language) : 0;
    for (int n = from; n <= to && n < m_next && b.isValid(); ++n, b = b.next()) {
        const QString text = b.text();
        QList<syntax::Span> spans;
        if (text.size() <= kLongLine)
            state = syntax::highlightLine(m_language, text, state, &spans);
        QTextLayout *layout = b.layout();
        if (!layout->preeditAreaText().isEmpty())
            continue; // being written with an input method, which has its own
        QList<QTextLayout::FormatRange> ranges;
        ranges.reserve(spans.size());
        for (const syntax::Span &sp : std::as_const(spans))
            ranges.append({sp.start, sp.length, m_formats[sp.kind]});
        if (ranges == layout->formats())
            continue;
        layout->setFormats(ranges);
        m_doc->markContentsDirty(b.position(), b.length());
    }
    m_painting = false;
}

Highlighter::Highlighter(QTextDocument *doc)
    : QSyntaxHighlighter(doc)
{
}

void Highlighter::setOptions(bool spell, const syntax::Palette &palette, int language)
{
    bool changed = spell != m_spell || language != m_language || palette.link != m_link || palette.code != m_code || palette.math != m_math;
    for (int k = 0; k < syntax::KindCount; ++k)
        changed |= m_colors[k] != palette.colors[k];
    if (!changed)
        return;
    m_spell = spell;
    m_language = language;
    m_link = palette.link;
    m_code = palette.code;
    m_math = palette.math;
    for (int k = 0; k < syntax::KindCount; ++k) {
        m_colors[k] = palette.colors[k];
        m_formats[k] = formatFor(k, m_colors[k]);
    }
    highlightAll();
}

void Highlighter::highlightAll()
{
    // Qt lays a formatted document out again after every line it highlights,
    // and a note of a few thousand lines took minutes to open. Without a page
    // it lays out nothing: once at the end, then.
    QTextDocument *doc = document();
    const QSizeF page = doc->pageSize();
    const bool apart = doc->blockCount() > 500 && !page.isNull()
        && !qobject_cast<QPlainTextDocumentLayout *>(doc->documentLayout());
    if (apart)
        doc->setPageSize(QSizeF(0, 0));
    rehighlight();
    if (apart)
        doc->setPageSize(page);
}

void Highlighter::markSpelling(const QString &text)
{
    if (!m_spell || text.isEmpty())
        return;
    for (const auto &[start, len] : SpellChecker::instance()->misspelled(currentBlock(), text)) {
        if (m_language >= 0 && format(start).hasProperty(syntax::KindProp))
            continue; // a command, a link: not a word of the text
        for (int i = start; i < start + len; ++i) {
            QTextCharFormat bad = format(i);
            bad.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
            bad.setUnderlineColor(QColor(0xe0, 0x40, 0x40));
            setFormat(i, 1, bad);
        }
    }
}

void Highlighter::highlightBlock(const QString &text)
{
    if (m_language >= 0) { // the whole file is code
        const int before = previousBlockState() < 0 ? syntax::startState(m_language) : previousBlockState();
        if (text.size() > kLongLine) {
            setCurrentBlockState(before);
            return;
        }
        QList<syntax::Span> spans;
        setCurrentBlockState(syntax::highlightLine(m_language, text, before, &spans));
        for (const syntax::Span &sp : std::as_const(spans))
            setFormat(sp.start, sp.length, m_formats[sp.kind]);
        markSpelling(text);
        return;
    }
    const QTextBlock blk = currentBlock();
    const QTextBlockFormat bf = blk.blockFormat();
    if (!bf.boolProperty(md::CodeBlockProp)) {
        setCurrentBlockState(-1);
        // Links, inline code and math take the theme's ink (the colour stored
        // in the document is the same for every theme and may not be readable).
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            const QTextCharFormat cf = frag.charFormat();
            QColor ink;
            if (cf.boolProperty(md::InlineCodeProp))
                ink = m_code;
            else if (cf.isAnchor())
                ink = m_link;
            else if (cf.boolProperty(md::RawStyleProp))
                ink = frag.text().startsWith(u'$') ? m_math : m_link;
            if (!ink.isValid())
                continue;
            QTextCharFormat f;
            f.setForeground(ink);
            setFormat(frag.position() - blk.position(), frag.length(), f);
        }
        markSpelling(text);
        return;
    }

    // Block state: language + 2 in the high bits, the scanner state below.
    int lang, inner = 0;
    const int prev = previousBlockState();
    if (ops::continuesCodeGroup(blk) && prev >= 0x10000) {
        lang = (prev >> 16) - 2;
        inner = prev & 0xffff;
    } else {
        lang = syntax::findLanguage(bf.stringProperty(md::CodeLangProp));
    }
    int next = 0;
    if (lang >= 0) {
        QList<syntax::Span> spans;
        next = syntax::highlightLine(lang, text, inner, &spans);
        for (const syntax::Span &sp : std::as_const(spans))
            setFormat(sp.start, sp.length, m_formats[sp.kind]);
    }
    setCurrentBlockState(((lang + 2) << 16) | (next & 0xffff));
}

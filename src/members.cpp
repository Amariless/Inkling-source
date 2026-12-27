#include "members.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <functional>
#include <memory>

namespace code {

using syntax::Kind;

namespace {

// --- languages -----------------------------------------------------------------

enum Trait : quint32 {
    Indented = 1u << 0,   // blocks are what is indented (Python)
    TypeFirst = 1u << 1,  // "Foo x"
    ColonType = 1u << 2,  // "x: Foo"
    AfterType = 1u << 3,  // "x Foo" (Go)
    Lines = 1u << 4,      // a statement ends with its line
    Ends = 1u << 5,       // blocks close with "end"
    Literals = 1u << 6,   // { name: value } is an object
    Implicit = 1u << 7,   // the fields of the class need no "this."
    Chars = 1u << 8,      // 'a' is a character, not a text
    Trailing = 1u << 9,   // f(x) { ... } calls f with a block
    Statics = 1u << 10,   // what belongs to the type is not offered in its values
    Siblings = 1u << 11,  // a class lives in the file with its name
};

struct Family {
    const char *id;       // the language
    const char *table;    // the one whose types it uses
    quint32 traits;
    const char *text, *integer, *real, *list, *map; // the types of its literals
};

constexpr Family kFamilies[] = {
    {"python", "python", Indented | ColonType | Lines, "str", "int", "float", "list", "dict"},
    {"cython", "python", Indented | ColonType | Lines, "str", "int", "float", "list", "dict"},
    {"starlark", "python", Indented | Lines, "str", "int", "float", "list", "dict"},
    {"gdscript", "gdscript", Indented | ColonType | Lines | Implicit, "String", "int", "float", "Array", "Dictionary"},
    {"javascript", "javascript", ColonType | Lines | Literals | Statics, "String", "Number", "Number", "Array", ""},
    {"typescript", "javascript", ColonType | Lines | Literals | Statics, "String", "Number", "Number", "Array", ""},
    {"java", "java", TypeFirst | Implicit | Chars | Statics | Siblings, "String", "int", "double", "", ""},
    {"groovy", "java", TypeFirst | Implicit | Lines | Trailing | Statics | Siblings, "String", "int", "double", "List", "Map"},
    {"kotlin", "kotlin", ColonType | Implicit | Chars | Lines | Trailing | Siblings, "String", "Int", "Double", "", ""},
    {"csharp", "csharp", TypeFirst | Implicit | Chars | Statics | Siblings, "string", "int", "double", "", ""},
    {"cpp", "cpp", TypeFirst | Implicit | Chars, "", "", "", "", ""},
    {"arduino", "cpp", TypeFirst | Implicit | Chars, "", "", "", "", ""},
    {"cuda", "cpp", TypeFirst | Implicit | Chars, "", "", "", "", ""},
    {"c", "c", TypeFirst | Chars, "", "", "", "", ""},
    {"objective-c", "c", TypeFirst | Chars, "", "", "", "", ""},
    {"glsl", "c", TypeFirst, "", "", "", "", ""},
    {"hlsl", "c", TypeFirst, "", "", "", "", ""},
    {"metal", "c", TypeFirst, "", "", "", "", ""},
    {"d", "d", TypeFirst | Implicit | Chars, "string", "int", "double", "", ""},
    {"vala", "vala", TypeFirst | Implicit | Chars, "string", "int", "double", "", ""},
    {"solidity", "solidity", TypeFirst | Implicit, "string", "uint", "", "", ""},
    {"go", "go", AfterType | Lines | Chars, "string", "int", "float64", "", ""},
    {"rust", "rust", ColonType | Chars | Statics, "str", "i32", "f64", "Vec", ""},
    {"swift", "swift", ColonType | Implicit | Lines | Trailing, "String", "Int", "Double", "Array", "Dictionary"},
    {"php", "php", TypeFirst | Statics | Siblings, "", "", "", "", ""},
    {"dart", "dart", TypeFirst | Implicit | Siblings, "String", "int", "double", "List", "Map"},
    {"scala", "scala", ColonType | Implicit | Chars | Lines | Trailing | Siblings, "String", "Int", "Double", "", ""},
    {"haxe", "haxe", ColonType | Implicit, "String", "Int", "Float", "Array", ""},
    {"actionscript", "javascript", ColonType | Implicit, "String", "Number", "Number", "Array", ""},
    {"ruby", "ruby", Ends | Lines | Trailing, "String", "Integer", "Float", "Array", "Hash"},
    {"crystal", "ruby", Ends | Lines | Trailing | Chars, "String", "Integer", "Float", "Array", "Hash"},
    {"lua", "lua", Ends | Lines | Literals, "string", "", "", "", ""},
};

const Family *familyOf(int lang)
{
    static const QHash<int, const Family *> all = [] {
        QHash<int, const Family *> h;
        for (const Family &f : kFamilies)
            h.insert(syntax::findLanguage(QString::fromLatin1(f.id)), &f);
        h.remove(-1);
        return h;
    }();
    return all.value(lang);
}

// --- types ---------------------------------------------------------------------

struct Type {
    QString name;
    QList<Type> args;
    bool itself = false; // the class, not a value of it
    explicit operator bool() const { return !name.isEmpty(); }
};

Type simple(const QString &name) { return {name, {}, false}; }

QString lastPart(const QString &name)
{
    const int at = qMax(int(name.lastIndexOf(u'.')), int(name.lastIndexOf(u':')));
    return name.mid(at + 1);
}

// Reads a type as it is written in any of the languages.
class TypeReader
{
public:
    explicit TypeReader(QStringView s) : m_s(s) {}
    Type read(int deep = 0)
    {
        if (deep > 8)
            return {};
        Type t = one(deep);
        for (;;) {
            space();
            if (at(u'|') && !(m_i + 1 < m_s.size() && m_s[m_i + 1] == u'|')) { // Foo | None
                ++m_i;
                const Type other = one(deep);
                if (nothing(t.name))
                    t = other;
            } else {
                return t;
            }
        }
    }

private:
    static bool nothing(const QString &n)
    {
        return n.isEmpty() || n == u"None" || n == u"null" || n == u"undefined" || n == u"nil" || n == u"false";
    }
    bool at(QChar c) const { return m_i < m_s.size() && m_s[m_i] == c; }
    void space()
    {
        while (m_i < m_s.size() && m_s[m_i].isSpace())
            ++m_i;
    }
    static bool part(QChar c) { return c.isLetterOrNumber() || c == u'_'; }
    QList<Type> list(QChar close, int deep)
    {
        QList<Type> out;
        while (m_i < m_s.size() && !at(close)) {
            const int before = m_i;
            const Type t = read(deep + 1);
            if (t)
                out.append(t);
            space();
            while (m_i < m_s.size() && !at(close) && !at(u','))
                ++m_i;
            if (at(u','))
                ++m_i;
            else if (m_i == before)
                break;
        }
        if (at(close))
            ++m_i;
        return out;
    }
    Type one(int deep)
    {
        static const QSet<QString> skip = {
            QStringLiteral("const"), QStringLiteral("mut"), QStringLiteral("readonly"), QStringLiteral("final"), QStringLiteral("struct"),
            QStringLiteral("dyn"), QStringLiteral("impl"), QStringLiteral("static"), QStringLiteral("ref"), QStringLiteral("out"),
            QStringLiteral("volatile"), QStringLiteral("some"), QStringLiteral("any"), QStringLiteral("inout"), QStringLiteral("typename"),
            QStringLiteral("new"), QStringLiteral("unsigned"), QStringLiteral("late"), QStringLiteral("in"), QStringLiteral("params")};
        QString name;
        while (m_i < m_s.size()) {
            space();
            if (m_i >= m_s.size())
                return {};
            const QChar c = m_s[m_i];
            if (c == u'*' || c == u'&' || c == u'?' || c == u'"' || c == u'!') {
                ++m_i;
            } else if (c == u'\'') { // 'Foo' and 'lifetime
                ++m_i;
                int e = m_i;
                while (e < m_s.size() && part(m_s[e]))
                    ++e;
                if (!m_s.startsWith(u'\'') || !m_s.endsWith(u'\''))
                    m_i = e;
            } else if (c == u'[') {
                ++m_i;
                space();
                if (at(u']') || (m_i < m_s.size() && m_s[m_i].isDigit())) { // []T, [4]T
                    while (m_i < m_s.size() && !at(u']'))
                        ++m_i;
                    ++m_i;
                    const Type inner = one(deep + 1);
                    return {QStringLiteral("[]"), {inner}, false};
                }
                Type key = read(deep + 1);
                space();
                if (at(u':')) { // [Key: Value]
                    ++m_i;
                    const Type value = read(deep + 1);
                    space();
                    if (at(u']'))
                        ++m_i;
                    return {QStringLiteral("Dictionary"), {key, value}, false};
                }
                while (m_i < m_s.size() && !at(u']'))
                    ++m_i;
                ++m_i;
                return suffix({QStringLiteral("[]"), {key}, false});
            } else if (c == u'(') {
                ++m_i;
                const QList<Type> all = list(u')', deep);
                space();
                if (m_s.mid(m_i).startsWith(u"=>") || m_s.mid(m_i).startsWith(u"->"))
                    return {};
                return all.size() == 1 ? suffix(all.first()) : Type();
            } else if (part(c)) {
                int e = m_i;
                while (e < m_s.size() && (part(m_s[e]) || (m_s[e] == u'.' && e + 1 < m_s.size() && part(m_s[e + 1]))
                                          || (m_s[e] == u':' && ((e + 1 < m_s.size() && m_s[e + 1] == u':') || (e > 0 && m_s[e - 1] == u':')))))
                    ++e;
                name = m_s.mid(m_i, e - m_i).toString();
                m_i = e;
                if (!skip.contains(name))
                    break;
                if (name == u"unsigned" && !(m_i + 1 < m_s.size() && part(m_s[m_i + 1])))
                    break;
                name.clear();
            } else {
                return {};
            }
        }
        if (name.isEmpty())
            return {};
        Type t = simple(name);
        space();
        if (name == u"map" && at(u'[')) { // Go
            ++m_i;
            t.args = list(u']', deep);
            const Type value = one(deep + 1);
            t.args.append(value);
            return t;
        }
        if (name == u"chan")
            return one(deep + 1);
        if (at(u'<') || (at(u'[') && m_i + 1 < m_s.size() && m_s[m_i + 1] != u']' && !m_s[m_i + 1].isDigit())) {
            const QChar close = at(u'<') ? u'>' : u']';
            ++m_i;
            t.args = list(close, deep);
        }
        static const QSet<QString> through = {QStringLiteral("Optional"), QStringLiteral("ClassVar"), QStringLiteral("Final"),
                                              QStringLiteral("Annotated"), QStringLiteral("Union"), QStringLiteral("Readonly"),
                                              QStringLiteral("Partial"), QStringLiteral("Required"), QStringLiteral("NonNullable")};
        if (close(u']') && through.contains(lastPart(name)) && !t.args.isEmpty())
            t = Type(t.args.first());
        else if (!t.args.isEmpty() && (name == u"Readonly" || name == u"Partial" || name == u"Required" || name == u"NonNullable"))
            t = Type(t.args.first());
        return suffix(t);
    }
    bool close(QChar c) const { return m_i > 0 && m_i <= m_s.size() && m_s[m_i - 1] == c; }
    Type suffix(Type t)
    {
        for (;;) {
            space();
            if (at(u'?') || at(u'!') || at(u'*') || at(u'&')) {
                ++m_i;
            } else if (at(u'[')) {
                while (m_i < m_s.size() && !at(u']'))
                    ++m_i;
                ++m_i;
                t = Type{QStringLiteral("Array"), {t}, false};
            } else {
                return t;
            }
        }
    }

    QStringView m_s;
    int m_i = 0;
};

Type readType(QStringView s) { return TypeReader(s).read(); }

// --- the table -----------------------------------------------------------------

struct Known {
    QString name;
    QString type;
    bool call = false;
    bool itself = false;
};
using KnownTypes = QHash<QString, QList<Known>>;

const KnownTypes &knownTypes(const char *table)
{
    static const struct { const char *lang, *names, *members; } kTable[] = {
#include "members.inc"
    };
    static QHash<QLatin1String, std::shared_ptr<KnownTypes>> cache;
    std::shared_ptr<KnownTypes> &out = cache[QLatin1String(table)];
    if (!out) {
        out = std::make_shared<KnownTypes>();
        for (const auto &row : kTable) {
            if (qstrcmp(row.lang, table) != 0)
                continue;
            QList<Known> all;
            for (QString m : QString::fromLatin1(row.members).split(u' ', Qt::SkipEmptyParts)) {
                Known k;
                k.itself = m.startsWith(u'+');
                if (k.itself)
                    m.remove(0, 1);
                const int colon = int(m.indexOf(u':'));
                if (colon >= 0) {
                    k.type = m.mid(colon + 1);
                    m.truncate(colon);
                }
                k.call = m.endsWith(u"()");
                if (k.call)
                    m.chop(2);
                k.name = m;
                all.append(k);
            }
            for (const QString &name : QString::fromLatin1(row.names).split(u' '))
                out->insert(name, all);
        }
    }
    return *out;
}

Type givenType(const QString &written, const Type &of)
{
    if (written == u"$") {
        Type t = of;
        t.itself = false;
        return t;
    }
    if (written == u"$0" || written == u"$1")
        return of.args.value(written[1].digitValue());
    if (!written.contains(u'$'))
        return readType(written);
    // The reader knows nothing of "$": the parameters are put in afterwards.
    QString s = written;
    s.replace(QLatin1String("$0"), QLatin1String("P0_")).replace(QLatin1String("$1"), QLatin1String("P1_"));
    const std::function<void(Type &)> fill = [&](Type &t) {
        if (t.name == u"P0_" || t.name == u"P1_") {
            t = Type(of.args.value(t.name[1].digitValue()));
            return;
        }
        for (Type &a : t.args)
            fill(a);
    };
    Type t = readType(s);
    fill(t);
    return t;
}

// --- a text, cut in words --------------------------------------------------------

struct Token {
    QStringView s;
    char t = 'p';     // w: word, n: number, s: text, c: character, p: sign
    bool first = false;
    int line = 0;
    int col = 0;
    int match = -1;   // the bracket that pairs with it
    int up = -1;      // the bracket it is in
};

struct Member {
    QString name;
    QString type;              // as written, or
    int from = -1, to = -1;    // the expression it is given, or
    int body = -1, end = -1;   // the body of the function
    bool call = false;
    bool itself = false;       // belongs to the class
    bool constant = false;     // of an enumeration
    bool isClass = false;
    bool shown = true;
};

struct Class {
    QString name;
    QStringList bases;
    QList<Member> members;
    QHash<QString, int> byName;
    int from = -1, to = -1;    // its words
    bool enumeration = false;

    void add(const Member &m)
    {
        if (m.name.isEmpty())
            return;
        const auto it = byName.constFind(m.name);
        if (it != byName.cend()) {
            Member &old = members[*it];
            if (old.type.isEmpty() && old.from < 0 && old.body < 0)
                old = m;
            return;
        }
        byName.insert(m.name, int(members.size()));
        members.append(m);
    }
};

class Source;
using SourcePtr = std::shared_ptr<Source>;

class Source
{
public:
    Source(int fileLang, int lang, const Family *family) : m_fileLang(fileLang), m_lang(lang), m_f(family) {}

    int addLine(const QString &text, int state);
    void finish();
    void follow(const QString &path, int deep);

    int before(int line, int col) const; // the last word that ends there
    Members members(int dot);

private:
    struct Found {
        Source *in = nullptr;
        const Class *cls = nullptr;
    };
    bool has(quint32 t) const { return m_f->traits & t; }
    bool is(int i, QStringView s) const { return i >= 0 && i < m_t.size() && m_t[i].s == s; }
    bool word(int i) const { return i >= 0 && i < m_t.size() && m_t[i].t == 'w'; }
    bool oneOf(int i, const QSet<QStringView> &set) const { return i >= 0 && i < m_t.size() && set.contains(m_t[i].s); }
    QString str(int i) const { return i >= 0 && i < m_t.size() ? m_t[i].s.toString() : QString(); }
    QString text(int a, int b) const;
    int shut(int i) const { return m_t[i].match < 0 ? int(m_t.size()) : m_t[i].match; }
    int angleBack(int close) const;
    int angleOn(int open) const;
    bool dot(int i) const;
    int typeStart(int last) const;
    int typeEnd(int a, bool braces = false) const;
    int exprEnd(int a, bool header = false) const;
    int params(int name) const;

    void classes();
    int classAt(int i);
    void indentedBody(Class &c, int head);
    void bracedBody(Class &c, int open);
    void statement(Class &c, int a, int e, int body, int bodyEnd);
    void endedBody(Class &c, int a, int e);
    void assigned(Class &c, int a, int e);
    void loose();

    Found find(const QString &name, int deep = 0);
    Type self(int at);
    Type evaluate(const Member &m, const Type &of, const Class *cls);
    Type memberType(const Type &t, const QString &name, int deep = 0);
    Type functionType(const QString &name);
    Type element(const Type &t);
    Type valueOf(int e);             // the expression that ends in e
    Type called(int open);
    Type onlyOne(const QString &method);
    Type expression(int a, int b);
    Type object(int open, QStringView sign);
    Type variable(const QString &name, int at, bool *declared);
    bool declaration(int i, Type *out, bool *param);
    Type lambdaParam(int open, int index);
    Type receiverOf(int method);
    bool visible(int i, int at, bool param) const;
    int functionOf(int i) const;
    bool gather(const Type &t, QStringView sign, Members &out, QSet<QString> &seen, int deep);

    int m_fileLang, m_lang;
    const Family *m_f;
    QStringList m_lines;
    QList<Token> m_t;
    int m_line = 0;
    QHash<QString, Class> m_classes;
    Class m_loose;                    // the functions and names of the file
    QHash<QString, QString> m_named;   // the imported modules, and where they are
    QStringList m_others;              // the files it imports
    bool m_followed = false;
    QString m_dir, m_ext;
    QSet<QString> m_missing;
    bool m_partial = false; // the list lacks what an unknown class has
    int m_budget = 0;
    int m_deep = 0;

    friend SourcePtr sourceOf(const QString &, int);
};

bool part(QChar c) { return c.isLetterOrNumber() || c == u'_'; }

int Source::addLine(const QString &text, int state)
{
    const int line = m_line++;
    QList<syntax::Span> spans;
    const int next = text.size() > 20000 ? state : syntax::highlightLine(m_fileLang, text, state, &spans);
    if (text.size() > 20000 || (m_fileLang != m_lang && syntax::languageAt(m_fileLang, state) != m_lang))
        return next;
    m_lines.append(text);
    const QStringView s = m_lines.last();
    const bool dollar = m_f->table == QLatin1String("javascript"), sigil = m_f->table == QLatin1String("php");
    const bool ruby = m_f->table == QLatin1String("ruby");
    qsizetype at = 0;
    bool first = true;
    auto add = [&](int from, int len, char t) {
        Token k;
        k.s = s.mid(from, len);
        k.t = t;
        k.first = first;
        k.line = line;
        k.col = from;
        first = false;
        m_t.append(k);
    };
    for (int i = 0; i < s.size();) {
        while (at < spans.size() && spans[at].start + spans[at].length <= i)
            ++at;
        const syntax::Span *sp = at < spans.size() && spans[at].start <= i ? &spans[at] : nullptr;
        const int stop = sp ? sp->start + sp->length : at < spans.size() ? spans[at].start : int(s.size());
        if (sp && sp->kind == syntax::Comment) {
            i = stop;
            continue;
        }
        if (sp && sp->kind == syntax::String) {
            const bool chr = has(Chars) && s[i] == u'\'';
            // "a\n" is a single text: the escapes in it have their own colour
            if (!m_t.isEmpty() && m_t.last().line == line && m_t.last().t == 's' && m_t.last().col + m_t.last().s.size() == i && !chr)
                m_t.last().s = s.mid(m_t.last().col, stop - m_t.last().col);
            else
                add(i, stop - i, chr ? 'c' : 's');
            i = stop;
            continue;
        }
        const QChar c = s[i];
        if (c.isSpace()) {
            ++i;
            continue;
        }
        if (c == u'\\' && sp && !m_t.isEmpty() && m_t.last().line == line && m_t.last().t == 's') {
            m_t.last().s = s.mid(m_t.last().col, stop - m_t.last().col);
            i = stop;
            continue;
        }
        if (sp && sp->kind == syntax::Number && (c.isDigit() || c == u'.')) {
            add(i, stop - i, 'n');
            i = stop;
            continue;
        }
        if (sigil && c == u'$') {
            ++i;
            continue;
        }
        if (part(c) || (dollar && c == u'$') || (ruby && c == u'@' && i + 1 < s.size() && (part(s[i + 1]) || s[i + 1] == u'@'))) {
            int e = i;
            while (e < s.size() && ruby && s[e] == u'@')
                ++e;
            while (e < s.size() && (part(s[e]) || (dollar && s[e] == u'$')))
                ++e;
            if (ruby && e < s.size() && (s[e] == u'?' || s[e] == u'!') && !(e + 1 < s.size() && s[e + 1] == u'='))
                ++e;
            add(i, e - i, c.isDigit() ? 'n' : 'w');
            i = e;
            continue;
        }
        static const QStringView signs[] = {u"?->", u"...", u"..=", u"===", u"!==", u"->", u"=>", u"::", u":=", u"?.", u"&.", u"!!", u"..",
                                            u"==", u"!=", u"<=", u">=", u"&&", u"||", u"??", u"?:", u"+=", u"-=", u"*=", u"/=", u"%=",
                                            u"|=", u"&=", u"^=", u"++", u"--"};
        int len = 1;
        for (const QStringView sign : signs) {
            if (s.mid(i).startsWith(sign)) {
                len = int(sign.size());
                break;
            }
        }
        if (len == 2 && s.mid(i, 2) == u"?:" && !has(Trailing))
            len = 1;
        add(i, len, 'p');
        i += len;
    }
    return next;
}

void Source::finish()
{
    QList<int> open;
    static const QStringView opening = u"([{", closing = u")]}";
    for (int i = 0; i < m_t.size(); ++i) {
        Token &t = m_t[i];
        const bool sign = t.t == 'p' && t.s.size() == 1;
        const int close = sign ? int(closing.indexOf(t.s[0])) : -1;
        if (close >= 0) {
            // One left open inside another that closes: it closes nothing.
            for (qsizetype k = open.size(); k-- > 0;) {
                if (m_t[open[k]].s[0] == opening[close]) {
                    m_t[open[k]].match = i;
                    t.match = open[k];
                    open.resize(k);
                    break;
                }
            }
        }
        t.up = open.isEmpty() ? -1 : open.last();
        if (sign && opening.contains(t.s[0]))
            open.append(i);
    }
    classes();
    loose();
}

QString Source::text(int a, int b) const
{
    QString out;
    for (int i = a; i < b && i < m_t.size(); ++i) {
        if (!out.isEmpty() && m_t[i].t == 'w' && part(out.back()))
            out += u' ';
        out += m_t[i].s;
    }
    return out;
}

// The "<" of the ">" in close, or -1.
int Source::angleBack(int close) const
{
    int n = 0;
    for (int i = close; i >= 0 && i > close - 60; --i) {
        if (m_t[i].s == u">")
            ++n;
        else if (m_t[i].s == u"<" && --n == 0)
            return i;
        else if (m_t[i].s == u";" || m_t[i].s == u"{" || m_t[i].s == u"}" || m_t[i].t == 's' || m_t[i].s == u"&&" || m_t[i].s == u"||")
            return -1;
    }
    return -1;
}

int Source::angleOn(int open) const
{
    int n = 0;
    for (int i = open; i < m_t.size() && i < open + 60; ++i) {
        if (m_t[i].s == u"<")
            ++n;
        else if (m_t[i].s == u">" && --n == 0)
            return i;
        else if (m_t[i].s == u";" || m_t[i].s == u"&&" || m_t[i].s == u"||" || m_t[i].t == 's')
            return -1;
    }
    return -1;
}

bool Source::dot(int i) const
{
    if (i < 0 || i >= m_t.size() || m_t[i].t != 'p')
        return false;
    const QStringView s = m_t[i].s;
    if (s == u"->")
        return m_f->table == QLatin1String("cpp") || m_f->table == QLatin1String("c") || m_f->table == QLatin1String("php");
    return s == u"." || s == u"::" || s == u"?." || s == u"&." || s == u"?->" || (s == u":" && m_f->table == QLatin1String("lua"));
}

// Words that are never a type nor a name.
const QSet<QStringView> &reserved()
{
    static const QSet<QStringView> s = {
        u"return", u"else", u"in", u"case", u"goto", u"typedef", u"delete", u"throw", u"throws", u"if", u"while", u"for", u"do", u"switch",
        u"not", u"and", u"or", u"is", u"as", u"of", u"yield", u"await", u"import", u"from", u"package", u"using", u"namespace", u"break",
        u"continue", u"default", u"echo", u"print", u"extends", u"implements", u"instanceof", u"typeof", u"when", u"match", u"end", u"then",
        u"begin", u"elif", u"elsif", u"unless", u"until", u"with", u"assert", u"raise", u"lambda", u"new", u"co_return", u"co_await", u"catch",
        u"class", u"struct", u"enum", u"interface", u"function", u"def", u"fn", u"fun", u"func", u"public", u"private", u"protected", u"static",
        u"override", u"virtual", u"abstract", u"async", u"export", u"where", u"out", u"get", u"set", u"operator", u"except", u"finally", u"try"};
    return s;
}

// "auto x", "var x": the type is that of what it is given.
const QSet<QStringView> &guessed()
{
    static const QSet<QStringView> s = {u"auto", u"var", u"val", u"let", u"const", u"final", u"def", u"mut", u"static", u"local", u"dynamic", u"late", u"lateinit"};
    return s;
}

// The first word of the type that ends in last.
int Source::typeStart(int last) const
{
    int i = last;
    while (i > 0 && (is(i, u"*") || is(i, u"&") || is(i, u"&&") || is(i, u"?") || is(i, u"const") || is(i, u"...")))
        --i;
    while (i > 0 && is(i, u"]") && m_t[i].match > 0)
        i = m_t[i].match - 1;
    if (is(i, u">")) {
        i = angleBack(i);
        if (i <= 0)
            return -1;
        --i;
    }
    if (!word(i) || reserved().contains(m_t[i].s))
        return -1;
    while (i > 1 && (is(i - 1, u"::") || is(i - 1, u".")) && word(i - 2))
        i -= 2;
    return i;
}

// Where the type that begins in a ends: at "=", ",", ")", "{" or the line's end.
int Source::typeEnd(int a, bool braces) const
{
    int angle = 0;
    for (int i = a; i < m_t.size(); ++i) {
        const QStringView s = m_t[i].s;
        if (i > a && m_t[i].first && has(Lines) && angle <= 0 && s != u"|" && !is(i - 1, u"|"))
            return i;
        if (s == u"<")
            ++angle;
        else if (s == u">")
            --angle;
        if (m_t[i].t == 'p' && (s == u"(" || s == u"[")) {
            i = shut(i);
            continue;
        }
        if (s == u"{" && braces && i == a) {
            i = shut(i);
            continue;
        }
        if (s == u"=" || s == u";" || s == u")" || s == u"]" || s == u"}" || s == u"{" || s == u":=" || (s == u"," && angle <= 0)
            || (s == u":" && has(Indented)) || (s == u"=>" && i > a) || s == u"where" || s == u"by")
            return i;
    }
    return int(m_t.size());
}

int Source::exprEnd(int a, bool header) const
{
    static const QSet<QStringView> goesOn = {
        u"+", u"-", u"*", u"/", u"%", u"&&", u"||", u"??", u"?:", u"?", u":", u"=", u"==", u"!=", u"<=", u">=", u"&", u"|", u",", u".", u"?.",
        u"->", u"::", u"=>", u"and", u"or", u"not", u"in", u"+=", u":=", u"&.", u"===", u"!==", u"await", u"new", u"\\"};
    static const QSet<QStringView> begins = {u".", u"?.", u"->", u"::", u"&&", u"||", u"??", u"?:", u"?", u":", u"&.", u"+", u"*", u"/", u"|", u"?->"};
    for (int i = a; i < m_t.size(); ++i) {
        const Token &t = m_t[i];
        if (i > a && t.first && has(Lines) && !begins.contains(t.s) && !goesOn.contains(m_t[i - 1].s))
            return i;
        if (t.t != 'p')
            continue;
        if (t.s == u"(" || t.s == u"[" || t.s == u"{") {
            if (header && t.s == u"{" && i > a)
                return i;
            i = shut(i);
        } else if (t.s == u")" || t.s == u"]" || t.s == u"}" || t.s == u";" || t.s == u"," || (t.s == u":" && has(Indented))) {
            return i;
        }
    }
    return int(m_t.size());
}

// The "(" of the function called name, past its <type parameters>.
int Source::params(int name) const
{
    int i = name + 1;
    if (is(i, u"<")) {
        i = angleOn(i);
        if (i < 0)
            return -1;
        ++i;
    } else if (is(i, u"[") && m_f->table != QLatin1String("cpp") && is(shut(i) + 1, u"(")) {
        i = shut(i) + 1;
    }
    return is(i, u"(") ? i : -1;
}

// --- classes -------------------------------------------------------------------

const QSet<QStringView> &classWords()
{
    static const QSet<QStringView> s = {u"class", u"struct", u"interface", u"enum", u"trait", u"object", u"record", u"protocol", u"extension",
                                        u"union", u"impl", u"type", u"namespace", u"module", u"actor", u"mixin", u"contract", u"library", u"data"};
    return s;
}

const QSet<QStringView> &modifiers()
{
    static const QSet<QStringView> s = {
        u"public", u"private", u"protected", u"internal", u"static", u"final", u"abstract", u"virtual", u"override", u"async", u"readonly",
        u"sealed", u"inline", u"explicit", u"constexpr", u"consteval", u"constinit", u"friend", u"open", u"lateinit", u"suspend", u"companion", u"fileprivate", u"weak",
        u"unowned", u"mutating", u"nonmutating", u"unsafe", u"extern", u"external", u"pub", u"partial", u"required", u"convenience", u"volatile",
        u"transient", u"synchronized", u"native", u"declare", u"infix", u"tailrec", u"mutable", u"export", u"implicit", u"lazy", u"late",
        u"covariant", u"factory", u"event", u"delegate", u"const", u"mut", u"indirect", u"optional", u"default", u"nonisolated", u"accessor", u"payable", u"view", u"pure"};
    return s;
}

void Source::classes()
{
    if (has(Indented) && m_f->table == QLatin1String("gdscript")) { // the file is a class
        Class c;
        c.name = QStringLiteral("@file");
        for (int i = 0; i + 1 < m_t.size(); ++i) {
            if (m_t[i].first && is(i, u"class_name"))
                c.name = str(i + 1);
            else if (m_t[i].first && m_t[i].col == 0 && is(i, u"extends"))
                c.bases.append(str(i + 1));
        }
        c.from = 0;
        c.to = int(m_t.size());
        indentedBody(c, -1);
        m_classes.insert(c.name, c);
    }
    for (int i = 0; i < m_t.size(); ++i) {
        if (m_t[i].t == 'w' && classWords().contains(m_t[i].s))
            classAt(i);
        // Go: func (s *Server) Start() error
        if (has(AfterType) && m_t[i].first && is(i, u"func") && is(i + 1, u"(") && m_t[i + 1].match > 0) {
            const int close = m_t[i + 1].match;
            int t = i + 2;
            if (word(t) && !is(t + 1, u")"))
                ++t;
            while (is(t, u"*"))
                ++t;
            if (!word(t) || !word(close + 1) || !is(close + 2, u"("))
                continue;
            Class &c = m_classes[str(t)];
            c.name = str(t);
            Member m;
            m.name = str(close + 1);
            m.call = true;
            const int end = shut(close + 2);
            m.type = text(end + 1, typeEnd(end + 1));
            if (m.type.startsWith(u'(')) // several results: the first
                m.type = m.type.mid(1, qMax(qsizetype(0), m.type.indexOf(u',') - 1));
            c.add(m);
        }
    }
}

int Source::classAt(int i)
{
    if (dot(i - 1) || is(i + 1, u"=") || is(i + 1, u"(") || is(i + 1, u")") || is(i + 1, u":"))
        return i;
    const QStringView kind = m_t[i].s;
    const QLatin1String table(m_f->table);
    const bool cpp = has(TypeFirst) && (table == QLatin1String("cpp") || table == QLatin1String("c"));
    if (kind == u"data" || (kind == u"module" && !has(Ends)) || (kind == u"namespace" && !cpp) || (kind == u"type" && !has(AfterType) && table != QLatin1String("javascript"))
        || (kind == u"object" && table != QLatin1String("kotlin") && table != QLatin1String("scala")) || (kind == u"record" && !has(TypeFirst))
        || (kind == u"library" && table != QLatin1String("solidity")) || (kind == u"union" && !cpp && table != QLatin1String("rust")))
        return i;
    int n = i + 1;
    if (is(n, u"class") || is(n, u"struct")) // enum class
        ++n;
    if (kind == u"impl" && is(n, u"<")) {
        n = angleOn(n);
        if (n < 0)
            return i;
        ++n;
    }
    Class c;
    c.from = i;
    c.enumeration = kind == u"enum" || (i > 0 && is(i - 1, u"enum"));

    if (has(Indented)) {
        if (!word(n) || !m_t[i].first)
            return i;
        c.name = str(n);
        int head = n;
        if (is(n + 1, u"(")) {
            const int close = shut(n + 1);
            for (int k = n + 2; k < close; ++k) {
                if (word(k) && m_t[k].up == n + 1 && (is(k + 1, u",") || is(k + 1, u")") || is(k + 1, u"[")) && !is(k - 1, u"="))
                    c.bases.append(str(k));
            }
            head = close;
        } else if (is(n + 1, u"extends")) {
            c.bases.append(str(n + 2));
        }
        while (head < m_t.size() && !is(head, u":"))
            ++head;
        if (head >= m_t.size())
            return i;
        static const QSet<QString> enums = {QStringLiteral("Enum"), QStringLiteral("IntEnum"), QStringLiteral("StrEnum"), QStringLiteral("Flag"), QStringLiteral("IntFlag")};
        for (const QString &b : std::as_const(c.bases))
            c.enumeration = c.enumeration || enums.contains(b);
        int e = head + 1;
        while (e < m_t.size() && !(m_t[e].first && m_t[e].up == m_t[i].up && m_t[e].col <= m_t[i].col))
            ++e;
        c.to = e;
        indentedBody(c, head);
        m_classes.insert(c.name, c);
        return i;
    }

    if (has(Ends)) {
        if (!m_t[i].first || !word(n) || m_f->table == QLatin1String("lua"))
            return i;
        while (is(n + 1, u"::") && word(n + 2))
            n += 2;
        c.name = str(n);
        if (is(n + 1, u"<") && word(n + 2)) {
            int b = n + 2;
            while (is(b + 1, u"::") && word(b + 2))
                b += 2;
            c.bases.append(str(b));
        }
        int e = n + 1;
        while (e < m_t.size() && !(m_t[e].first && m_t[e].col <= m_t[i].col && is(e, u"end")))
            ++e;
        c.to = e;
        endedBody(c, n + 1, e);
        m_classes.insert(c.name, c);
        return i;
    }

    // The head, up to the bracket that opens the body.
    int open = -1, equals = -1, paren = -1;
    for (int k = n; k < m_t.size() && k < n + 200; ++k) {
        if (is(k, u"{")) {
            open = k;
            break;
        }
        if (is(k, u"=")) {
            if (kind != u"type" || equals >= 0)
                return i;
            equals = k;
        }
        if (is(k, u"(")) {
            if (cpp)
                return i;
            if (paren < 0)
                paren = k;
            k = shut(k);
            continue;
        }
        if (is(k, u";") || is(k, u")") || is(k, u"}"))
            break;
        if (has(Lines) && k > n && m_t[k].first && !is(k, u":") && !is(k, u"{") && !is(k, u"(") && !is(k, u"extends") && !is(k, u"implements")
            && !is(k, u"with") && !is(k - 1, u",") && !is(k - 1, u":"))
            break;
    }
    if (kind == u"type" && table == QLatin1String("javascript")) {
        if (equals < 0 || !word(n))
            return i;
        if (!is(equals + 1, u"{")) { // another name for a type
            c.name = str(n);
            c.bases.append(readType(text(equals + 1, exprEnd(equals + 1))).name);
            if (!c.bases.first().isEmpty())
                m_classes.insert(c.name, c);
            return i;
        }
    }
    const int headEnd = open >= 0 ? open : paren >= 0 ? shut(paren) : -1;
    if (headEnd < 0)
        return i;
    int name = n;
    if (cpp) {
        // class EXPORT Foo final : public Base
        for (int k = n; k < headEnd && !is(k, u":") && !is(k, u"<"); ++k) {
            if (word(k) && !is(k, u"final") && !is(k, u"alignas"))
                name = k;
        }
        if (name == headEnd || !word(name)) {
            const int close = shut(headEnd); // typedef struct { ... } Foo;
            if (kind == u"namespace" || !word(close + 1))
                return i;
            name = close + 1;
        }
    }
    if (kind == u"impl") { // impl Trait for Foo
        for (int k = n; k < headEnd; ++k) {
            if (is(k, u"for"))
                name = k + 1;
        }
        while (is(name + 1, u"::") && word(name + 2))
            name += 2;
    }
    if (is(name, u"<")) // interface <T>... nothing to call it by
        return i;
    c.name = word(name) ? str(name) : QString();
    if (kind == u"object" && !word(n))
        c.name = QStringLiteral("Companion");
    if (c.name.isEmpty() || (reserved().contains(m_t[name].s) && kind != u"object"))
        return i;
    // What it takes from others: the names after ":", "extends"...
    bool taking = false;
    for (int k = name + 1; k < headEnd; ++k) {
        if (is(k, u"(")) {
            k = shut(k);
            continue;
        }
        if (is(k, u"<")) {
            const int e = angleOn(k);
            if (e > 0)
                k = e;
            continue;
        }
        if (is(k, u":") || is(k, u"extends") || is(k, u"implements") || is(k, u"with") || is(k, u"on")) {
            taking = true;
            continue;
        }
        if (is(k, u"where") || is(k, u"permits"))
            break;
        if (taking && word(k) && !modifiers().contains(m_t[k].s) && !is(k + 1, u"::") && !is(k + 1, u".") && !is(k - 1, u"@"))
            c.bases.append(str(k));
    }
    // data class Point(val x: Int), record Point(int x)
    if (paren > 0 && paren < headEnd + 1 && !cpp) {
        const int close = shut(paren);
        const bool all = kind == u"record" || table == QLatin1String("scala");
        int a = paren + 1;
        for (int k = a; k <= close && k < m_t.size(); ++k) {
            if (m_t[k].up == paren && (is(k, u"(") || is(k, u"[") || is(k, u"{"))) {
                k = shut(k);
                continue;
            }
            if (k != close && !is(k, u","))
                continue;
            Member m;
            bool field = all;
            for (int j = a; j < k; ++j) {
                field = field || is(j, u"val") || is(j, u"var");
                if (is(j, u":") && word(j - 1)) {
                    m.name = str(j - 1);
                    m.type = text(j + 1, qMin(k, typeEnd(j + 1)));
                    break;
                }
            }
            if (m.name.isEmpty() && has(TypeFirst) && word(k - 1) && k - 1 > a) {
                m.name = str(k - 1);
                m.type = text(a, k - 1);
            }
            if (field)
                c.add(m);
            a = k + 1;
        }
    }
    c.to = open >= 0 ? shut(open) : shut(paren);
    if (open >= 0)
        bracedBody(c, open);
    if (c.enumeration && (table == QLatin1String("java") || table == QLatin1String("kotlin"))) {
        for (const char *known : {"name", "ordinal"}) {
            Member m;
            m.name = QLatin1String(known);
            m.call = table == QLatin1String("java");
            m.type = QLatin1String(known) == QLatin1String("name") ? QStringLiteral("String") : QString();
            c.add(m);
        }
        Member m;
        m.name = QStringLiteral("values");
        m.call = m.itself = true;
        c.add(m);
    }
    // impl, extension and partial add to the same class.
    const auto old = m_classes.constFind(c.name);
    if (old != m_classes.cend()) {
        Class both = *old;
        const bool own = kind != u"impl" && kind != u"extension";
        for (const Member &m : std::as_const(c.members))
            both.add(m);
        both.bases += c.bases;
        if (own) {
            both.from = c.from;
            both.to = c.to;
        }
        both.enumeration = both.enumeration || c.enumeration;
        m_classes.insert(c.name, both);
    } else {
        m_classes.insert(c.name, c);
    }
    return i;
}

// Python and GDScript.
void Source::indentedBody(Class &c, int head)
{
    const int up = head < 0 ? -1 : m_t[head].up;
    int col = head < 0 ? 0 : -1;
    bool property = false, still = false;
    for (int i = head + 1; i < c.to; ++i) {
        const Token &t = m_t[i];
        if (t.first && t.up == up) {
            if (col < 0)
                col = t.col;
            if (is(i, u"@")) {
                const bool alone = !is(i + 2, u"var") && !is(i + 3, u"var");
                if (alone || head >= 0) {
                    property = property || is(i + 1, u"property") || is(i + 1, u"cached_property") || is(i + 3, u"setter");
                    still = still || is(i + 1, u"staticmethod") || is(i + 1, u"classmethod");
                    continue;
                }
            }
            if (t.col == col) {
                int k = i;
                while (is(k, u"@") || is(k, u"async") || is(k, u"static") || is(k, u"export") || is(k, u"onready") || is(k, u"cdef") || is(k, u"cpdef"))
                    ++k;
                Member m;
                if ((is(k, u"def") || is(k, u"func")) && word(k + 1)) {
                    m.name = str(k + 1);
                    m.call = !property;
                    m.itself = still;
                    const int open = params(k + 1);
                    int e = open < 0 ? k + 1 : shut(open);
                    if (is(e + 1, u"->")) {
                        const int stop = typeEnd(e + 2);
                        m.type = text(e + 2, stop);
                        e = stop - 1;
                    }
                    m.body = e + 1;
                    m.end = m.body;
                    while (m.end < c.to && !(m.end > m.body && m_t[m.end].first && m_t[m.end].up == up && m_t[m.end].col <= t.col))
                        ++m.end;
                    c.add(m);
                } else if (is(k, u"class") && word(k + 1)) {
                    m.name = str(k + 1);
                    m.isClass = true;
                    c.add(m);
                } else if (is(k, u"signal") || is(k, u"enum")) {
                    m.name = str(k + 1);
                    m.type = is(k, u"signal") ? QStringLiteral("Signal") : QString();
                    c.add(m);
                } else {
                    if (is(k, u"var") || is(k, u"const"))
                        ++k;
                    if (word(k) && (is(k + 1, u"=") || is(k + 1, u":") || is(k + 1, u":="))) {
                        m.name = str(k);
                        m.constant = c.enumeration;
                        m.itself = c.enumeration;
                        int e = k + 1;
                        if (is(e, u":")) {
                            e = typeEnd(k + 2);
                            m.type = text(k + 2, e);
                        }
                        if (is(e, u"=") || is(e, u":=")) {
                            m.from = e + 1;
                            m.to = exprEnd(e + 1);
                        }
                        if (head < 0 || !reserved().contains(m_t[k].s))
                            c.add(m);
                    }
                }
            }
            property = still = false;
        }
    }
    assigned(c, head + 1, c.to);
}

// this.name = value, in any of its functions
void Source::assigned(Class &c, int a, int e)
{
    for (int i = a; i + 3 < e; ++i) {
        if (!(is(i, u"self") || is(i, u"this") || is(i, u"cls")) || dot(i - 1) || !dot(i + 1) || !word(i + 2))
            continue;
        const bool typed = is(i + 3, u":") && has(Indented);
        if (!is(i + 3, u"=") && !typed && !(is(i + 3, u",") && m_t[i].first))
            continue;
        Member m;
        m.name = str(i + 2);
        int k = i + 3;
        if (typed) {
            k = typeEnd(i + 4);
            m.type = text(i + 4, k);
        }
        if (is(k, u"=")) {
            m.from = k + 1;
            m.to = exprEnd(k + 1);
        }
        c.add(m);
    }
}

// Ruby and Crystal.
void Source::endedBody(Class &c, int a, int e)
{
    for (int i = a; i < e; ++i) {
        if (m_t[i].t != 'w')
            continue;
        Member m;
        if (is(i, u"def") && m_t[i].first) {
            int n = i + 1;
            if (is(n, u"self") && is(n + 1, u".")) {
                m.itself = true;
                n += 2;
            }
            m.name = str(n);
            m.call = true;
            m.body = n + 1;
            if (is(n + 1, u"(") && shut(n + 1) < e)
                m.body = shut(n + 1) + 1;
            m.end = m.body;
            while (m.end < e && !(m_t[m.end].first && m_t[m.end].col <= m_t[i].col))
                ++m.end;
            if (m.name != u"initialize")
                c.add(m);
        } else if (m_t[i].first && (is(i, u"attr_accessor") || is(i, u"attr_reader") || is(i, u"attr_writer") || is(i, u"property") || is(i, u"getter") || is(i, u"has_many") || is(i, u"belongs_to") || is(i, u"scope"))) {
            for (int k = i + 1; k < e && !(m_t[k].first && !is(k - 1, u",")); ++k) {
                if (word(k) && (is(k - 1, u":") || is(k - 1, u",") || k == i + 1) && m_t[k].up == m_t[i].up) {
                    m.name = str(k);
                    // its value is that of @name
                    for (int j = a; j + 1 < e; ++j) {
                        if (m_t[j].s.size() == m.name.size() + 1 && m_t[j].s[0] == u'@' && m_t[j].s.mid(1) == m.name && is(j + 1, u"=")) {
                            m.from = j + 2;
                            m.to = exprEnd(j + 2);
                            break;
                        }
                    }
                    c.add(m);
                    m.from = m.to = -1;
                }
            }
        } else if (m_t[i].first && m_t[i].s[0].isUpper() && is(i + 1, u"=")) {
            m.name = str(i);
            m.itself = m.constant = true;
            m.from = i + 2;
            m.to = exprEnd(i + 2);
            c.add(m);
        }
    }
}

void Source::bracedBody(Class &c, int open)
{
    const QLatin1String table(m_f->table);
    const bool cpp = table == QLatin1String("cpp") || table == QLatin1String("c");
    const bool commas = table == QLatin1String("rust") || table == QLatin1String("javascript");
    const int close = shut(open);
    bool listing = c.enumeration && table != QLatin1String("swift") && table != QLatin1String("php") && table != QLatin1String("scala") && table != QLatin1String("haxe");
    const bool rustEnum = listing && table == QLatin1String("rust");
    if (listing) { // RED, GREEN(2), BLUE = 3;
        int i = open + 1;
        while (i < close) {
            if (is(i, u"@") || is(i, u"#")) {
                i = is(i + 1, u"[") ? shut(i + 1) + 1 : is(i + 2, u"(") ? shut(i + 2) + 1 : i + 2;
                continue;
            }
            if (is(i, u"[")) {
                i = shut(i) + 1;
                continue;
            }
            Member m;
            m.name = word(i) ? str(i) : QString();
            m.constant = m.itself = true;
            m.type = c.name;
            m.call = rustEnum && is(i + 1, u"(");
            c.add(m);
            while (i < close && !is(i, u",") && !is(i, u";"))
                i = is(i, u"(") || is(i, u"{") || is(i, u"[") ? shut(i) + 1 : i + 1;
            if (is(i, u";")) {
                ++i;
                break;
            }
            ++i;
        }
        open = i - 1;
        if (i >= close)
            return;
    }
    for (int i = open + 1; i < close;) {
        const QStringView s = m_t[i].s;
        if (m_t[i].t == 'p') {
            if (s == u"@") {
                i += 2;
                while (is(i, u".") && word(i + 1))
                    i += 2;
                if (is(i, u"(") && m_t[i].line == m_t[i - 1].line)
                    i = shut(i) + 1;
                continue;
            }
            if (s == u"#" && is(i + 1, u"[")) {
                i = shut(i + 1) + 1;
                continue;
            }
            if (s == u"[" && has(TypeFirst)) {
                i = shut(i) + 1;
                continue;
            }
            if (s != u"~" && s != u"*" && s != u"#" && s != u"(" && s != u"[") {
                ++i;
                continue;
            }
        }
        if (cpp) {
            static const QSet<QStringView> access = {u"public", u"private", u"protected", u"signals", u"Q_SIGNALS", u"slots", u"Q_SLOTS"};
            int k = i;
            while (oneOf(k, access))
                ++k;
            if (k > i && is(k, u":")) {
                i = k + 1;
                continue;
            }
            // A macro alone: Q_OBJECT, Q_PROPERTY(...)
            if (word(i) && s.size() > 3 && s.toString() == s.toString().toUpper() && s.contains(u'_')) {
                if (is(i + 1, u"(")) {
                    i = shut(i + 1) + 1;
                    continue;
                }
                if (i + 1 < m_t.size() && m_t[i + 1].first) {
                    ++i;
                    continue;
                }
            }
            if (s == u"template" && is(i + 1, u"<")) {
                const int e = angleOn(i + 1);
                i = e < 0 ? i + 2 : e + 1;
                continue;
            }
        }
        int e = i, body = -1, bodyEnd = -1, angle = 0;
        bool value = false;
        for (; e < close; ++e) {
            const Token &t = m_t[e];
            if (e > i && t.first && has(Lines) && !(e > 0 && (is(e - 1, u",") || is(e - 1, u"=") || is(e - 1, u"|") || is(e - 1, u"=>") || is(e - 1, u"->")
                                                              || is(e - 1, u":") || (modifiers().contains(m_t[e - 1].s) && !is(e - 1, u"default")) || is(e - 1, u".")))
                && !is(e, u"{") && !is(e, u".") && !is(e, u"?.") && !is(e, u"|") && !is(e, u":") && !is(e, u"="))
                break;
            if (t.t != 'p')
                continue;
            if (t.s == u"<" && !value)
                ++angle;
            else if (t.s == u">" && angle > 0)
                --angle;
            if (t.s == u"(" || t.s == u"[") {
                e = shut(e);
            } else if (t.s == u"{") {
                const bool type = is(e - 1, u":") || is(e - 1, u"|");
                if (value || type) {
                    e = shut(e);
                    continue;
                }
                body = e + 1;
                bodyEnd = shut(e);
                break;
            } else if (t.s == u"=" || t.s == u"=>") {
                value = true;
            } else if (t.s == u";" || t.s == u"}") {
                break;
            } else if (t.s == u"," && (commas || rustEnum) && angle <= 0) {
                break;
            } else if (t.s == u":" && cpp && e > i && is(e - 1, u")")) {
                // Foo() : m_a(1), m_b{2} { ... }
                while (e < close && !is(e, u";") && !(is(e, u"{") && (is(e - 1, u")") || is(e - 1, u"}"))))
                    e = is(e, u"(") || (is(e, u"{") && word(e - 1)) ? shut(e) + 1 : e + 1;
                --e;
            }
        }
        statement(c, i, qMin(e, close), body, bodyEnd);
        i = bodyEnd >= 0 ? bodyEnd + 1 : qMax(e, i + 1);
        if (bodyEnd >= 0 && is(i, u"=")) // int Size { get; } = 3;
            i = exprEnd(i + 1);
    }
    if (table == QLatin1String("javascript") || table == QLatin1String("php") || table == QLatin1String("haxe"))
        assigned(c, open + 1, close);
}

// One declaration inside a class: the words from a to e, and its body.
void Source::statement(Class &c, int a, int e, int body, int bodyEnd)
{
    const QLatin1String table(m_f->table);
    Member m;
    m.body = body;
    m.end = bodyEnd;
    while (a < e && modifiers().contains(m_t[a].s) && m_t[a].t == 'w') {
        if ((is(a + 1, u"(") && !is(a, u"pub")) || is(a + 1, u":") || is(a + 1, u"=") || is(a + 1, u"?"))
            break; // a field with that name
        m.itself = m.itself || is(a, u"static") || (is(a, u"const") && (table == QLatin1String("csharp") || table == QLatin1String("php") || table == QLatin1String("rust")));
        if (is(a, u"pub") && is(a + 1, u"("))
            a = shut(a + 1);
        ++a;
    }
    if (a >= e)
        return;
    if (body < 0 && word(a + 1) && (is(a, u"struct") || (is(a, u"enum") && has(TypeFirst)) || is(a, u"union"))) // struct Foo *next;
        ++a;
    const QStringView w = m_t[a].s;
    if (word(a) && classWords().contains(w) && word(a + 1) && !is(a + 1, u"in")) {
        int n = a + 1;
        if (is(n, u"class") || is(n, u"struct"))
            ++n;
        m.name = str(n);
        m.isClass = m.itself = true;
        m.body = -1;
        if (is(a, u"type") && table != QLatin1String("javascript"))
            return;
        c.add(m);
        return;
    }
    if (w == u"using" || w == u"typedef" || w == u"import" || w == u"init" || w == u"deinit" || w == u"operator" || w == u"~" || w == u"use")
        return;

    // fun name(x): Type
    if ((w == u"fun" || w == u"func" || w == u"fn" || w == u"def" || w == u"function") && a + 1 < e && !is(a + 1, u"(")) {
        int n = a + 1;
        if (is(n, u"&"))
            ++n;
        if (is(n, u"<"))
            n = angleOn(n) + 1;
        if (n <= 0 || !word(n) || is(n + 1, u"."))
            return;
        m.name = str(n);
        const int open = params(n);
        m.call = open >= 0;
        int k = open < 0 ? n + 1 : shut(open) + 1;
        if (table == QLatin1String("rust") && open >= 0) {
            int p = open + 1;
            while (is(p, u"&") || is(p, u"mut") || (p < m_t.size() && (m_t[p].t == 'c' || is(p, u"'"))) || (word(p) && is(p - 1, u"'")))
                ++p;
            m.itself = !is(p, u"self");
        }
        while (is(k, u"throws") || is(k, u"async") || is(k, u"rethrows"))
            ++k;
        if (is(k, u":") || is(k, u"->")) {
            const int stop = qMin(e, typeEnd(k + 1));
            m.type = text(k + 1, stop);
            k = stop;
        }
        if (is(k, u"=") && k < e) { // fun name() = value
            m.from = k + 1;
            m.to = e;
            m.body = -1;
        }
        if (!m.name.startsWith(u"__") || table != QLatin1String("php"))
            c.add(m);
        // __construct(private Foo $x)
        if (m.name == u"__construct" && open >= 0) {
            for (int p = open + 1; p < shut(open); ++p) {
                if (m_t[p].up != open || !(is(p, u"private") || is(p, u"public") || is(p, u"protected")))
                    continue;
                int q = p;
                while (q < shut(open) && !is(q, u",") && !is(q, u"="))
                    ++q;
                Member f;
                f.name = str(q - 1);
                f.type = text(is(p + 1, u"readonly") ? p + 2 : p + 1, q - 1);
                c.add(f);
                p = q;
            }
        }
        return;
    }
    if ((w == u"val" || w == u"var" || w == u"let") && !has(TypeFirst)) {
        const int n = a + 1;
        m.name = str(n);
        int k = n + 1;
        if (is(k, u":")) {
            const int stop = qMin(e, typeEnd(k + 1));
            m.type = text(k + 1, stop);
            k = stop;
        }
        if (is(k, u"=") && k < e) {
            m.from = k + 1;
            m.to = e;
        }
        m.body = -1;
        c.add(m);
        return;
    }
    if (w == u"case") {
        for (int k = a + 1; k < e; ++k) {
            if (is(k, u"(")) {
                k = shut(k);
                continue;
            }
            if (word(k) && (k == a + 1 || is(k - 1, u","))) {
                m.name = str(k);
                m.type = c.name;
                m.itself = m.constant = true;
                m.body = -1;
                c.add(m);
            }
        }
        return;
    }

    if (has(AfterType)) { // Go: a, b Type; Name(x) Type; *Base
        if (is(a, u"*") || (word(a) && (a + 1 >= e || m_t[a + 1].t == 's' || is(a + 1, u".")))) {
            const Type t = readType(text(a, e));
            if (t)
                c.bases.append(lastPart(t.name));
            return;
        }
        if (is(a + 1, u"(")) {
            m.name = str(a);
            m.call = true;
            m.type = text(shut(a + 1) + 1, e);
            c.add(m);
            return;
        }
        int k = a;
        while (is(k + 1, u",") && word(k + 2))
            k += 2;
        for (int n = a; n <= k; n += 2) {
            m.name = str(n);
            m.type = text(k + 1, e);
            m.body = -1;
            c.add(m);
        }
        return;
    }

    if (!has(TypeFirst)) { // name: Type = value, name(x): Type, get name()
        bool accessor = false;
        if ((is(a, u"get") || is(a, u"set")) && word(a + 1)) {
            accessor = true;
            ++a;
        }
        while (is(a, u"*") || is(a, u"#"))
            ++a;
        if (!word(a))
            return;
        m.name = str(a);
        const int open = params(a);
        if (open >= 0) {
            if (m.name == u"constructor") {
                for (int p = open + 1; p < shut(open); ++p) {
                    if (m_t[p].up != open || !(is(p, u"private") || is(p, u"public") || is(p, u"protected") || is(p, u"readonly")) || !word(p + 1))
                        continue;
                    int n = p + 1;
                    if (is(n, u"readonly"))
                        ++n;
                    Member f;
                    f.name = str(n);
                    int k = n + 1;
                    if (is(k, u"?"))
                        ++k;
                    if (is(k, u":"))
                        f.type = text(k + 1, typeEnd(k + 1));
                    c.add(f);
                    p = n;
                }
                return;
            }
            m.call = !accessor;
            const int k = shut(open) + 1;
            if (is(k, u":"))
                m.type = text(k + 1, qMin(e, typeEnd(k + 1, true)));
            c.add(m);
            return;
        }
        int k = a + 1;
        while (is(k, u"?") || is(k, u"!"))
            ++k;
        if (is(k, u":")) {
            const int stop = qMin(e, typeEnd(k + 1, true));
            if (is(k + 1, u"{")) { // an object described there
                Class inner;
                inner.name = QStringLiteral("{%1").arg(k + 1);
                inner.from = k + 1;
                inner.to = shut(k + 1);
                bracedBody(inner, k + 1);
                m.type = QStringLiteral("obj_%1").arg(k + 1);
                inner.name = m.type;
                m_classes.insert(inner.name, inner);
            } else {
                m.type = text(k + 1, stop);
                m.call = is(k + 1, u"(") && is(shut(k + 1) + 1, u"=>");
            }
            k = stop;
        }
        if (is(k, u"=") && k < e) {
            m.from = k + 1;
            m.to = e;
            m.call = is(k + 1, u"function") || is(k + 1, u"async") || (is(k + 1, u"(") && is(shut(k + 1) + 1, u"=>")) || is(k + 2, u"=>");
        }
        m.body = -1;
        if (k > a + 1 || is(a + 1, u";") || a + 1 >= e || body < 0)
            c.add(m);
        return;
    }

    // Type name = value, Type name(x) { ... }
    for (int k = a; k <= e && k < m_t.size(); ++k) {
        if (is(k, u"operator") || (is(k, u"delegate") && k == a))
            return;
        if (is(k, u"<")) {
            const int on = angleOn(k);
            if (on < 0 || on > e)
                return;
            // Foo<T> x, or name<T>(x)
            if (is(on + 1, u"(") && k > a + 1 && word(k - 1)) {
                m.name = str(k - 1);
                m.type = text(a, k - 1);
                m.call = true;
                c.add(m);
                return;
            }
            k = on;
            continue;
        }
        if (is(k, u"(") && k < e) {
            if (!word(k - 1) || k - 1 < a)
                return;
            m.name = str(k - 1);
            if (m.name == c.name || is(k - 2, u"~") || k - 1 == a) {
                if (table != QLatin1String("dart") || m.name == c.name || k - 1 != a)
                    return; // it builds it
            }
            const int after = shut(k) + 1;
            m.type = text(a, k - 1);
            m.call = true;
            if (is(after, u"->")) { // auto f() -> Type
                m.type = text(after + 1, qMin(e, typeEnd(after + 1)));
            } else if (is(a, u"auto") || is(a, u"var") || is(a, u"def")) {
                m.type.clear();
            }
            if (is(after, u"=>") && m.type.isEmpty()) {
                m.from = after + 1;
                m.to = e;
            }
            c.add(m);
            return;
        }
        if (is(k, u"[") && k > a && word(k - 1) && !is(k + 1, u"]")) { // int x[4]
            m.name = str(k - 1);
            m.type = text(a, k - 1) + u"[]";
            m.body = -1;
            if (k - 1 > a)
                c.add(m);
            return;
        }
        if (is(k, u"[")) {
            k = shut(k);
            continue;
        }
        const bool stop = k >= e || is(k, u"=") || is(k, u",") || is(k, u":") || is(k, u"=>") || is(k, u"{") || is(k, u";");
        if (!stop)
            continue;
        const int n = k - 1;
        if (n < a || !word(n))
            return;
        const bool getter = is(n - 1, u"get") && table == QLatin1String("dart");
        const int typeTo = getter ? n - 1 : n;
        if (typeTo <= a && !m.itself && table != QLatin1String("php"))
            return;
        m.name = str(n);
        m.type = text(a, typeTo);
        m.body = -1;
        if (guessed().contains(m.type))
            m.type.clear();
        if (is(k, u"=") && k < e) {
            m.from = k + 1;
            m.to = exprEnd(k + 1);
        } else if (is(k, u"=>")) {
            m.from = k + 1;
            m.to = e;
        }
        c.add(m);
        // int a = 1, *b;
        int j = is(k, u"=") ? exprEnd(k + 1) : k;
        while (is(j, u",") && j < e) {
            ++j;
            while (is(j, u"*") || is(j, u"&"))
                ++j;
            if (!word(j))
                break;
            m.name = str(j);
            m.from = m.to = -1;
            c.add(m);
            ++j;
            if (is(j, u"="))
                j = exprEnd(j + 1);
        }
        return;
    }
}

// The functions and names that belong to no class: for what a call gives and
// for what a module has.
void Source::loose()
{
    static const QSet<QStringView> fn = {u"def", u"function", u"fn", u"fun", u"func"};
    for (int i = 0; i + 1 < m_t.size(); ++i) {
        if (m_t[i].t != 'w')
            continue;
        const int up = m_t[i].up;
        const bool top = up < 0 && (!has(Indented | Ends) || m_t[i].col == 0 || (i > 0 && is(i - 1, u"local")));
        Member m;
        if (fn.contains(m_t[i].s) && !dot(i - 1)) {
            int n = i + 1;
            if (is(n, u"*"))
                ++n;
            if (is(n, u"<"))
                n = angleOn(n) + 1;
            if (n <= 0 || !word(n) || dot(n + 1) || (has(AfterType) && is(i + 1, u"(")))
                continue;
            m.name = str(n);
            m.call = true;
            m.shown = top || (is(i - 1, u"async") && m_t[i - 1].col == 0);
            const int open = params(n);
            int k = open < 0 ? n + 1 : shut(open) + 1;
            if (has(Indented) && !m.shown) {
                // the methods of a class are not functions of the file
                const int f = functionOf(i);
                if (f >= 0 && is(f, u"class"))
                    continue;
            }
            if (is(k, u":") && !has(Indented)) {
                m.type = text(k + 1, typeEnd(k + 1, true));
            } else if (is(k, u"->")) {
                m.type = text(k + 1, typeEnd(k + 1));
            } else if (has(AfterType) && !is(k, u"{") && k < m_t.size() && !m_t[k].first) {
                m.type = text(k, typeEnd(k));
                if (m.type.startsWith(u'('))
                    m.type = m.type.mid(1, qMax(qsizetype(0), m.type.indexOf(u',') - 1));
            }
            if (m.type.startsWith(u'{'))
                m.type.clear();
            if (!m.type.isEmpty())
                k = typeEnd(k + 1, true);
            if (is(k, u"=")) {
                m.from = k + 1;
                m.to = exprEnd(k + 1);
            }
            if (has(Indented) || has(Ends)) {
                m.body = k;
                m.end = k;
                while (m.end < m_t.size() && !(m.end > k && m_t[m.end].first && m_t[m.end].col <= m_t[is(i - 1, u"async") || is(i - 1, u"local") ? i - 1 : i].col))
                    ++m.end;
            } else if (is(k, u"{")) {
                m.body = k + 1;
                m.end = shut(k);
            }
            m_loose.add(m);
        } else if (top && has(TypeFirst) && is(i + 1, u"(") && i > 0 && (is(shut(i + 1) + 1, u"{") || is(shut(i + 1) + 1, u";"))) {
            const int a = typeStart(i - 1); // Foo make(int x)
            if (a < 0 || guessed().contains(m_t[a].s) || dot(i - 1))
                continue;
            m.name = str(i);
            m.call = true;
            m.type = text(a, i);
            m_loose.add(m);
        } else if (top && !has(TypeFirst) && word(i) && (is(i + 1, u"=") || is(i + 1, u":")) && (m_t[i].first || guessed().contains(m_t[i - 1].s))) {
            m.name = str(i);
            int k = i + 1;
            if (is(k, u":")) {
                k = typeEnd(i + 2);
                m.type = text(i + 2, k);
            }
            if (is(k, u"=")) {
                m.from = k + 1;
                m.to = exprEnd(k + 1);
            }
            if (!m.type.isEmpty() || m.from >= 0)
                m_loose.add(m);
        }
    }
    for (auto it = m_classes.cbegin(); it != m_classes.cend(); ++it) {
        Member m;
        m.name = it.key();
        m.isClass = true;
        if (part(m.name[0]) && !m.name.startsWith(u"obj_"))
            m_loose.add(m);
    }
}

// --- other files ----------------------------------------------------------------

// The files already read. They keep each other by path, so one that changes is
// read again for all that import it.
struct FileEntry {
    QDateTime time;
    qint64 size = 0;
    int checked = 0;
    SourcePtr source;
};
QHash<QString, FileEntry> &files()
{
    static QHash<QString, FileEntry> all;
    return all;
}
int &query() // each list asked for looks at a file once
{
    static int n = 0;
    return n;
}

SourcePtr sourceOf(const QString &path, int deep)
{
    FileEntry e = files().value(path);
    if (e.checked != query()) {
        const QFileInfo info(path);
        const bool there = info.isFile() && info.size() <= 1024 * 1024;
        if (!there || !e.source || e.time != info.lastModified() || e.size != info.size()) {
            e = {info.lastModified(), info.size(), 0, {}};
            QFile f(path);
            if (there && f.open(QIODevice::ReadOnly)) {
                const QString text = QString::fromUtf8(f.readAll());
                const int lang = syntax::languageForFile(info.fileName(), text.left(2000));
                if (const Family *family = familyOf(lang)) {
                    e.source = std::make_shared<Source>(lang, lang, family);
                    int state = syntax::startState(lang);
                    for (QString line : text.split(u'\n')) {
                        if (line.endsWith(u'\r'))
                            line.chop(1);
                        state = e.source->addLine(line, state);
                    }
                    e.source->finish();
                }
            }
        }
        e.checked = query();
        files().insert(path, e);
    }
    if (e.source && !e.source->m_followed && deep <= 2) {
        e.source->m_followed = true; // before: files that import each other
        e.source->follow(path, deep);
    }
    return e.source;
}

void Source::follow(const QString &path, int deep)
{
    if (path.isEmpty() || deep > 2)
        return;
    const QFileInfo info(path);
    m_dir = info.absolutePath();
    m_ext = info.suffix();
    const QString own = info.absoluteFilePath();
    int count = 0;
    auto open = [&](const QStringList &tries) -> QString {
        if (count >= 24)
            return {};
        for (const QString &t : tries) {
            const QString p = QDir::cleanPath(t);
            if (p == own || !QFileInfo(p).isFile())
                continue;
            ++count;
            if (sourceOf(p, deep + 1)) {
                if (!m_others.contains(p))
                    m_others.append(p);
                return p;
            }
        }
        return {};
    };
    const QLatin1String table(m_f->table);
    const bool cpp = table == QLatin1String("cpp") || table == QLatin1String("c");
    if (table == QLatin1String("python")) {
        for (int i = 0; i < m_t.size(); ++i) {
            if (!m_t[i].first || (!is(i, u"import") && !is(i, u"from")))
                continue;
            const bool from = is(i, u"from");
            int k = i + 1;
            while (k < m_t.size() && m_t[k].line == m_t[i].line) {
                int up = 0;
                while (is(k, u".") || is(k, u"...")) {
                    up += int(m_t[k].s.size());
                    ++k;
                }
                QStringList parts;
                while (word(k) && !is(k, u"import")) {
                    parts.append(str(k));
                    ++k;
                    if (!is(k, u"."))
                        break;
                    ++k;
                }
                QString dir = m_dir;
                for (int u = 1; u < up; ++u)
                    dir += QStringLiteral("/..");
                const QString rel = parts.join(u'/');
                QString alias = parts.join(u'.');
                if (is(k, u"as") && word(k + 1)) {
                    alias = str(k + 1);
                    k += 2;
                }
                if (!parts.isEmpty()) {
                    QStringList tries = {dir + u'/' + rel + u".py", dir + u'/' + rel + u"/__init__.py"};
                    if (!up)
                        tries += {dir + u"/../" + rel + u".py", dir + u"/../" + rel + u"/__init__.py"};
                    if (const QString s = open(tries); !s.isEmpty() && !from)
                        m_named.insert(alias, s);
                } else if (from && is(k, u"import")) { // from . import juego
                    for (int n = k + 1; n < m_t.size() && m_t[n].line == m_t[i].line; ++n) {
                        if (word(n)) {
                            if (const QString s = open({dir + u'/' + str(n) + u".py"}); !s.isEmpty())
                                m_named.insert(str(n), s);
                        }
                    }
                }
                if (from || !is(k, u","))
                    break;
                ++k;
            }
        }
    } else if (table == QLatin1String("javascript")) {
        for (int i = 1; i < m_t.size(); ++i) {
            if (m_t[i].t != 's' || !(is(i - 1, u"from") || is(i - 1, u"import") || (is(i - 1, u"(") && is(i - 2, u"require"))))
                continue;
            const QString rel = m_t[i].s.mid(1, qMax(qsizetype(0), m_t[i].s.size() - 2)).toString();
            if (!rel.startsWith(u'.'))
                continue;
            QStringList tries = {m_dir + u'/' + rel};
            QString bare = rel;
            if (bare.endsWith(u".js")) // written so in TypeScript too
                bare.chop(3);
            for (const char *end : {".ts", ".tsx", ".js", ".jsx", ".mjs", "/index.ts", "/index.tsx", "/index.js"})
                tries.append(m_dir + u'/' + bare + QLatin1String(end));
            const QString s = open(tries);
            if (s.isEmpty())
                continue;
            if (is(i - 1, u"from") && is(i - 3, u"as") && is(i - 4, u"*"))
                m_named.insert(str(i - 2), s);
            else if (is(i - 1, u"(") && is(i - 3, u"=") && word(i - 4))
                m_named.insert(str(i - 4), s);
        }
    } else if (cpp || table == QLatin1String("ruby") || table == QLatin1String("lua") || table == QLatin1String("dart") || table == QLatin1String("php")) {
        static const QRegularExpression include(QStringLiteral("^\\s*(?:#\\s*(?:include|import)|require_relative|import|(?:require|include)(?:_once)?|"
                                                               "local\\s+(\\w+)\\s*=\\s*require)\\s*\\(?\\s*(?:__DIR__\\s*\\.\\s*)?[\"']([^\"'<>]+)[\"']"));
        for (const QString &line : std::as_const(m_lines)) {
            if (!line.contains(u"include") && !line.contains(u"import") && !line.contains(u"require"))
                continue;
            const QRegularExpressionMatch m = include.match(line);
            if (!m.hasMatch())
                continue;
            QString rel = m.captured(2);
            QStringList tries = {m_dir + u'/' + rel};
            if (cpp)
                tries += {m_dir + u"/../" + rel, m_dir + u"/../include/" + rel, m_dir + u"/include/" + rel, m_dir + u"/../src/" + rel};
            else if (table == QLatin1String("ruby"))
                tries.append(m_dir + u'/' + rel + u".rb");
            else if (table == QLatin1String("lua"))
                tries.append(m_dir + u'/' + QString(rel).replace(u'.', u'/') + u".lua");
            const QString s = open(tries);
            if (!s.isEmpty() && !m.captured(1).isEmpty())
                m_named.insert(m.captured(1), s);
        }
    } else if (table == QLatin1String("go") || table == QLatin1String("swift")) {
        // The files of a folder are one package.
        const QStringList all = QDir(m_dir).entryList({QStringLiteral("*.") + m_ext}, QDir::Files);
        if (deep == 0 && all.size() <= 24) {
            for (const QString &f : all)
                open({m_dir + u'/' + f});
        }
    } else if (table == QLatin1String("rust")) {
        for (int i = 0; i + 2 < m_t.size(); ++i) {
            if (is(i, u"mod") && word(i + 1) && is(i + 2, u";"))
                open({m_dir + u'/' + str(i + 1) + u".rs", m_dir + u'/' + str(i + 1) + u"/mod.rs"});
        }
    }
}

Source::Found Source::find(const QString &name, int deep)
{
    if (name.isEmpty() || deep > 2)
        return {};
    const QString last = lastPart(name);
    auto it = m_classes.constFind(last);
    if (it != m_classes.cend())
        return {this, &*it};
    for (const QString &path : std::as_const(m_others)) {
        const SourcePtr s = sourceOf(path, deep + 1);
        if (s && s.get() != this) {
            if (const Found f = s->find(name, deep + 1); f.cls)
                return f;
        }
    }
    // Java and others: the class Foo is in Foo.java
    if (deep == 0 && has(Siblings) && !m_dir.isEmpty() && !m_missing.contains(last) && !last.isEmpty() && last[0].isUpper()) {
        m_missing.insert(last);
        const QString path = m_dir + u'/' + last + u'.' + m_ext;
        if (const SourcePtr s = sourceOf(path, 2); s && s.get() != this) {
            m_others.append(path);
            return s->find(name, 2);
        }
    }
    return {};
}

// --- what things are -------------------------------------------------------------

// The function or class the word is in, in languages without brackets.
int Source::functionOf(int i) const
{
    int col = -1;
    for (int k = i; k >= 0; --k) {
        const Token &t = m_t[k];
        if (!t.first || t.up >= 0)
            continue;
        if (col < 0) {
            col = t.col;
            if (k == i)
                continue;
            // The word is in this very line: its parameters are of the function.
        }
        int d = k;
        while (is(d, u"async") || is(d, u"static") || is(d, u"local"))
            ++d;
        const bool def = is(d, u"def") || is(d, u"func") || is(d, u"class") || is(d, u"function");
        const bool own = m_t[k].line == m_t[i].line || (m_t[i].up >= k);
        if (def && (t.col < col || (own && i > d + 1)))
            return d;
        if (t.col < col)
            col = t.col;
        if (col == 0 && t.col == 0 && !own)
            return -1;
    }
    return -1;
}

bool Source::visible(int i, int at, bool param) const
{
    if (has(Indented)) {
        const int f = functionOf(i);
        if (f < 0)
            return true;
        for (int g = at, n = 0; n < 12; ++n) {
            g = functionOf(g);
            if (g < 0)
                return false;
            if (g == f)
                return true;
        }
        return false;
    }
    if (has(Ends))
        return true;
    for (int u = m_t[i].up; u >= 0; u = m_t[u].up) {
        if (u < at && shut(u) >= at)
            return true;
        if (is(u - 1, u"const") || is(u - 1, u"let") || is(u - 1, u"var"))
            continue; // const { a, b } = ...
        if (is(u, u"{"))
            return false;
        // for (Foo x : all) { ... }, f(Foo x) { ... }, x => ...
        const int close = shut(u);
        for (int k = close + 1; k < m_t.size() && k < close + 40; ++k) {
            if (is(k, u"{"))
                return k < at && shut(k) >= at;
            if (is(k, u";") || is(k, u"}"))
                return param ? false : k >= at && close < at;
            if (is(k, u"=>") && k < at && exprEnd(k + 1) >= at)
                return true;
        }
    }
    return true;
}

Type Source::self(int at)
{
    const Class *best = nullptr;
    for (auto it = m_classes.cbegin(); it != m_classes.cend(); ++it) {
        if (it->from >= 0 && it->from <= at && it->to >= at && !it->name.startsWith(u"obj_") && (!best || it->from > best->from))
            best = &*it;
    }
    const QLatin1String table(m_f->table);
    // void Foo::method() { ... }, impl Foo { ... }
    for (int u = at < m_t.size() ? m_t[at].up : -1; u >= 0; u = m_t[u].up) {
        if (!is(u, u"{"))
            continue;
        if (best && best->from > u)
            break;
        for (int k = u - 1, n = 0; k > 0 && n < 120 && !is(k, u";") && !is(k, u"}") && !is(k, u"{"); --k, ++n) {
            if (table == QLatin1String("cpp") && is(k, u"::") && word(k - 1) && (is(k + 2, u"(") || is(k + 1, u"~")) && m_t[k].up == m_t[u].up)
                return simple(str(k - 1));
            if ((is(k, u"impl") || is(k, u"extension")) && m_t[k].up == m_t[u].up) {
                int name = k + 1;
                if (is(name, u"<"))
                    name = angleOn(name) + 1;
                for (int j = k; j < u; ++j) {
                    if (is(j, u"for"))
                        name = j + 1;
                }
                return simple(str(name));
            }
        }
    }
    return best ? simple(best->name) : Type();
}

Type Source::evaluate(const Member &m, const Type &of, const Class *cls)
{
    if (m.isClass)
        return {m.name, {}, true};
    if (!m.type.isEmpty()) {
        if (cls && (m.type == u"Self" || m.type == u"self" || m.type == u"static" || m.type == u"this" || m.type == u"&Self" || m.type == u"&mut Self"))
            return {of.name.isEmpty() ? cls->name : of.name, of.args, false};
        Type t = readType(m.type);
        if (!guessed().contains(t.name))
            return t;
    }
    if (m_budget-- <= 0)
        return {};
    if (m.from >= 0)
        return m.constant && cls && cls->enumeration ? simple(cls->name) : expression(m.from, qMin(m.to, int(m_t.size())));
    if (m.constant && cls)
        return simple(cls->name);
    if (m.body >= 0) {
        for (int i = m.body; i < m.end && i < m_t.size(); ++i) {
            if (!is(i, u"return") || (i + 1 < m_t.size() && m_t[i + 1].first))
                continue;
            if (const Type t = expression(i + 1, exprEnd(i + 1)))
                return t;
        }
        if (has(Ends) && m.end > m.body) { // Ruby gives its last line
            int k = qMin(m.end, int(m_t.size())) - 1;
            while (k > m.body && !m_t[k].first)
                --k;
            return expression(k, exprEnd(k));
        }
    }
    return {};
}

Type Source::memberType(const Type &t, const QString &name, int deep)
{
    if (!t || deep > 8 || m_budget-- <= 0)
        return {};
    if (t.name.startsWith(u"module ")) {
        const SourcePtr s = sourceOf(m_named.value(t.name.mid(7)), 1);
        if (!s)
            return {};
        s->m_budget = m_budget;
        const auto it = s->m_loose.byName.constFind(name);
        return it == s->m_loose.byName.cend() ? Type() : s->evaluate(s->m_loose.members[*it], {}, nullptr);
    }
    if (const Found f = find(t.name); f.cls) {
        const auto it = f.cls->byName.constFind(name);
        if (it != f.cls->byName.cend()) {
            const Member m = f.cls->members[*it];
            const Class cls = *f.cls;
            f.in->m_budget = qMax(f.in->m_budget, qMin(m_budget, 60));
            return f.in->evaluate(m, t, &cls);
        }
        if (t.itself && name == u"new") // Ruby
            return simple(t.name);
        const QStringList bases = f.cls->bases;
        for (const QString &b : bases) {
            if (b == t.name)
                continue;
            if (const Type r = memberType({b, {}, t.itself}, name, deep + 1))
                return r;
        }
        return {};
    }
    const KnownTypes &known = knownTypes(m_f->table);
    auto it = known.constFind(t.name);
    if (it == known.cend())
        it = known.constFind(lastPart(t.name));
    if (it == known.cend() && t.name == u"[]")
        it = known.constFind(m_f->table == QLatin1String("rust") ? QStringLiteral("Vec") : QStringLiteral("Array"));
    if (it != known.cend()) {
        for (const Known &k : *it) {
            if (k.name == name)
                return givenType(k.type, t);
        }
    }
    if (m_f->table == QLatin1String("rust") && !t.args.isEmpty()
        && (t.name == u"Box" || t.name == u"Rc" || t.name == u"Arc" || t.name == u"Ref" || t.name == u"MutexGuard"))
        return memberType(t.args.first(), name, deep + 1);
    return {};
}

Type Source::functionType(const QString &name)
{
    const auto it = m_loose.byName.constFind(name);
    if (it != m_loose.byName.cend()) {
        const Member m = m_loose.members[*it];
        if (m.call)
            return evaluate(m, {}, nullptr);
    }
    for (const QString &path : std::as_const(m_others)) {
        const SourcePtr s = sourceOf(path, 1);
        if (!s)
            continue;
        const auto o = s->m_loose.byName.constFind(name);
        if (o != s->m_loose.byName.cend() && s->m_loose.members[*o].call) {
            s->m_budget = 60;
            return s->evaluate(Member(s->m_loose.members[*o]), {}, nullptr);
        }
    }
    const KnownTypes &known = knownTypes(m_f->table);
    for (const Known &k : known.value(QStringLiteral("()"))) {
        if (k.name == name)
            return readType(k.type);
    }
    return {};
}

// What a loop takes out of it.
Type Source::element(const Type &t)
{
    if (!t)
        return {};
    const QString n = lastPart(t.name);
    if (n == QLatin1String(m_f->text) || n == u"String" || n == u"str")
        return simple(QLatin1String(m_f->text));
    if (n == u"range")
        return simple(QLatin1String(m_f->integer));
    if (n == u"TextIOWrapper" || n == u"file")
        return simple(QStringLiteral("str"));
    return t.args.value(0);
}

// What a method gives when it is not known whose it is: strip() is always of a
// text, and gives another.
Type Source::onlyOne(const QString &method)
{
    Type out;
    for (auto it = m_classes.cbegin(); it != m_classes.cend(); ++it) {
        const auto m = it->byName.constFind(method);
        if (m == it->byName.cend())
            continue;
        if (out)
            return {};
        const Class c = *it;
        out = evaluate(c.members[*m], simple(c.name), &c);
        if (!out)
            return {};
        break;
    }
    if (out)
        return out;
    const KnownTypes &known = knownTypes(m_f->table);
    QString given;
    for (auto it = known.cbegin(); it != known.cend(); ++it) {
        for (const Known &k : *it) {
            if (k.name != method || !k.call)
                continue;
            if (k.type.isEmpty() || k.type.contains(u'$'))
                return {};
            if (!given.isEmpty() && k.type != given) { // of a text, before any other
                if (given == QLatin1String(m_f->text))
                    continue;
                if (k.type != QLatin1String(m_f->text))
                    return {};
            }
            given = k.type;
        }
    }
    return readType(given);
}

// name(...), Foo(...), new Foo(...): what the call that opens there gives.
Type Source::called(int open)
{
    int f = open - 1;
    QList<Type> args;
    if (is(f, u"!") && has(ColonType)) // format!(...)
        --f;
    if (is(f, u">")) {
        const int lt = angleBack(f);
        if (lt <= 0)
            return {};
        args = readType(QString(u'X' + text(lt, f + 1))).args;
        f = lt - 1;
        if (is(f, u"::"))
            --f;
    } else if (is(f, u"]") && m_t[f].match > 0 && !is(m_t[f].match - 1, u"=")) {
        const int lb = m_t[f].match; // [Foo](), Foo[int]()
        if (!word(lb - 1))
            return readType(text(lb, f + 1));
        args = readType(QString(u'X' + text(lb, f + 1))).args;
        f = lb - 1;
    }
    if (!word(f) || (reserved().contains(m_t[f].s) && !dot(f - 1)))
        return {};
    const QString name = str(f);
    if (dot(f - 1)) {
        const Type r = valueOf(f - 2);
        Type t = r ? memberType(r, name) : onlyOne(name);
        if (t.itself)
            t.itself = false; // module.Foo()
        if (!t && !name.isEmpty() && name[0].isUpper() && find(name).cls)
            t = simple(name); // ns::Foo(), Outer.Inner()
        if (!t && !args.isEmpty() && (name.startsWith(u"GetComponent") || name == u"AddComponent" || name.startsWith(u"FindObject")))
            t = args.first(); // body.GetComponent<Foo>()
        if (t.args.isEmpty() && !args.isEmpty())
            t.args = args;
        return t;
    }
    if (name == u"super") {
        const Type s = self(open);
        const Found c = find(s.name);
        return c.cls && !c.cls->bases.isEmpty() ? simple(c.cls->bases.first()) : Type();
    }
    if (is(f - 1, u"new") || find(name).cls) {
        return {name, args, false};
    }
    if (name.startsWith(u"GetComponent") && !args.isEmpty())
        return args.first();
    if (name == u"useState" && is(open + 1, u")") && args.isEmpty())
        return {};
    // go: make([]int, 0), new(Foo)
    if (has(AfterType) && (name == u"make" || name == u"new"))
        return readType(text(open + 1, typeEnd(open + 1)));
    if (Type t = functionType(name)) {
        t.itself = false;
        if (!args.isEmpty())
            t.args = args;
        else if (t.args.isEmpty() && !is(open + 1, u")") && (name.endsWith(u"Of") || name == u"sorted" || name == u"list" || name == u"reversed" || name == u"Some" || name == u"Ok"
                                                             || name == u"List" || name == u"Seq" || name == u"Vector" || name == u"Array" || name == u"Set" || name == u"set" || name == u"append")) {
            const Type first = expression(open + 1, exprEnd(open + 1));
            const bool copies = name == u"sorted" || name == u"list" || name == u"reversed" || name == u"set";
            if (name == u"append")
                return first;
            if (first)
                t.args = copies ? first.args : QList<Type>{first};
        }
        return t;
    }
    if (has(Implicit)) { // a method of its own class
        if (const Type t = memberType(self(open), name))
            return t;
    }
    // A type of the language: ArrayList(), std::string()
    if (knownTypes(m_f->table).contains(name) && name != u"file")
        return {name, args, false};
    // Imported from somewhere, and called like a class.
    if (name[0].isUpper() && !has(AfterType))
        return {name, args, false};
    return {};
}

Type Source::valueOf(int e)
{
    if (e < 0 || e >= m_t.size() || m_budget-- <= 0 || m_deep > 40)
        return {};
    struct Deep {
        int &n;
        explicit Deep(int &v) : n(v) { ++n; }
        ~Deep() { --n; }
    } deep(m_deep);
    while (e > 0 && m_t[e].t == 'p' && (is(e, u"?") || is(e, u"!") || is(e, u"!!")))
        --e;
    const Token &t = m_t[e];
    if (t.t == 's')
        return simple(QLatin1String(m_f->text));
    if (t.t == 'n')
        return simple(QLatin1String(t.s.contains(u'.') && !t.s.endsWith(u'.') ? m_f->real : m_f->integer));
    if (t.t == 'c')
        return {};
    if (t.t == 'p') {
        if (t.match < 0)
            return {};
        const int open = t.match;
        const Token *b = open > 0 ? &m_t[open - 1] : nullptr;
        // Something before the bracket, in the same expression.
        const bool after = b && !(m_t[open].first && has(Lines)) && !(b->t == 'w' && reserved().contains(b->s) && !dot(open - 2))
            && (b->t == 'w' || b->t == 's' || b->s == u")" || b->s == u"]" || b->s == u">" || (b->s == u"}" && t.s != u"}") || (b->s == u"!" && word(open - 2)));
        if (t.s == u")") {
            if (after && (b->t == 'w' || b->s == u">" || b->s == u"]" || b->s == u"!"))
                return called(open);
            if (b && (b->s == u")" || b->s == u"]"))
                return {};
            return expression(open + 1, e);
        }
        if (t.s == u"]") {
            if (b && b->s == u"!" && word(open - 2)) // vec![1, 2]
                return {QLatin1String(m_f->list), {expression(open + 1, exprEnd(open + 1))}, false};
            if (after && b->s != u">") {
                const Type of = valueOf(open - 1);
                for (int k = open + 1; k < e; ++k) {
                    if (m_t[k].up == open && (is(k, u":") || is(k, u"..") || is(k, u"..=")))
                        return of; // a slice
                }
                if (of.itself && !of.args.isEmpty())
                    return of;
                if (of.args.size() > 1)
                    return of.args[1];
                if (lastPart(of.name) == QLatin1String(m_f->text) || of.name == u"String" || of.name == u"string")
                    return m_f->traits & Chars ? Type() : simple(of.name);
                return of.args.value(0);
            }
            if (open + 1 == e)
                return simple(QLatin1String(m_f->list));
            const int end = exprEnd(open + 1);
            const QString kind = m_f->map[0] && (is(end, u":") || is(end, u"=>")) ? QLatin1String(m_f->map) : QLatin1String(m_f->list);
            Type item;
            for (int k = open + 1; k < e; ++k) { // [f(x) for x in all]
                if (m_t[k].up == open && is(k, u"for") && has(Indented))
                    item = expression(open + 1, k);
            }
            if (!item)
                item = expression(open + 1, qMin(end, e));
            if (kind.isEmpty())
                return {};
            if (kind == QLatin1String(m_f->map) && is(end, u":"))
                return {kind, {item, expression(end + 1, exprEnd(end + 1))}, false};
            return {kind, item ? QList<Type>{item} : QList<Type>{}, false};
        }
        if (t.s == u"}") {
            if (has(Trailing) && after && (word(open - 1) || b->s == u")")) { // list.filter { ... }
                if (b->s == u")")
                    return called(m_t[open - 1].match);
                if (dot(open - 2))
                    return memberType(valueOf(open - 3), str(open - 1));
            }
            return expression(open, e + 1);
        }
        return {};
    }

    // A word.
    const QString name = t.s.toString();
    if (dot(e - 1)) {
        if (is(e - 1, u"::") || is(e - 1, u".")) { // std::string, os.path
            int a = e;
            while (a > 1 && dot(a - 1) && word(a - 2))
                a -= 2;
            const KnownTypes &known = knownTypes(m_f->table);
            const QString whole = text(a, e + 1);
            if (whole.contains(u'.') && known.contains(whole))
                return {whole, {}, true};
        }
        const Type r = valueOf(e - 2);
        Type of = memberType(r, name);
        if (!of && is(e - 1, u"::") && (find(name).cls || knownTypes(m_f->table).contains(name)))
            of = {name, {}, true};
        if (!of && name == u"value" && !r.args.isEmpty())
            return r.args.first();
        if (!of && !name.isEmpty() && name[0].isUpper() && find(name).cls)
            of = {name, {}, true};
        return of;
    }
    static const QSet<QString> own = {QStringLiteral("self"), QStringLiteral("this"), QStringLiteral("cls"), QStringLiteral("Self")};
    if (own.contains(name)) {
        Type s = self(e);
        // self of an object written in place: { a: 1, f() { this. } }
        if (has(Literals)) {
            for (int u = t.up; u >= 0; u = m_t[u].up) {
                if (!is(u, u"{") || is(u - 1, u")") || is(u - 1, u"=>"))
                    continue;
                const Found c = find(s.name);
                if (c.cls && c.cls->from > u)
                    break;
                if (is(u - 1, u"=") || is(u - 1, u":") || is(u - 1, u"(") || is(u - 1, u"return") || is(u - 1, u"default"))
                    return object(u, u":");
            }
        }
        if (s)
            s.itself = name == u"cls" || name == u"Self";
        return s;
    }
    if (name == u"super" || name == u"base" || name == u"parent") {
        const Found c = find(self(e).name);
        if (c.cls && !c.cls->bases.isEmpty())
            return simple(c.cls->bases.first());
    }
    if (reserved().contains(t.s) && name != u"of" && name != u"from" && name != u"get" && name != u"set" && name != u"match" && name != u"end")
        return {};
    if (find(name).cls && (!name[0].isLower() || is(e + 1, u"::")))
        return {name, {}, true};
    bool declared = false;
    if (const Type v = variable(name, e, &declared))
        return v;
    if (declared)
        return {};
    if (m_named.contains(name))
        return {QStringLiteral("module ") + name, {}, true};
    if (has(Implicit)) {
        if (const Type v = memberType(self(e), name))
            return v;
    }
    if (m_f->table == QLatin1String("ruby")) { // a method called without brackets
        if (const Type v = memberType(self(e), name))
            return v;
        if (const Type v = functionType(name))
            return v;
    }
    if (find(name).cls)
        return {name, {}, true};
    if (knownTypes(m_f->table).contains(name))
        return {name, {}, true};
    return {};
}

// What the words from a to b give.
Type Source::expression(int a, int b)
{
    b = qMin(b, int(m_t.size()));
    if (m_budget-- <= 0 || m_deep > 40)
        return {};
    bool await = false;
    while (a < b && (is(a, u"await") || is(a, u"&") || is(a, u"*") || is(a, u"-") || is(a, u"mut") || is(a, u"move") || is(a, u"try") || is(a, u"yield")
                     || is(a, u"ref") || (is(a, u"?") && is(a - 1, u"try")) || (is(a, u"!") && is(a - 1, u"try")) || is(a, u"co_await") || is(a, u"const") || is(a, u"static"))) {
        await = await || is(a, u"await") || is(a, u"co_await");
        ++a;
    }
    if (a >= b)
        return {};
    if (is(a, u"!") || is(a, u"not"))
        return simple(QStringLiteral("bool"));
    ++m_deep;
    struct Back {
        int &n;
        ~Back() { --n; }
    } back{m_deep};

    static const QSet<QStringView> logic = {u"==", u"!=", u"&&", u"<=", u">=", u"===", u"!==", u"in", u"is", u"instanceof"};
    for (int k = a; k < b; ++k) {
        const Token &t = m_t[k];
        if (t.t == 'p' && (t.s == u"(" || t.s == u"[" || t.s == u"{")) {
            k = shut(k);
            continue;
        }
        if (t.s == u"<" && angleOn(k) > 0 && angleOn(k) < b) {
            k = angleOn(k);
            continue;
        }
        if (k == a)
            continue;
        const QStringView s = t.s;
        if (s == u"as" || s == u"satisfies" || s == u"to") {
            if (s == u"to")
                continue;
            int n = k + 1;
            while (is(n, u"?") || is(n, u"!"))
                ++n;
            if (is(n, u"const"))
                return expression(a, k);
            return readType(text(n, b));
        }
        if (s == u"if" && has(Indented))
            return expression(a, k);
        if (s == u"or" || s == u"||" || s == u"??" || s == u"?:") {
            const Type t1 = expression(a, k);
            return t1 && t1.name != u"bool" ? t1 : expression(k + 1, b);
        }
        if (s == u"?" && !is(k + 1, u".") && !is(k + 1, u")") && k + 1 < b && !dot(k + 1)) {
            const int e = exprEnd(k + 1);
            for (int j = k + 1; j < b && j < e; ++j) {
                if (is(j, u"(") || is(j, u"[") || is(j, u"{"))
                    j = shut(j);
                else if (is(j, u":")) {
                    const Type t1 = expression(k + 1, j);
                    return t1 ? t1 : expression(j + 1, b);
                }
            }
        }
        if (s == u"=>" || s == u"lambda")
            return {};
        if (logic.contains(s) || s == u"and" || s == u"<" || (s == u">" && !is(k - 1, u"-")))
            return simple(QStringLiteral("bool"));
        if (s == u".." || s == u"..=" || (s == u"..." && k > a))
            return simple(QStringLiteral("range"));
        if (s == u"=") // a = b = value
            return expression(k + 1, b);
        if (t.t == 'p' && (s == u"+" || s == u"-" || s == u"*" || s == u"/" || s == u"%" || s == u"|" || s == u"&") && !is(k - 1, u"("))
            return s == u"%" && m_t[a].t != 's' ? simple(QLatin1String(m_f->integer)) : expression(a, k);
    }

    // new Foo<Bar>(...), new int[3]
    if (is(a, u"new")) {
        int k = a + 1;
        while (k < b && !is(k, u"(") && !is(k, u"[") && !is(k, u"{"))
            ++k;
        const bool call = is(k, u"(");
        if (call && shut(k) + 1 < b)
            return valueOf(b - 1);
        const Type t = readType(text(a + 1, k));
        return is(k, u"[") ? Type{QStringLiteral("Array"), {t}, false} : t;
    }
    // (Foo) x
    if (is(a, u"(") && has(TypeFirst) && shut(a) + 1 < b && (word(shut(a) + 1) || is(shut(a) + 1, u"(")) && word(a + 1))
        return readType(text(a + 1, shut(a)));

    if (is(b - 1, u"}")) {
        const int open = m_t[b - 1].match;
        if (open == a) {
            if (has(Literals))
                return object(a, m_f->table == QLatin1String("lua") ? u"=" : u":");
            if (has(Indented) || (m_f->table == QLatin1String("dart"))) {
                const int end = exprEnd(a + 1);
                if (a + 1 == b - 1 || is(end, u":"))
                    return {QLatin1String(m_f->map), a + 1 == b - 1 ? QList<Type>{} : QList<Type>{expression(a + 1, end), expression(end + 1, exprEnd(end + 1))}, false};
                return {m_f->table == QLatin1String("dart") ? QStringLiteral("Set") : QStringLiteral("set"), {expression(a + 1, end)}, false};
            }
            return m_f->map[0] ? simple(QLatin1String(m_f->map)) : Type();
        }
        // Foo{...}, []Foo{...}, map[string]int{}
        if (open > a && !has(Trailing) && !is(a, u"function") && !is(a, u"async") && !is(a, u"class") && !is(a, u"if") && !is(a, u"match") && !is(a, u"switch")
            && !is(a, u"func") && !is(a, u"unsafe") && !is(open - 1, u")"))
            return readType(text(a, open));
        if (!has(Trailing))
            return {};
    }
    if (is(a, u"function") || is(a, u"async") || is(a, u"class") || is(a, u"lambda") || is(a, u"func") || (is(a, u"if") && !has(Trailing)))
        return {};
    Type t = valueOf(b - 1);
    if (await && (t.name == u"Promise" || t.name == u"Task" || t.name == u"Future"))
        return t.args.value(0);
    return t;
}

// { name: value, method() { ... } }
Type Source::object(int open, QStringView sign)
{
    Class c;
    c.name = QStringLiteral("obj_%1").arg(open);
    if (m_classes.contains(c.name))
        return simple(c.name);
    c.from = open;
    c.to = shut(open);
    for (int i = open + 1; i < c.to && i < m_t.size();) {
        Member m;
        while ((is(i, u"async") || is(i, u"get") || is(i, u"set") || is(i, u"*")) && (word(i + 1) || is(i + 1, u"*"))) {
            m.shown = true;
            ++i;
        }
        if (is(i, u"...")) { // the fields of another one
            const Type t = expression(i + 1, exprEnd(i + 1));
            if (t)
                c.bases.append(t.name);
        } else if (word(i) || m_t[i].t == 's') {
            m.name = str(i);
            if (m_t[i].t == 's')
                m.name = m.name.mid(1, qMax(qsizetype(0), m.name.size() - 2));
            const bool plain = std::all_of(m.name.cbegin(), m.name.cend(), [](QChar ch) { return part(ch) || ch == u'$'; });
            if (is(i + 1, sign)) {
                m.from = i + 2;
                m.to = exprEnd(i + 2);
                m.call = is(i + 2, u"function") || is(i + 2, u"async") || (is(i + 2, u"(") && is(shut(i + 2) + 1, u"=>")) || is(i + 3, u"=>");
            } else if (is(i + 1, u"(")) {
                m.call = true;
                const int body = shut(i + 1) + 1;
                if (is(body, u"{")) {
                    m.body = body + 1;
                    m.end = shut(body);
                }
            } else if (is(i + 1, u",") || is(i + 1, u"}")) {
                m.from = i;
                m.to = i + 1;
            } else {
                m.name.clear();
            }
            if (plain && (sign == u":" || m.from >= 0))
                c.add(m);
        }
        while (i < c.to && i < m_t.size() && !is(i, u",") && !is(i, u";"))
            i = is(i, u"(") || is(i, u"{") || is(i, u"[") ? shut(i) + 1 : i + 1;
        ++i;
    }
    m_classes.insert(c.name, c);
    return simple(c.name);
}

// The object whose method is called there: all.forEach( -> all
Type Source::receiverOf(int method)
{
    if (is(method, u")") && m_t[method].match > 0)
        method = m_t[method].match - 1;
    if (!word(method) || !dot(method - 1))
        return {};
    return valueOf(method - 2);
}

// The parameter of a function written in a call: all.map(x => x.)
Type Source::lambdaParam(int open, int index)
{
    const int method = open - 1;
    if (!word(method) || !dot(method - 1))
        return {};
    const QString m = str(method);
    if (m == u"addEventListener" && index == 0)
        return simple(QStringLiteral("Event"));
    if (m == u"then" && index == 0)
        return receiverOf(method).args.value(0);
    if (m == u"catch")
        return simple(QStringLiteral("Error"));
    if ((m == u"reduce" || m == u"fold") && index == 0)
        return {};
    const Type of = receiverOf(method);
    if ((m == u"forEach" || m == u"ForEach") && of.args.size() > 1)
        return of.args.value(m_f->table == QLatin1String("javascript") ? 1 - qMin(index, 1) : index);
    if (index == 1 && m != u"sort" && m != u"reduce" && m != u"fold" && m != u"toSorted")
        return simple(QLatin1String(m_f->integer));
    return element(of);
}

// Whether the word i is given a value or a type there, and which.
bool Source::declaration(int i, Type *out, bool *param)
{
    const int p = i - 1, n = i + 1;
    if (dot(p))
        return false;
    const int up = m_t[i].up;
    const QLatin1String table(m_f->table);
    *param = false;
    static const QSet<QStringView> fn = {u"def", u"function", u"fn", u"fun", u"func", u"constructor", u"init"};

    // The parameters of a function.
    if (up >= 0 && is(up, u"(") && (is(p, u"(") || is(p, u",") || is(p, u"*") || is(p, u"mut") || is(p, u"&"))) {
        int f = up - 1;
        if (is(f, u">"))
            f = qMax(0, angleBack(f) - 1);
        const bool def = (word(f) && (fn.contains(m_t[f].s) || (f > 0 && (fn.contains(m_t[f - 1].s) || dot(f - 1) || is(f - 1, u")")))));
        const bool arrow = is(shut(up) + 1, u"=>") || (is(shut(up) + 1, u"->") && !def);
        const bool method = !has(Indented | Ends | TypeFirst | AfterType) && is(shut(up) + 1, u"{") && word(f) && !reserved().contains(m_t[f].s);
        if (arrow || (def && fn.contains(m_t[f].s)) || (def && f > 0 && (fn.contains(m_t[f - 1].s) || is(f - 1, u")"))) || method) {
            *param = true;
            int k = n;
            if (is(k, u"?"))
                ++k;
            if (is(k, u":")) {
                const int e = typeEnd(k + 1);
                *out = readType(text(k + 1, e));
                k = e;
            } else if (has(AfterType)) {
                int t = i;
                while (is(t + 1, u",") && word(t + 2) && !is(t + 3, u")"))
                    t += 2;
                *out = readType(text(t + 1, typeEnd(t + 1)));
                return true;
            }
            if (!*out && is(k, u"="))
                *out = expression(k + 1, exprEnd(k + 1));
            if (!*out && arrow && m_t[up].up >= 0 && is(m_t[up].up, u"(")) {
                int index = 0;
                for (int q = up + 1; q < i; ++q)
                    index += is(q, u",") && m_t[q].up == up;
                *out = lambdaParam(m_t[up].up, index);
            }
            return true;
        }
    }
    // x => ..., it -> ..., |x|
    if (is(n, u"=>") && !(is(p, u",") && !is(up, u"(")) && !is(p, u"{") && table != QLatin1String("php") && table != QLatin1String("rust") && !(table == QLatin1String("scala") && is(p, u"case"))) {
        *param = true;
        if (up >= 0 && is(up, u"("))
            *out = lambdaParam(up, 0);
        return true;
    }
    if (is(n, u"->") && has(TypeFirst | Trailing) && (is(p, u"(") || is(p, u"{") || is(p, u",")) && !is(p, u"->")) {
        *param = true;
        if (is(up, u"("))
            *out = lambdaParam(up, 0);
        else if (is(up, u"{"))
            *out = element(receiverOf(up - 1));
        return true;
    }
    if (is(p, u"|") && (is(n, u"|") || is(n, u",")) && (table == QLatin1String("rust") || table == QLatin1String("ruby"))) {
        *param = true;
        int f = p - 1;
        if (is(f, u"do") || is(f, u"{"))
            --f;
        else if (is(f, u"("))
            --f;
        if (is(f, u"move"))
            f -= 2;
        const Type of = receiverOf(f);
        *out = of.args.size() > 1 && table == QLatin1String("ruby") ? of.args.first() : element(of);
        return true;
    }

    if (is(n, u"in") || (is(n, u"of") && table == QLatin1String("javascript"))) {
        static const QSet<QStringView> loop = {u"for", u"const", u"let", u"var", u"foreach", u"final", u"async"};
        int f = p;
        while (is(f, u"(") || oneOf(f, guessed()) || is(f, u"&"))
            --f;
        if (oneOf(p, loop) || oneOf(f, loop)) {
            const int e = exprEnd(n + 1, true);
            *out = element(expression(n + 1, e));
            return true;
        }
    }
    if (is(p, u",") && is(n, u"in") && has(Indented)) { // for i, x in enumerate(all), for k, v in d.items()
        int f = i;
        int index = 0;
        while (is(f - 1, u",") && word(f - 2)) {
            f -= 2;
            ++index;
        }
        if (is(f - 1, u"for") && index == 1) {
            const int e = exprEnd(n + 1);
            if (is(n + 1, u"enumerate") && is(n + 2, u"("))
                *out = element(expression(n + 3, exprEnd(n + 3)));
            else if (is(e - 1, u")") && is(e - 3, u"items"))
                *out = valueOf(e - 5).args.value(1);
            return true;
        }
    }

    if (is(p, u"as") && has(Indented)) {
        int s = p;
        while (s > 0 && !m_t[s].first && !(is(s, u",") && m_t[s].up == up))
            --s;
        if (is(s, u",") || is(s, u"with") || is(s, u"async")) {
            *out = expression(is(s, u"async") ? s + 2 : s + 1, p);
            return true;
        }
        if (is(s, u"except")) {
            *out = is(s + 1, u"(") ? readType(str(s + 2)) : readType(text(s + 1, p));
            return true;
        }
        if (is(s, u"import")) {
            const QString module = text(s + 1, p);
            *out = m_named.contains(str(i)) ? Type{QStringLiteral("module ") + str(i), {}, true} : Type{module, {}, true};
            return true;
        }
        if (is(s, u"from")) {
            *out = {str(p - 1), {}, true};
            return true;
        }
    }
    if (is(p, u"import") || (is(p, u",") && has(Indented))) { // from os import path
        int s = p;
        while (s > 0 && !m_t[s].first)
            --s;
        if (is(s, u"from")) {
            int m = s + 1;
            while (m < i && !is(m, u"import"))
                ++m;
            const KnownTypes &known = knownTypes(m_f->table);
            const QString whole = text(s + 1, m) + u'.' + str(i);
            if (known.contains(whole))
                *out = {whole, {}, true};
            else if (find(str(i)).cls || (known.contains(str(i)) && !m_named.contains(str(i))))
                *out = {str(i), {}, true};
            else if (m_named.contains(str(i)))
                *out = {QStringLiteral("module ") + str(i), {}, true};
            return true;
        }
        if (is(s, u"import") && is(p, u"import"))
            return false;
    }

    // [x, setX] = useState(...)
    if (is(up, u"[") && has(Literals) && is(up - 1, u"const") && is(shut(up) + 1, u"=")) {
        const int c = shut(up) + 2;
        const int call = params(c);
        if (is(c, u"useState") && call > 0 && is(p, u"[")) {
            if (is(c + 1, u"<"))
                *out = readType(text(c + 2, angleOn(c + 1)));
            else
                *out = expression(call + 1, exprEnd(call + 1));
        }
        return true;
    }

    // name: Type
    if (has(ColonType) && (is(n, u":") || ((is(n, u"?") || is(n, u"!")) && is(n + 1, u":"))) && !is(p, u"?")) {
        const int k = is(n, u":") ? n : n + 1;
        const bool named = p < 0 || oneOf(p, guessed()) || modifiers().contains(m_t[p].s) || (m_t[i].first && !is(up, u"{") && !is(up, u"["))
            || (is(up, u"{") && !has(Literals)) || (is(p, u"(") && !has(Indented)) || (is(p, u",") && is(up, u"(") && !has(Indented));
        if (named) {
            const int e = typeEnd(k + 1, true);
            if (has(Literals) && is(k + 1, u"{")) {
                Class c;
                c.name = QStringLiteral("obj_%1").arg(k + 1);
                c.from = k + 1;
                c.to = shut(k + 1);
                bracedBody(c, k + 1);
                m_classes.insert(c.name, c);
                *out = simple(c.name);
                return true;
            }
            *out = readType(text(k + 1, e));
            if (!*out && is(e, u"="))
                *out = expression(e + 1, exprEnd(e + 1));
            return true;
        }
    }

    // Type name
    if (has(TypeFirst) && p >= 0
        && (is(n, u"=") || is(n, u";") || is(n, u",") || is(n, u")") || is(n, u":") || is(n, u"(") || is(n, u"{") || is(n, u"[") || is(n, u"in")
            || (has(Lines) && n < m_t.size() && m_t[n].first))) {
        const int a = typeStart(p);
        const bool begins = a == 0 || (a > 0 && (m_t[a].first || is(a - 1, u"(") || is(a - 1, u",") || is(a - 1, u";") || is(a - 1, u"{") || is(a - 1, u"}")
                                                 || is(a - 1, u":") || is(a - 1, u"<") || modifiers().contains(m_t[a - 1].s) || is(a - 1, u"]") || is(a - 1, u"?")
                                                 || oneOf(a - 1, guessed()) || is(a - 1, u"struct") || is(a - 1, u"foreach") || is(a - 1, u"enum")));
        const bool sum = (is(p, u"*") || is(p, u"&")) && !(a >= 0 && (m_t[a].first || is(a - 1, u"(") || is(a - 1, u",") || is(a - 1, u";") || is(a - 1, u"{")
                                                                     || is(a - 1, u"const") || is(a - 1, u"static") || is(a - 1, u"struct")));
        if (a >= 0 && begins && !sum && !(is(n, u"(") && up < 0)) {
            const QStringView first = m_t[a].s;
            if (guessed().contains(first)) {
                if (is(n, u"=") || is(n, u"{") || is(n, u"("))
                    *out = expression(n + 1, exprEnd(n + 1));
                else if (is(n, u":") || is(n, u"in"))
                    *out = element(expression(n + 1, exprEnd(n + 1)));
            } else {
                *out = readType(text(a, i));
                if (is(n, u"[") && *out)
                    *out = Type{QStringLiteral("Array"), {*out}, false};
            }
            *param = is(up, u"(");
            return true;
        }
    }

    // name Type
    if (has(AfterType)) {
        if (is(p, u"var") && !is(n, u"=")) {
            *out = readType(text(n, typeEnd(n)));
            return true;
        }
        if (is(n, u",") || is(n, u":=") || is(n, u"=")) { // a, err := f()
            int s = i, index = 0;
            while (is(s - 1, u",") && word(s - 2)) {
                s -= 2;
                ++index;
            }
            int k = i;
            while (is(k + 1, u",") && word(k + 2))
                k += 2;
            if ((is(k + 1, u":=") || is(k + 1, u"=")) && (m_t[s].first || is(s - 1, u"for") || is(s - 1, u"if") || is(s - 1, u"var") || is(s - 1, u";"))) {
                if (is(k + 2, u"range")) {
                    const Type of = expression(k + 3, exprEnd(k + 3, true));
                    *out = index == 0 ? (of.args.size() > 1 ? of.args[0] : simple(QStringLiteral("int"))) : of.args.value(of.args.size() > 1 ? 1 : 0);
                    return true;
                }
                int a = k + 2;
                for (int q = 0; q < index && a < m_t.size(); ++q) {
                    const int e = exprEnd(a);
                    if (!is(e, u",")) { // several results of a call
                        *out = index == (k - s) / 2 && (str(i) == u"err" || str(i) == u"error") ? simple(QStringLiteral("error")) : Type();
                        return true;
                    }
                    a = e + 1;
                }
                *out = expression(a, exprEnd(a));
                return true;
            }
        }
        return false;
    }

    // a, b = 1, 2
    if ((is(n, u",") || is(p, u",")) && has(Lines) && up < 0 && has(Indented | Ends)) {
        int s = i, index = 0;
        while (is(s - 1, u",") && word(s - 2)) {
            s -= 2;
            ++index;
        }
        int k = i;
        while (is(k + 1, u",") && word(k + 2))
            k += 2;
        if ((m_t[s].first || is(s - 1, u"local")) && is(k + 1, u"=")) {
            int a = k + 2;
            for (int q = 0; q < index; ++q) {
                const int e = exprEnd(a);
                if (!is(e, u","))
                    return true;
                a = e + 1;
            }
            *out = expression(a, exprEnd(a));
            return true;
        }
    }
    // name = value
    if (is(n, u"=") || is(n, u":=")) {
        if (up >= 0 && is(up, u"(") && has(Indented | TypeFirst | Ends))
            return false; // f(name=value)
        *out = expression(n + 1, exprEnd(n + 1));
        return true;
    }
    if (is(p, u"(") && is(p - 1, u"catch") && table == QLatin1String("javascript")) {
        *out = simple(QStringLiteral("Error"));
        return true;
    }
    if (is(p, u"=>") && table == QLatin1String("ruby")) { // rescue Foo => e
        *out = readType(str(p - 1));
        return true;
    }
    if (is(p, u"as") && table == QLatin1String("php")) { // foreach ($all as $x)
        *out = element(valueOf(p - 1));
        return true;
    }
    return false;
}

Type Source::variable(const QString &name, int at, bool *declared)
{
    *declared = false;
    // it, in Kotlin
    if ((name == u"it" || name == u"_1") && has(Trailing)) {
        for (int u = m_t[at].up; u >= 0; u = m_t[u].up) {
            if (is(u, u"{"))
                return element(receiverOf(u - 1));
        }
    }
    auto look = [&](int i, Type *t, bool *param) {
        if (m_t[i].t != 'w' || m_t[i].s != name)
            return false;
        t->name.clear();
        t->args.clear();
        return declaration(i, t, param) && visible(i, at, *param);
    };
    for (int i = at - 1; i >= 0 && m_budget > 0; --i) {
        Type t;
        bool param = false;
        if (!look(i, &t, &param))
            continue;
        // "x = x.trim()" asks for the x before it.
        *declared = true;
        if (t)
            return t;
        if (param)
            return {};
    }
    for (int i = at + 1; i < m_t.size() && m_budget > 0; ++i) {
        Type t;
        bool param = false;
        if (!look(i, &t, &param) || param)
            continue;
        *declared = true;
        if (t)
            return t;
    }
    if (*declared)
        return {};
    for (const QString &path : std::as_const(m_others)) {
        const SourcePtr s = sourceOf(path, 1);
        if (!s)
            continue;
        const auto o = s->m_loose.byName.constFind(name);
        if (o != s->m_loose.byName.cend() && !s->m_loose.members[*o].call) {
            s->m_budget = 60;
            return s->evaluate(Member(s->m_loose.members[*o]), {}, nullptr);
        }
    }
    return {};
}

// --- the list --------------------------------------------------------------------

bool Source::gather(const Type &t, QStringView sign, Members &out, QSet<QString> &seen, int deep)
{
    if (!t || deep > 8)
        return false;
    auto offer = [&](const QString &name, Kind kind, int rank) {
        if (!seen.contains(name)) {
            seen.insert(name);
            out.all.append({name, kind, rank + (name.startsWith(u'_') ? 1 : 0)});
        }
    };
    auto of = [&](const QList<Member> &all, bool enumeration) {
        bool itself = false;
        for (const Member &m : all)
            itself = itself || (m.itself && (!m.isClass || m_f->table != QLatin1String("cpp")));
        for (const Member &m : all) {
            if (!m.shown || (has(Statics) && t.itself != m.itself && !(t.itself && !itself)))
                continue;
            if (enumeration && !t.itself && m.constant)
                continue;
            if (has(Indented) && m.name.startsWith(u"__") && m.name.endsWith(u"__"))
                continue;
            offer(m.name, m.isClass ? syntax::Type : m.call ? syntax::Function : m.constant ? syntax::Constant : syntax::Variable, deep * 2);
        }
    };
    if (t.name.startsWith(u"module ")) {
        const SourcePtr s = sourceOf(m_named.value(t.name.mid(7)), 1);
        if (!s)
            return false;
        for (const Member &m : std::as_const(s->m_loose.members)) {
            if (m.shown)
                offer(m.name, m.isClass ? syntax::Type : m.call ? syntax::Function : syntax::Variable, 0);
        }
        return true;
    }
    // What a pointer keeps.
    static const QSet<QString> holders = {QStringLiteral("unique_ptr"), QStringLiteral("shared_ptr"), QStringLiteral("optional"), QStringLiteral("QPointer"),
                                          QStringLiteral("QSharedPointer"), QStringLiteral("QScopedPointer")};
    if (sign == u"->" && holders.contains(lastPart(t.name)) && !t.args.isEmpty())
        return gather(t.args.first(), u".", out, seen, deep);
    if (m_f->table == QLatin1String("rust") && !t.args.isEmpty() && (t.name == u"Box" || t.name == u"Rc" || t.name == u"Arc") && !t.itself)
        gather(t.args.first(), sign, out, seen, deep);

    if (const Found f = find(t.name); f.cls) {
        const Class c = *f.cls;
        of(c.members, c.enumeration);
        for (const QString &b : c.bases) {
            if (lastPart(b) != c.name && !(f.in->find(b).cls ? f.in : this)->gather({b, {}, t.itself}, sign, out, seen, deep + 1))
                m_partial = true; // it takes from a class that is not here
        }
        if (m_f->table == QLatin1String("ruby") && t.itself)
            offer(QStringLiteral("new"), syntax::Function, 0);
        if (m_f->table == QLatin1String("ruby") && !t.itself)
            gather(simple(QStringLiteral("Object")), sign, out, seen, deep + 2);
        return true;
    }
    const KnownTypes &known = knownTypes(m_f->table);
    auto it = known.constFind(t.name);
    if (it == known.cend())
        it = known.constFind(lastPart(t.name));
    if (it == known.cend() && t.name == u"[]")
        it = known.constFind(m_f->table == QLatin1String("rust") ? QStringLiteral("Vec") : QStringLiteral("Array"));
    if (it == known.cend())
        return false;
    const bool anyItself = std::any_of(it->cbegin(), it->cend(), [](const Known &k) { return k.itself; });
    for (const Known &k : *it) {
        if (anyItself && k.itself != t.itself && !(m_f->table == QLatin1String("cpp")))
            continue;
        offer(k.name, k.call ? syntax::Function : k.name[0].isUpper() && m_f->table != QLatin1String("csharp") && m_f->table != QLatin1String("go") ? syntax::Constant : syntax::Variable, deep * 2);
    }
    if (m_f->table == QLatin1String("rust")
        && (t.name == u"Iterator" || t.name == u"Vec" || t.name == u"String" || t.name == u"str") && !t.itself && !seen.contains(QStringLiteral("clone")))
        offer(QStringLiteral("clone"), syntax::Function, deep * 2);
    if (m_f->table == QLatin1String("java") && !t.itself && !anyItself)
        gather(simple(QStringLiteral("Object")), sign, out, seen, t.name == u"Object" ? 9 : deep + 2);
    return true;
}

int Source::before(int line, int col) const
{
    int lo = 0, hi = int(m_t.size());
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        const Token &t = m_t[mid];
        if (t.line < line || (t.line == line && t.col < col))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo - 1;
}

Members Source::members(int at)
{
    Members out;
    m_budget = 3000;
    m_deep = 0;
    if (!dot(at) || at == 0)
        return out;
    QSet<QString> seen;
    if (const Type t = valueOf(at - 1))
        out.known = gather(t, m_t[at].s, out, seen, 0) || !out.all.isEmpty();
    if (out.known && !out.all.isEmpty() && !m_partial)
        return out;
    const bool some = out.known && !out.all.isEmpty();
    // Not known what it is: what the file asks of the same name, and then
    // what it asks of any other.
    out.known = some;
    const QString name = word(at - 1) ? str(at - 1) : QString();
    for (const bool same : {true, false}) {
        if (same ? name.isEmpty() : some)
            continue;
        for (int i = 1; i + 1 < m_t.size(); ++i) {
            if (!dot(i) || i == at || !word(i + 1) || (same && !is(i - 1, name)) || m_t[i + 1].line != m_t[i].line)
                continue;
            const QString m = str(i + 1);
            if (seen.contains(m) || m.size() < 2)
                continue;
            seen.insert(m);
            out.all.append({m, is(i + 2, u"(") ? syntax::Function : syntax::Variable, same ? (some ? 3 : 0) : 4});
        }
    }
    return out;
}

} // namespace

int memberDot(const QString &line, int col, int lang)
{
    const Family *f = familyOf(lang);
    if (col < 1 || col > line.size())
        return -1;
    const QChar last = line[col - 1], before = col > 1 ? line[col - 2] : QChar();
    int from = -1;
    if (last == u'.') {
        if (before == u'.' || (!f && !syntax::traits(lang).nameWords))
            return -1;
        from = col - 1;
        if (before == u'?' || before == u'&')
            --from;
    } else if (f && ((last == u'>' && before == u'-') || (last == u':' && before == u':'))) {
        const QLatin1String t(f->table);
        const bool arrow = last == u'>';
        const bool uses = t == QLatin1String("cpp") || t == QLatin1String("php") || (t == QLatin1String("c") && arrow)
            || (!arrow && (t == QLatin1String("rust") || t == QLatin1String("ruby")));
        if (!uses)
            return -1;
        from = col - 2;
        if (arrow && from > 0 && line[from - 1] == u'?')
            --from;
    } else if (f && last == u':' && qstrcmp(f->table, "lua") == 0) {
        from = col - 1;
    }
    if (from <= 0)
        return from < 0 ? -1 : (line.left(from).trimmed().isEmpty() ? from : -1);
    // After a number it is part of it.
    int i = from - 1;
    while (i >= 0 && (line[i].isLetterOrNumber() || line[i] == u'_'))
        --i;
    if (i + 1 < from && line[i + 1].isDigit())
        return -1;
    return from;
}

Members membersAt(const QTextBlock &b, int col, int fileLang, int lang, const QString &path)
{
    Members out;
    const int from = memberDot(b.text(), col, lang);
    if (from < 0)
        return out;
    ++query();
    if (files().size() > 200)
        files().clear();
    static const Family other = {"", "", Lines, "", "", "", "", ""};
    const Family *family = familyOf(lang);
    if (!family)
        family = &other;
    Source s(fileLang, lang, family);
    QTextBlock first = b;
    for (int i = 0; i < 4000 && first.previous().isValid(); ++i)
        first = first.previous();
    const QTextBlock above = first.previous();
    int state = above.isValid() && above.userState() >= 0 ? above.userState() : syntax::startState(fileLang);
    int line = 0, here = 0;
    qsizetype size = 0;
    for (QTextBlock t = first; t.isValid() && line < 8000 && size < 2000000; t = t.next(), ++line) {
        if (t == b)
            here = line;
        const QString text = t.text();
        size += text.size();
        state = s.addLine(text, state);
    }
    s.finish();
    s.follow(path, 0);
    const int dot = s.before(here, from + 1);
    if (dot < 0)
        return out;
    out = s.members(dot);
    out.from = b.position() + from;
    return out;
}

} // namespace code

// Syntax highlighting for fenced code blocks and files of code.
//
// Each language is a small table (keywords, types, comment and string rules)
// fed to a hand-written line scanner, so highlighting costs one pass per
// visible change and nothing at startup. Multi-line constructs (block
// comments, template and triple-quoted strings, markup tags) carry over
// through an integer state, the way QSyntaxHighlighter expects.
#pragma once

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace syntax {

enum Kind {
    Plain, Keyword, Type, String, Number, Comment, Function, Meta, Constant,
    Variable, Tag, Attribute, Operator, Inserted, Deleted, KindCount
};

// In a colour put by Highlighter: the Kind it stands for.
constexpr int KindProp = QTextFormat::UserProperty + 90;

struct Span {
    int start;
    int length;
    Kind kind;
};

struct Palette {
    QColor colors[KindCount];
    // Inks for the rest of the text, from the theme: links (and wiki links,
    // footnotes), inline code and math. Invalid means the document's own colour.
    QColor link, code, math;
};
Palette palette(bool dark);

struct Word {
    QString text;
    Kind kind;
};

// What the editor needs to know to help writing a language.
struct Traits {
    QString lineComment;              // the first of them
    QStringList lineComments;
    QString blockOpen, blockClose;
    QStringList opens, closes;        // words that indent and that go back
    bool colonIndent = false;
    bool prose = false;               // text with marks: wrapped, spell checked
    bool tabs = false, twoSpaces = false; // how it is usually indented
    bool noCase = false;
    bool singleQuotes = false, doubleQuotes = false, backticks = false, brackets = false;
    bool starComments = false;        // the lines of a block comment start with *
    bool dashWords = false;           // names may have hyphens
    bool nameWords = false;           // names in the text are worth suggesting
    bool tags = false;                // has <tags>: markup, and JSX in JavaScript
};

int languageCount();
QString languageId(int lang);        // canonical fence name ("python")
QString languageName(int lang);      // display name ("Python")
int findLanguage(QStringView fence); // by name or alias, case-insensitive; -1 if unknown
// Display name for a fence info string: the language name when known, the
// string itself otherwise and empty for no language.
QString displayName(QStringView fence);

bool isCommon(int lang);             // shown first in menus
// The language of a file by its name; -1 for notes and unknown names.
int languageForName(const QString &fileName);
// The same, looking also at how the text starts: endings that several
// languages share (.h, .m, .pl), "#!" lines and XML headers.
int languageForFile(const QString &fileName, const QString &head);
// The state before the first line of a whole file (a PHP file starts as HTML).
int startState(int lang);
// The language in force after a line that left that state: the JavaScript or
// CSS inside a page, or lang itself.
int languageAt(int lang, int state);
bool isMarkup(int lang);
bool insideTag(int lang, int state);
const Traits &traits(int lang);
const QList<Word> &words(int lang);  // what the language brings, by name

// Highlights one line. `state` is what the previous line returned (0 at the
// start of a block); the return value is the state for the next line.
int highlightLine(int lang, QStringView line, int state, QList<Span> *out);

} // namespace syntax

// One highlighter per document: code blocks (or the whole text, in a file of
// code) get syntax colours and, when enabled, the rest gets spell checking.
class Highlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit Highlighter(QTextDocument *doc);

    // language: the one the whole text is written in; -1 for a note.
    void setOptions(bool spell, const syntax::Palette &palette, int language = -1);
    bool spellEnabled() const { return m_spell; }
    void highlightAll();

protected:
    void highlightBlock(const QString &text) override;

private:
    void markSpelling(const QString &text);

    bool m_spell = false;
    int m_language = -1;
    QTextCharFormat m_formats[syntax::KindCount];
    QColor m_colors[syntax::KindCount];
    QColor m_link, m_code, m_math;
};

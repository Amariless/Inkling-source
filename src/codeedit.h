// Help for writing code in a plain text view: indentation, pairs of brackets,
// comments and the words to suggest. Everything works on the text and the
// colours Highlighter gave it, so it costs nothing until a key asks for it.
#pragma once

#include "syntax.h"

#include <QListWidget>
#include <QTextBlock>
#include <QTextCursor>

namespace code {

// What the character at col is: Plain when it has no colour.
syntax::Kind kindAt(const QTextBlock &b, int col);
// The caret at col is inside a string or a comment.
bool quoted(const QTextBlock &b, int col);
// The language at the caret: a page may hold JavaScript or CSS.
int languageAt(const QTextBlock &b, int col, int fileLang);

// One level of indentation: what the file already uses or, when it has none
// yet, what the language usually has.
QString indentUnit(const QTextDocument *doc, int lang, int width, bool spaces);

// Enter: the same indentation, one level more after an opening bracket or
// word, and the pair around the caret opened in three lines.
void newLine(QTextCursor &c, int fileLang, const QString &unit);
// Before the character that ends a word ("end", "else") alone in its line, or
// after a closing bracket: the line goes back to the level it closes.
bool alignClosingWord(QTextCursor &c, int fileLang);
void alignClosingBracket(QTextCursor &c);
// Backspace in the indentation: one level less. False when it is not there.
bool backspaceIndent(QTextCursor &c, const QString &unit);

// Tab: to the next stop, in place of what is selected.
void indentTab(QTextCursor &c, const QString &unit);
// The lines of the selection one level in or out; out, also that of the caret.
// False when there are none to move and Tab is to be written.
bool indentLines(QTextCursor &c, bool outdent, const QString &unit);
// What is pasted where only the indentation is written: its own does not add
// to it, and the rest of its lines follow the first.
QString pasted(const QTextCursor &c, QString text, int fileLang);

// The bracket that pairs with the one at pos, or -1.
int matchingBracket(const QTextDocument *doc, int pos);

// The closing tag for the one that a ">" at the caret would end, or nothing.
QString closingTag(const QTextCursor &c, int fileLang);

// Puts the lines of the selection in a comment, or takes them out of it.
bool toggleComment(QTextCursor &c, int fileLang);

struct Typed {
    int start = -1;      // where the word being written begins
    QString text;
    QList<syntax::Word> words;
};
// The words that may follow what is written before the caret; after a dot, the
// methods and fields of what is before it. path: where the file is.
Typed suggestions(const QTextCursor &c, int fileLang, int minLength, const QString &path = {});
// The caret is right after a dot ("->", "::") that asks for them.
bool afterDot(const QTextCursor &c, int fileLang);

// The list under the caret.
class Popup : public QListWidget
{
public:
    explicit Popup(QWidget *editor);
    // where: the start of the word, in the editor's coordinates.
    void show(const Typed &typed, const QRect &where, const QFont &font, const syntax::Palette &palette);
    bool handleKey(int key);         // moves the selection
    const Typed &typed() const { return m_typed; }
    bool chosen() const { return m_moved; }

private:
    Typed m_typed;
    bool m_moved = false;
};

} // namespace code

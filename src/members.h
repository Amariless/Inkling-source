// What may be written after a dot: the methods and fields of what is before it.
// Found out from the text alone, with nothing to install: the classes,
// variables and imports of the file, the files of the same project it imports,
// and a table with the types and modules each language brings.
#pragma once

#include "syntax.h"

#include <QTextBlock>

namespace code {

struct Members {
    int from = -1;       // where the dot (or "->", "::") begins; -1: there is none
    bool known = false;  // it is known what is before it
    struct Member {
        QString name;
        syntax::Kind kind;
        int rank;        // its own first, then what it takes from others
    };
    QList<Member> all;
};

// Where the dot that ends at col begins, or -1 when that is not one.
int memberDot(const QString &line, int col, int lang);
// The members for the name that begins at col in b. path: where the file is,
// to follow what it imports; empty when it is not saved.
Members membersAt(const QTextBlock &b, int col, int fileLang, int lang, const QString &path);

} // namespace code

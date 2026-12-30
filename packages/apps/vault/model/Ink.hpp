// Gives source code its colours for Quick Look: comments, texts, numbers and the words of the language.
#pragma once
#include <QString>

namespace Ink {
    QString html(const QString& code, const QString& mime, bool dark); // for a Text with StyledText
}

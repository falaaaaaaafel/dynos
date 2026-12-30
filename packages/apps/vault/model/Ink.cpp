#include "Ink.hpp"

#include <QRegularExpression>
#include <QSet>

// One pass from left to right: what begins first wins, so a "//" inside a text is no comment.
QString Ink::html(const QString& code, const QString& mime, bool dark) {
    static const QSet<QString> words = {
        "if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue", "return", "function", "def", "class", "struct", "enum", "namespace", "using", "import", "from", "export", "const", "let", "var", "static", "public", "private", "protected", "virtual", "override",
        "new", "delete", "try", "catch", "except", "finally", "throw", "raise", "with", "as", "in", "is", "not", "and", "or", "lambda", "yield", "async", "await", "fn", "impl", "trait", "pub", "mut", "match", "use", "mod", "type", "interface", "extends", "implements", "package", "func", "go",
        "defer", "auto", "void", "int", "bool", "float", "double", "char", "true", "false", "null", "nullptr", "None", "True", "False", "self", "this", "then", "fi", "done", "esac", "elif", "local", "readonly", "property", "signal", "required", "template", "typename", "constexpr", "inline"};
    const bool hash = mime.contains("sh") || mime.contains("python") || mime.contains("ruby") || mime.contains("perl") || mime.contains("yaml") || mime.contains("toml") || mime.contains("cmake") || mime.contains("make") || mime.contains("ini") || mime.contains("desktop");
    const QRegularExpression part(QString(hash ? "(#[^\\n]*)" : "(//[^\\n]*|/\\*.*?\\*/|<!--.*?-->)") + "|(\"(?:\\\\.|[^\"\\\\\\n])*\"|'(?:\\\\.|[^'\\\\\\n])*')|\\b(0x[0-9a-fA-F]+|\\d[\\d.]*)\\b|\\b([A-Za-z_]\\w*)\\b", QRegularExpression::DotMatchesEverythingOption);
    const QString comment = dark ? "#8e8e93" : "#6e6e73", text = dark ? "#ff8a80" : "#b3261e", number = dark ? "#ffd479" : "#8a5a00", word = dark ? "#7db7ff" : "#0050a8";

    const auto plain = [](const QString& s) { return s.toHtmlEscaped().replace(' ', "&nbsp;").replace('\t', "&nbsp;&nbsp;&nbsp;&nbsp;").replace('\n', "<br>"); };
    QString    out;
    qsizetype  at = 0;
    for (auto it = part.globalMatch(code); it.hasNext();) {
        const auto m = it.next();
        const int  n = m.lastCapturedIndex();
        if (n == 4 && !words.contains(m.captured()))
            continue;
        out += plain(code.mid(at, m.capturedStart() - at)) + "<font color=\"" + (n == 1 ? comment : n == 2 ? text : n == 3 ? number : word) + "\">" + plain(m.captured()) + "</font>";
        at = m.capturedEnd();
    }
    return out + plain(code.mid(at));
}

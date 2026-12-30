#include "Keys.hpp"

Held held(Qt::KeyboardModifiers with) {
#ifdef Q_OS_MACOS
    const auto control = Qt::MetaModifier, command = Qt::ControlModifier;
#else
    const auto control = Qt::ControlModifier, command = Qt::MetaModifier;
#endif
    return {with.testFlag(Qt::ShiftModifier), with.testFlag(Qt::AltModifier), with.testFlag(control), with.testFlag(command)};
}

// ESC [ number ; modifiers final, or ESC O final. Without modifiers the number is left out where it is 1.
static QByteArray special(int number, char final, int with, bool application) {
    if (with > 1)
        return "\x1b[" + QByteArray::number(number) + ';' + QByteArray::number(with) + final;
    if (number > 1)
        return "\x1b[" + QByteArray::number(number) + final;
    return QByteArray(application ? "\x1bO" : "\x1b[") + final;
}

QByteArray bytesOf(int key, Held with, const QString& text, bool keypad, const Screen::Modes& modes) {
    if (with.command)
        return {};
    const int  sum   = 1 + with.shift + 2 * with.option + 4 * with.control;
    const auto other = [&](int code) { return "\x1b[27;" + QByteArray::number(sum) + ';' + QByteArray::number(code) + '~'; };
    const auto meta  = [&](const QByteArray& b) { return with.option ? "\x1b" + b : b; };

    switch (key) {
    case Qt::Key_Up: return special(1, 'A', sum, modes.cursorKeys);
    case Qt::Key_Down: return special(1, 'B', sum, modes.cursorKeys);
    case Qt::Key_Right: return special(1, 'C', sum, modes.cursorKeys);
    case Qt::Key_Left: return special(1, 'D', sum, modes.cursorKeys);
    case Qt::Key_Home: return special(1, 'H', sum, modes.cursorKeys);
    case Qt::Key_End: return special(1, 'F', sum, modes.cursorKeys);
    case Qt::Key_Insert: return special(2, '~', sum, false);
    case Qt::Key_Delete: return special(3, '~', sum, false);
    case Qt::Key_PageUp: return special(5, '~', sum, false);
    case Qt::Key_PageDown: return special(6, '~', sum, false);
    case Qt::Key_Backtab: return meta("\x1b[Z");
    case Qt::Key_Tab: return with.control && modes.otherKeys ? other('\t') : with.shift ? "\x1b[Z" : meta("\t");
    case Qt::Key_Return: case Qt::Key_Enter: return sum > 1 && modes.otherKeys == 2 ? other('\r') : meta("\r");
    case Qt::Key_Escape: return sum > 1 && modes.otherKeys == 2 ? other(0x1b) : meta("\x1b");
    case Qt::Key_Backspace: return sum > 1 && modes.otherKeys == 2 ? other(0x7f) : meta(with.control ? "\x08" : "\x7f");
    default: break;
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F20) {
        static constexpr int  codes[]  = {15, 17, 18, 19, 20, 21, 23, 24, 25, 26, 28, 29, 31, 32, 33, 34};
        const int             n        = key - Qt::Key_F1;
        return n < 4 ? special(1, "PQRS"[n], sum, true) : special(codes[n - 4], '~', sum, false);
    }
    if (keypad && modes.keypad && sum == 1 && key < 0x80) {
        const qsizetype at = QByteArray("*+,-./0123456789=").indexOf(char(key));
        return at < 0 ? QByteArray() : QByteArray("\x1bO") + "jklmnopqrstuvwxyX"[at];
    }
    if (with.control) {
        // Control takes the letter without its upper three bits. The digits and a few signs stand for others, as on a VT220.
        const qsizetype sign = QByteArray(" 2345678/?").indexOf(char(key < 0x80 ? key : 0));
        const int       code = sign < 0 ? key : "@@[\\]^_\x7f_\x7f"[sign];
        const bool letter = key >= Qt::Key_A && key <= Qt::Key_Z;
        if (modes.otherKeys == 2 || (modes.otherKeys == 1 && !letter && (code < '@' || code > '_')))
            return key < 0x110000 ? other(letter && !with.shift ? key + 32 : key) : QByteArray();
        if (code == 0x7f)
            return meta("\x7f");
        if (code >= '@' && code <= '_')
            return meta(QByteArray(1, char(code & 0x1f)));
        return text.isEmpty() || text[0].category() == QChar::Other_Control ? QByteArray() : meta(text.toUtf8());
    }
    if (with.option && key > 0 && key < 0x80) {  // Option is Meta in a terminal, whatever letter the layout has under it
        const bool letter = key >= Qt::Key_A && key <= Qt::Key_Z;
        return "\x1b" + QByteArray(1, char(letter && !with.shift ? key + 32 : key));
    }
    return text.toUtf8();
}

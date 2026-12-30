// What the keyboard says to a program: the bytes of xterm.
#pragma once
#include "Screen.hpp"

// Control, Option and Command as they are on the keyboard. Qt swaps Control and Command on a Mac, and nowhere else.
struct Held {
    bool shift = false, option = false, control = false, command = false;
};
Held held(Qt::KeyboardModifiers with);

// Nothing, if the key says nothing by itself. Command never reaches a program: it is for the window.
QByteArray bytesOf(int key, Held with, const QString& text, bool keypad, const Screen::Modes& modes);

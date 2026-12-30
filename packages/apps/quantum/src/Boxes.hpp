// Lines, blocks and dots that have to meet their neighbours exactly: they are drawn for the cell, not taken from a font.
#pragma once
#include <QImage>

bool isBox(char32_t rune);
void drawBox(char32_t rune, QImage& cell); // white on nothing, the cell is ARGB32_Premultiplied and empty

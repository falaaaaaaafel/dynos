// What the tests share.
#pragma once
#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>

#define NEAR(a, b, by) do { const double a_ = (a), b_ = (b); QVERIFY2(std::abs(a_ - b_) <= (by), qPrintable(QStringLiteral("%1 is %2, not %3 (line %4)").arg(#a).arg(a_).arg(b_).arg(__LINE__))); } while (false)

inline QByteArray encoded(const QImage& image, const char* format, int quality = -1) {
    QByteArray b;
    QBuffer    f(&b);
    f.open(QIODevice::WriteOnly);
    image.save(&f, format, quality);
    return b;
}
inline QImage plain(int w, int h, QColor c) {
    QImage i(w, h, QImage::Format_RGB32);
    i.fill(c);
    return i;
}

// PDFs written by hand, so that a test knows every byte of them.
#pragma once
#include "Try.hpp"

struct Paper {
    QList<QByteArray> objects{{}, {}};                         // 1: catalog, 2: pages; the rest as they come
    QByteArray        kids, catalog, fields;
    int               count = 0;

    int add(const QByteArray& o) { objects << o; return int(objects.size()); }
    int stream(const QByteArray& data, const QByteArray& more = {}) { return add("<< /Length " + QByteArray::number(data.size()) + ' ' + more + " >>\nstream\n" + data + "\nendstream"); }
    int font = 0;
    // A page with lines of 12 points from (72, 72) on, each: x, y from the top, words
    struct Line { double x, y; QByteArray text; };
    int page(const QList<Line>& lines, const QByteArray& more = {}, double w = 595, double h = 842, const QByteArray& content = {}, const QByteArray& xobjects = {}) {
        if (!font)
            font = add("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>");
        QByteArray c = content;
        for (const auto& l : lines)
            c += "BT /F1 12 Tf " + QByteArray::number(l.x) + ' ' + QByteArray::number(h - l.y) + " Td (" + l.text + ") Tj ET\n";
        const int s = stream(c);
        const int p = add("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + QByteArray::number(w) + ' ' + QByteArray::number(h) + "] /Resources << /Font << /F1 " + QByteArray::number(font) + " 0 R >> /XObject << " + xobjects + " >> >> /Contents " + QByteArray::number(s) + " 0 R " + more + " >>");
        kids += QByteArray::number(p) + " 0 R ";
        ++count;
        return p;
    }
    QByteArray file() {
        objects[0] = "<< /Type /Catalog /Pages 2 0 R " + catalog + (fields.isEmpty() ? QByteArray() : " /AcroForm << /NeedAppearances true /DA (/Helv 0 Tf 0 g) /DR << /Font << /Helv " + QByteArray::number(font) + " 0 R >> >> /Fields [" + fields + "] >>") + " >>";
        objects[1] = "<< /Type /Pages /Kids [" + kids + "] /Count " + QByteArray::number(count) + " >>";
        QByteArray out = "%PDF-1.7\n%\xe2\xe3\xcf\xd3\n", table;
        for (qsizetype i = 0; i < objects.size(); ++i) {
            table += QByteArray::number(out.size()).rightJustified(10, '0') + " 00000 n \n";
            out += QByteArray::number(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
        }
        const auto at = out.size();
        out += "xref\n0 " + QByteArray::number(objects.size() + 1) + "\n0000000000 65535 f \n" + table + "trailer\n<< /Size " + QByteArray::number(objects.size() + 1) + " /Root 1 0 R /Info << /Title (Paper) /Author (Kepler) >> >>\nstartxref\n" + QByteArray::number(at) + "\n%%EOF\n";
        return out;
    }
    static QByteArray ref(int n) { return QByteArray::number(n) + " 0 R"; }

    // Three pages: words with a link and an outline; one that lies on its side; a form.
    static QByteArray usual() {
        Paper p;
        p.font = p.add("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>");
        const int link  = p.add("<< /Type /Annot /Subtype /Link /Rect [72 760 200 780] /Border [0 0 0] /A << /S /URI /URI (https://example.org/a) >> >>");
        const int inner = p.add("<< /Type /Annot /Subtype /Link /Rect [72 730 200 750] /Border [0 0 0] /Dest (second) >>");
        const int bad   = p.add("<< /Type /Annot /Subtype /Link /Rect [72 700 200 720] /Border [0 0 0] /A << /S /Launch /F (/bin/sh) >> >>");
        const int high  = p.add("<< /Type /Annot /Subtype /Highlight /Rect [72 640 160 656] /QuadPoints [72 656 160 656 72 640 160 640] /C [1 1 0] /Contents (A foreign note) /T (Galileo) /M (D:20260102030405Z) >>");
        const int one   = p.page({{72, 80, "First page of the paper"}, {72, 110, "Second"}, {72, 200, "The secret is KRYPTON here"}, {72, 230, "Nothing to hide"}}, "/Annots [" + ref(link) + ' ' + ref(inner) + ' ' + ref(bad) + ' ' + ref(high) + ']');
        const int two   = p.page({{100, 100, "Sideways words"}}, "/Rotate 90");
        const int name  = p.add("<< /Type /Annot /Subtype /Widget /FT /Tx /T (name) /TU (Your name) /Rect [100 700 300 720] /DA (/Helv 12 Tf 0 g) /F 4 >>");
        const int yes   = p.stream("q 0 0 0 rg 2 2 8 8 re f Q", "/Type /XObject /Subtype /Form /BBox [0 0 12 12]"), no = p.stream("", "/Type /XObject /Subtype /Form /BBox [0 0 12 12]");
        const int agree = p.add("<< /Type /Annot /Subtype /Widget /FT /Btn /T (agree) /Rect [100 660 112 672] /F 4 /V /Off /AS /Off /AP << /N << /Yes " + ref(yes) + " /Off " + ref(no) + " >> >> >>");
        const int pick  = p.add("<< /Type /Annot /Subtype /Widget /FT /Ch /Ff 131072 /T (planet) /Opt [(Mars) (Venus) (Earth)] /Rect [100 620 200 640] /DA (/Helv 12 Tf 0 g) /F 4 >>");
        const int form  = p.page({{72, 100, "A form"}}, "/Annots [" + ref(name) + ' ' + ref(agree) + ' ' + ref(pick) + ']');
        p.fields        = ref(name) + ' ' + ref(agree) + ' ' + ref(pick);
        const int root = int(p.objects.size()) + 1;
        p.add("<< /Type /Outlines /First " + ref(root + 1) + " /Last " + ref(root + 2) + " /Count 2 >>");
        p.add("<< /Title (Beginning) /Parent " + ref(root) + " /Next " + ref(root + 2) + " /Dest [" + ref(one) + " /XYZ 0 700 0] >>");
        p.add("<< /Title (Sideways) /Parent " + ref(root) + " /Prev " + ref(root + 1) + " /Dest (second) >>");
        p.catalog = "/Outlines " + ref(root) + " /Names << /Dests << /Names [(second) [" + ref(two) + " /Fit]] >> >>";
        Q_UNUSED(form)
        return p.file();
    }
};

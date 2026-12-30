// Stands before libvterm and looks at every escape sequence first. Three reasons:
//  - libvterm 0.3 writes past its memory when a sequence has more than 16 numbers or when a control character comes as
//    UTF-8 (it has the width -1), and never returns when asked to repeat a letter before there was one;
//  - it does not know everything a program of today says (dim, dotted underlines, synchronized output, …);
//  - a program may stop anywhere, so a sequence that is not whole yet waits here.
#pragma once
#include <string>

struct Sequence {                    // CSI leader numbers middle final
    static constexpr int MOST = 32;
    char leader = 0, middle = 0, final = 0;
    int  count = 0;
    int  number[MOST] = {};          // -1: left out
    bool under[MOST]  = {};          // it belongs to the one before it: 4:3
    int  at(int i, int otherwise) const { return i < count && number[i] >= 0 ? number[i] : otherwise; }
    bool operator==(const char* form) const; // "?h": leader, middle, final
};

class Sieve {
  public:
    virtual ~Sieve() = default;
    void feed(const char* data, size_t size);

  protected:
    virtual void pass(const char* data, size_t size) = 0; // goes on to libvterm
    virtual bool sequence(const Sequence& s)         = 0; // true: it was for us, libvterm need not see it
    virtual bool escape(char what)                   = 0; // ESC and one letter

  private:
    bool        take(const char* from, const char* to);
    bool        letter(const char* from, const char* to);
    std::string m_held;              // the start of something that is not whole yet
    int         m_marks = 0;         // marks on one letter so far
};

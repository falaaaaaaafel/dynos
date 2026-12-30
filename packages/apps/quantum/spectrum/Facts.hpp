// What this computer is and how it is doing, from the files of the kernel. No name of a person, a computer or a network
// is among it, so that a picture of it can be shown to anyone.
#pragma once
#include <string>
#include <vector>

struct Fact {
    std::string name, value, note;
    std::string brief;                   // the value in few words; empty: it is short already
};

struct Facts {
    std::string       name, version;     // “dynOS”, “Newton 1.0”
    std::vector<Fact> rows;
    std::string       remark;            // what Newton would say about it
};

// `root` is put before every path: / in real life, a folder with made-up files in the tests.
Facts factsOf(const std::string& root);

std::string lasting(double seconds);     // “3 h 12 min”
std::string amount(double bytes);        // “7.6 GB”
std::string shortened(std::string processor); // “Core i5-8257U”

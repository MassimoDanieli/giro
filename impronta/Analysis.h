#pragma once
#include "Take.h"
#include <array>
#include <map>
#include <set>

namespace giro::impronta {

struct Count {
    int yes = 0, total = 0;
    void add(bool v) { ++total; if (v) ++yes; }
    int percent() const;
    std::string show() const;
};

struct Figure {
    std::string label, degrees, context;
    bool four = false;
    int hits = 0, sessions = 0;
    std::vector<size_t> examples; // indices in the latest session, pointing at the arrival
};

struct Stats {
    int sessions = 0, seconds = 0, slots = 0, notes = 0, low = 128, high = -1;
    Count firstRoot, thirdFifth, secondSeventh, chordTones, rising, leaps, below, above, resolves;
    std::array<int,12> degrees{};
    std::vector<int> offsets;
    std::map<std::string,int> opportunities;
    std::map<std::string,Figure> figures;
    std::vector<size_t> fromBelow, fromAbove;
    void add(const Session&);
    std::string timing() const;
};

struct Focus {
    std::string finding, exercise;
    std::vector<size_t> examples;
    bool enough = false;
};
Focus suggest(const Stats&);
std::string degree(int semitones);
std::string describe(const Stats&);
} // namespace giro::impronta

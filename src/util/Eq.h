#pragma once

#include <QList>
#include <QString>

// A headphone correction: a preamp and a list of filters, as AutoEq writes them in
// its ParametricEQ.txt files (https://github.com/jaakkopasanen/AutoEq). Plain data,
// so any audio engine can apply it.
struct EqFilter {
    enum Type { Peak, LowShelf, HighShelf };
    Type type = Peak;
    double frequency = 0; // Hz
    double gain = 0;      // dB
    double q = 1;
    bool operator==(const EqFilter &) const = default;
};

struct Eq {
    double preamp = 0; // dB, negative to leave room for the boosts
    QList<EqFilter> filters;
    bool isEmpty() const { return filters.isEmpty(); }
    bool operator==(const Eq &) const = default;
};

// Reads the text of a ParametricEQ.txt. Filters that are switched off, and lines that
// are something else, are skipped; a text without a single filter gives an empty Eq.
Eq parseParametricEq(const QString &text);

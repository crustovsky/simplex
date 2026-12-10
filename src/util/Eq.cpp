#include "Eq.h"

#include <QRegularExpression>

Eq parseParametricEq(const QString &text)
{
    // Preamp: -6.2 dB
    // Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70
    static const QRegularExpression preamp(R"(^\s*Preamp:\s*(-?[\d.]+)\s*dB)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression filter(
        R"(^\s*Filter\s*\d*:\s*ON\s+(\w+)\s+Fc\s+([\d.]+)\s*Hz\s+Gain\s+(-?[\d.]+)\s*dB(?:\s+Q\s+([\d.]+))?)",
        QRegularExpression::CaseInsensitiveOption);
    Eq eq;
    for (const QString &line : text.split('\n')) {
        if (const auto m = preamp.match(line); m.hasMatch()) {
            eq.preamp = m.captured(1).toDouble();
            continue;
        }
        const auto m = filter.match(line);
        if (!m.hasMatch())
            continue;
        const QString kind = m.captured(1).toUpper();
        EqFilter f;
        if (kind == "PK" || kind == "PEQ")
            f.type = EqFilter::Peak;
        else if (kind == "LSC" || kind == "LS" || kind == "LSQ")
            f.type = EqFilter::LowShelf;
        else if (kind == "HSC" || kind == "HS" || kind == "HSQ")
            f.type = EqFilter::HighShelf;
        else
            continue; // a kind of filter we do not apply
        f.frequency = m.captured(2).toDouble();
        f.gain = m.captured(3).toDouble();
        // A shelf without a Q has the usual slope.
        f.q = m.captured(4).isEmpty() ? 0.707 : m.captured(4).toDouble();
        if (f.frequency <= 0 || f.q < 0.01 || qAbs(f.gain) > 30 || eq.filters.size() >= 32)
            continue;
        eq.filters.append(f);
    }
    if (eq.isEmpty() || qAbs(eq.preamp) > 30)
        eq.preamp = 0;
    return eq;
}

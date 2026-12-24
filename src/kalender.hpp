// Interne Kalenderrechnung (gregorianisch), unabhängig von Zeitzone und Plattform.
#pragma once

namespace b1format {

struct Datum {
    int jahr, monat, tag;
};

inline int tageImMonat(int jahr, int monat) {
    constexpr int tage[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool schaltjahr = (jahr % 4 == 0 && jahr % 100 != 0) || jahr % 400 == 0;
    return monat == 2 && schaltjahr ? 29 : tage[monat - 1];
}

// Tage seit dem 01.01.1970 in ein Datum umrechnen.
inline Datum datumAusTagen(long long tage) {
    tage += 719468;
    const long long aera = (tage >= 0 ? tage : tage - 146096) / 146097;
    const int t = static_cast<int>(tage - aera * 146097);
    const int j = (t - t / 1460 + t / 36524 - t / 146096) / 365;
    const int tagImJahr = t - (365 * j + j / 4 - j / 100);
    const int m = (5 * tagImJahr + 2) / 153;
    const int monat = m < 10 ? m + 3 : m - 9;
    return {static_cast<int>(j + aera * 400) + (monat <= 2 ? 1 : 0), monat,
            tagImJahr - (153 * m + 2) / 5 + 1};
}

}  // namespace b1format

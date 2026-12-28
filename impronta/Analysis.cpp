#include "Analysis.h"
#include "../core/theory.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace giro::impronta {
using std::to_string;
int Count::percent() const { return total ? int(std::lround(100. * yes / total)) : 0; }
std::string Count::show() const {
    return total ? to_string(percent()) + "% (" + to_string(yes) + "/" + to_string(total) + ")" : "—";
}

std::string degree(int semitones) {
    static const char* names[] = {"1","b2","2","b3","3","4","#4","5","b6","6","b7","7"};
    return names[(semitones % 12 + 12) % 12];
}

void Stats::add(const Session& session) {
    ++sessions;
    seconds += session.seconds;
    slots += int(session.notes.size());
    fromBelow.clear();
    fromAbove.clear();
    std::set<std::string> seen;
    for (auto& pair : figures) pair.second.examples.clear();
    auto addFigure=[&](const std::string& context, const std::string& label, const std::string& shape,
                       size_t index, bool four) {
        ++opportunities[context];
        const auto id = context + ":" + shape;
        auto& f = figures[id];
        f.context = context;
        f.four = four;
        f.label = label;
        f.degrees = shape;
        ++f.hits;
        if (seen.insert(id).second) ++f.sessions;
        f.examples.push_back(index);
    };
    const auto& v = session.notes;
    for (size_t i = 0; i < v.size(); ++i) {
        const auto& current = v[i];
        const int m = current.midi;
        if (m < 0 || m > 127) continue;
        ++notes;
        low = std::min(low, m);
        high = std::max(high, m);
        if (current.timed) offsets.push_back(current.offsetMs);
        const auto c = parseChord(current.chord);
        if (!c.valid || c.nc) continue;
        const auto d = (m + 12 - c.rootPc) % 12;
        ++degrees[size_t(d)];
        chordTones.add(std::any_of(c.intervals.begin(), c.intervals.end(), [d](int n){ return n % 12 == d; }));
        if (current.beat == 1) firstRoot.add(d == 0);
        if (current.beat == 2) secondSeventh.add(d == 10 || d == 11);
        if (current.beat == 3) thirdFifth.add(d == 7);
        if (current.beat == 4 && i >= 3) {
            bool complete = true;
            std::string phrase;
            for (size_t j=i-3; j<=i; ++j) {
                const auto& o=v[j];
                if (o.midi<0 || o.bar!=current.bar || o.chorus!=current.chorus || o.chord!=current.chord) {
                    complete=false; break;
                }
                if (!phrase.empty()) phrase += " ";
                phrase += degree(o.midi-c.rootPc);
            }
            if (complete)
                addFigure("4q/"+c.quality, current.chord, phrase, i, true);
        }
        if (!i || v[i-1].midi < 0 || v[i-1].chorus != current.chorus) continue;
        const auto& prev = v[i-1];
        const auto p = parseChord(prev.chord);
        if (!p.valid || p.nc) continue;
        const int step = m - prev.midi;
        if (step != 0) rising.add(step > 0);
        leaps.add(std::abs(step) > 4);
        if (prev.chord == current.chord || (p.rootPc == c.rootPc && p.quality == c.quality)) continue;
        // A written inversion has its own bass target. Exclude it from root-resolution claims.
        if (c.bassPc >= 0 && c.bassPc != c.rootPc) continue;
        resolves.add(d == 0);
        if (d == 0) {
            below.add(step == 1);
            above.add(step == -1);
            if (step == 1) fromBelow.push_back(i);
            if (step == -1) fromAbove.push_back(i);
        }
        if (i < 2 || v[i-2].chorus != current.chorus || v[i-2].midi < 0 || v[i-2].chord != prev.chord) continue;
        // Group by harmonic motion, independent of key. Preserve repeated degrees (A-B-A).
        const auto motion = p.quality + "/" + to_string((c.rootPc-p.rootPc+12)%12) + "/" + c.quality;
        const auto shape = degree(v[i-2].midi-p.rootPc) + " " + degree(prev.midi-p.rootPc) + " → " + degree(d);
        addFigure("change/"+motion, prev.chord + " → " + current.chord, shape, i, false);
    }
}

std::string Stats::timing() const {
    if (offsets.size() < 4) return "Servono almeno 4 attacchi distinti.";
    auto sorted = offsets;
    std::sort(sorted.begin(), sorted.end());
    const int median = sorted[sorted.size()/2];
    const int spread = sorted[sorted.size()*3/4] - sorted[sorted.size()/4];
    auto description = "Mediana " + std::string(median > 0 ? "+" : "") + to_string(median) +
        " ms   ·   IQR " + to_string(spread) + " ms   ·   " + to_string(sorted.size()) + " attacchi";
    if (sessions==1 && offsets.size()>=12) {
        const auto n = offsets.size()/3;
        std::vector<int> start(offsets.begin(),offsets.begin()+std::ptrdiff_t(n));
        std::vector<int> end(offsets.end()-std::ptrdiff_t(n),offsets.end());
        std::sort(start.begin(),start.end()); std::sort(end.begin(),end.end());
        description += "\nMediana del primo terzo " + to_string(start[n/2]) +
                       " ms    ·    ultimo terzo " + to_string(end[n/2]) + " ms";
    }
    return description;
}

Focus suggest(const Stats& s) {
    const bool up = s.below.yes >= s.above.yes;
    const auto dominant = up ? s.below : s.above;
    const Figure* best = nullptr;
    int total = 0;
    for (const auto& pair : s.figures) {
        const auto& f = pair.second;
        const int n = s.opportunities.at(f.context);
        if (f.hits < 3 || 2*f.hits < n) continue;
        if (!best || f.sessions > best->sessions || (f.sessions == best->sessions && (f.hits > best->hits || (f.hits == best->hits && best->four && !f.four)))) {
            best = &f;
            total = n;
        }
    }
    if (dominant.total >= 5 && dominant.percent() >= 65) {
        return {"Arrivi sulla fondamentale per semitono " + std::string(up ? "dal basso" : "dall’alto")
                + "    " + dominant.show() + ".",
                "Per quattro giri alterna l’approccio da sopra e da sotto. Mantieni il quarto regolare.",
                up ? s.fromBelow : s.fromAbove, true};
    }
    if (best && best->four) {
        return {"Gradi " + best->degrees + " in " + to_string(best->hits) + " gruppi di quattro su " + to_string(total)
                + " dello stesso tipo, es. " + best->label + "  ·  sessioni " + to_string(best->sessions) + ".",
                "Ripeti la prima nota e cambia le due centrali. Alterna una linea ascendente e una discendente.", best->examples, true};
    }
    if (best) {
        return {"Gradi " + best->degrees + " in " + to_string(best->hits) + " cambi su " + to_string(total)
                + " dello stesso tipo, es. " + best->label + "  ·  sessioni " + to_string(best->sessions) + ".",
                "Mantieni la nota di arrivo. Nei prossimi quattro giri cambia la penultima nota, alternando la direzione.",
                best->examples, true};
    }
    if (s.rising.total >= 16 && (s.rising.percent() >= 75 || s.rising.percent() <= 25))
        return {"Intervalli ascendenti " + s.rising.show() + ".",
                "Alterna una battuta in salita e una in discesa. Mantieni la pulsazione per quattro giri.", {}, true};
    if (s.notes < 12)
        return {"Campione breve. Suona almeno tre giri in quarti e controlla il livello di ingresso.", "", {}, false};
    return {"Nessuna figura dominante nel campione disponibile.",
            "Prova quattro giri sullo stesso passaggio. Alterna una linea per gradi congiunti e una per arpeggi.", {}, false};
}

std::string describe(const Stats& s) {
    std::ostringstream out;
    out << "Sessioni " << s.sessions << "    ·    " << s.seconds/60 << " min " << s.seconds%60
        << " s    ·    " << s.notes << "/" << s.slots << " movimenti con nota\n";
    if (!s.notes) return out.str();
    out << "\nARMONIA\nFondamentale sul primo    " << s.firstRoot.show()
        << "\nSettima sul secondo    " << s.secondSeventh.show()
        << "\nQuinta sul terzo    " << s.thirdFifth.show()
        << "\nNote dell’accordo    " << s.chordTones.show() << "\nGradi  ";
    for (int i=0; i<12; ++i) if (s.degrees[size_t(i)]) out << "  " << degree(i) << " × " << s.degrees[size_t(i)];
    out << "\n\nCAMBI DI ACCORDO\nArrivo sulla fondamentale    " << s.resolves.show()
        << "\nTra questi, semitono da sotto    " << s.below.show() << "    ·    da sopra    " << s.above.show()
        << "\n\nMELODIA\nEstensione    " << pcName(s.low, true) << (s.low/12-1) << " – "
        << pcName(s.high, true) << (s.high/12-1) << "    ·    intervalli ascendenti    " << s.rising.show()
        << "\nSalti oltre la terza maggiore    " << s.leaps.show()
        << "\nFigure diverse (quattro movimenti o cambio)    " << s.figures.size() << "\n";
    std::vector<std::pair<int, std::string>> rows;
    for (const auto& entry : s.figures) {
        const auto& f = entry.second;
        if (f.hits >= 2) rows.emplace_back(f.hits, f.degrees + "    ·    es. " + f.label + "    ·    sessioni " + to_string(f.sessions));
    }
    std::sort(rows.rbegin(), rows.rend());
    for (size_t i=0; i<std::min<size_t>(5, rows.size()); ++i) out << rows[i].first << "×    " << rows[i].second << "\n";
    out << "\nTEMPO   ·   stima rispetto al click, valori positivi in ritardo\n" << s.timing() << "\n";
    return out.str();
}
} // namespace giro::impronta

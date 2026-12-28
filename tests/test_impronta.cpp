#include "../impronta/History.h"
#include "../core/theory.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
using namespace giro;
using namespace giro::impronta;
static int failures = 0;
static void check(bool ok, const char* name) {
    std::printf("%s  %s\n",ok?"ok":"FAIL",name);
    if (!ok) ++failures;
}

// Synthetic diagnostic tones, scheduled from the same MIDI events used by the player.
// A second channel carries a different signal so accidental stereo selection is visible.
static void render(double sr, int source, int bpm, bool changeTempo) {
    SequenceSpec spec;
    spec.choruses = 3; spec.loopStartBar = 1; spec.loopEndBar = 3;
    auto seq = buildSequence(parseChart("| C | F7 | Bb7 | Gm7 C7 | C |",4), spec);
    std::vector<int> expected(size_t(seq.totalBeats), -1);
    for (const auto& e : seq.events)
        if (e.part == Part::Bass && e.beat == std::floor(e.beat))
            expected[size_t(int(e.beat)-seq.countInBeats)] = e.note;
    Take take(seq,sr,.012,75);
    std::mt19937 gen(77);
    std::uniform_real_distribution<float> noise(-.0005f,.0005f);
    double pos = 0, phase = 0;
    long sample = 0, onset = -1;
    float a[137], b[137];
    int last = -1;
    while (pos < seq.lengthBeats()) {
        const double step = (changeTempo && pos >= 18 ? 140 : bpm)/(sr*60);
        for (int j=0;j<137;++j,++sample) {
            const int idx = int(std::floor(pos+j*step))-seq.countInBeats;
            if (idx != last) { last = idx; onset = sample; phase = 0; }
            const double t = (sample-onset)/sr - .032;
            float x = noise(gen);
            if (idx >= 0 && idx < int(expected.size()) && t >= 0) {
                phase += 6.283185307179586 * 440 * std::pow(2., (expected[size_t(idx)]-69.)/12.) / sr;
                x += float(.27 * std::exp(-2*t)*(std::sin(phase)+.58*std::sin(2*phase)+.34*std::sin(3*phase)));
            }
            a[j] = source == 1 ? .22f : x;
            b[j] = source == 0 ? .22f : x;
        }
        take.append(a,b,source,137,pos,pos+137*step);
        pos += 137*step;
    }
    auto notes = take.transcribe();
    check(notes.size() == expected.size(), "count-in and release excluded");
    int matches = 0, timed = 0;
    for (size_t i=0;i<std::min(notes.size(),expected.size());++i) {
        if (notes[i].midi == expected[i]) ++matches;
        if (notes[i].timed && std::abs(notes[i].offsetMs-20) <= 10) ++timed;
    }
    std::printf("%.0f Hz / %d BPM: pitch %d/%zu, timing %d/%zu\n",sr,bpm,matches,expected.size(),timed,expected.size());
    check(matches == int(expected.size()), "reference pitches, channel selection and tempo");
    check(timed >= int(.9*expected.size()), "attack and device latency compensation");
    check(notes.size() > 12 && notes[0].bar==2 && notes[12].chorus==2 && notes[10].chord=="C7", "loop and split chords");
    double p = 0;
    float out[64];
    take.play(out,64,0,.1,48000,p);
    check(out[0]==0 && p>0, "fade-in and preview clock");
    p = take.duration();
    take.play(out,64,0,p,44100,p);
    check(std::all_of(out,out+64,[](float f){return f==0;}), "replay ends cleanly");
}

int main() {
    render(44100,1,80,true);
    render(48000,0,120,false);
    render(96000,2,200,false);
    SequenceSpec spec; spec.countIn=false;
    const auto seq = buildSequence(parseChart("| C7 | F7 |",4), spec);
    Take quiet(seq,8000,0,1);
    float zero[8500]{};
    quiet.append(zero,nullptr,0,8500,0,2.125);
    auto silence = quiet.transcribe();
    check(quiet.full() && silence.size()==2 && silence.front().midi<0, "bounded take, silence is not a root");
    Take low(seq,8000,0,2);
    for (int i=0;i<8000;++i) zero[i] = float(.1*std::sin(i*6.283185307*30.8677/8000));
    low.append(zero,nullptr,0,8000,0,2);
    auto held = low.transcribe();
    check(held.size()==2 && held[0].midi==23 && held[1].midi==-1, "low B, held note is not re-attacked");

    Take high(seq,8000,0,1);
    for (int i=0;i<8000;++i) {
        const double phase = 6.283185307*391.995*i/8000;
        zero[i] = float(.12*(.6*std::sin(phase)+std::sin(2*phase)+.3*std::sin(3*phase)));
    }
    high.append(zero,nullptr,0,8000,0,2);
    auto upper=high.transcribe();
    check(!upper.empty() && upper[0].midi==67, "G4 with a strong second harmonic is not G3");
    Take noise(seq,8000,0,1);
    std::mt19937 rng(5);
    std::uniform_real_distribution<float> random(-.12f,.12f);
    for (auto& x:zero) x=random(rng);
    noise.append(zero,nullptr,0,8000,0,2);
    auto uncertain=noise.transcribe();
    check(uncertain.size()==2 && uncertain[0].midi<0 && uncertain[1].midi<0,"noise is not assigned a pitch");
    Session s{"F",false,90,{}};
    for (int i=1;i<=6;++i) {
        s.notes.push_back({i,1,3,"C7",36});
        s.notes.push_back({i,1,4,"C7",40});
        s.notes.push_back({i,2,1,"F7",41});
    }
    Stats a; a.add(s);
    check(a.below.yes==6 && a.above.yes==0 && a.resolves.total==6 && a.firstRoot.yes==6, "actual ascending semitones, no crossing choruses");
    check(suggest(a).examples.size()==6 && suggest(a).enough && !suggest(a).exercise.empty(), "actionable finding and exact examples");
    Session other{"Bb",false,31,{{1,1,3,"F7",41},{1,1,4,"F7",45},{1,2,1,"Bb7",46}}};
    a.add(other);
    check(a.figures.size()==1 && a.figures.begin()->second.hits==7 && a.figures.begin()->second.sessions==2,
          "same degree pattern across keys, including repeated roots");
    Session same{"F",false,20,{}};
    for (int i=1;i<=4;++i)
        for (int j=1;j<=4;++j) same.notes.push_back({i,1,j,"F7",j%2?41:48});
    Stats repeated; repeated.add(same);
    check(repeated.figures.size()==1 && repeated.figures.begin()->second.degrees=="1 5 1 5" &&
          suggest(repeated).examples.size()==4, "a repeated degree within one chord remains a valid figure");
    Stats b; other.notes[1].midi=57; b.add(other);
    check(!b.below.yes && b.below.total==1, "an octave displacement is not a semitone");
    other.notes[1].midi=-1; b.add(other);
    check(b.resolves.total==1, "unknown beat breaks the pattern");
    other.notes[1].midi=47; other.notes[2].chord="Bb7/D"; b.add(other);
    check(b.resolves.total==1, "inversions excluded from root statistics");
    other.notes[2].chord="Bb7"; b.add(other);
    check(b.above.yes==1, "descending approach");
    other.notes[2].chord="NC"; b.add(other);
    check(b.above.total==2 && !b.timing().empty(), "NC excluded and timing unavailable");
    Archive db(":memory:");
    constexpr std::int64_t day=86400000, now=20*day;
    db.save(now,s); db.save(now-day,other); db.save(now-8*day,s); db.save(now-16*day,s);
    other.drill=true; db.save(now-2*day,other);
    auto h=db.load(now);
    check(h.week.sessions==2 && h.keys.size()==2 && h.previous.sessions==1 && h.drills==1, "two weeks, keys and separate drills");
    check(h.trend[2].sessions==1 && h.trend[2].below.yes==6 && h.trend[0].sessions==2,
          "older sessions only contribute to their historical week");
    s.notes.front().midi=-1; db.save(now,s);
    check(db.load(now).week.notes==20 && !h.describeWeeks().empty(), "editing replaces beats without duplicating a take");
    db.clear(); check(db.load(now).week.sessions==0 && db.load(now).previous.sessions==0, "clear archive");
    return failures ? 1 : 0;
}

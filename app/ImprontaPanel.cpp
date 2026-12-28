#include "ImprontaPanel.h"
#include "../core/theory.h"
#include <chrono>

using namespace giro::impronta;
namespace {
juce::String utf(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }
const juce::Colour teal{0xff63dbc0}, ink{0xff10161d}, soft{0xffb4c4d3}, card{0xff1d2934};
juce::String nameOf(int midi) {
    return utf(giro::pcName(midi, true)) + juce::String(midi / 12 - 1);
}
}

ImprontaPanel::ImprontaPanel(juce::AudioDeviceManager& devices, std::string archiveFile)
    : manager(devices), archivePath(std::move(archiveFile)) {
    for (auto* button : {&recent,&weeks,&record,&drill,&clear,&hear,&next,&backBeat,&forwardBeat}) {
        addAndMakeVisible(button);
        button->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a3b4b));
        button->setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff226960));
    }
    record.setColour(juce::TextButton::buttonColourId, teal);
    record.setColour(juce::TextButton::textColourOffId, ink);
    recent.onClick = [this] { weekly=false; refresh(true); };
    weeks.onClick = [this] { weekly=true; readHistory(); refresh(false); };
    record.onClick = [this] { if (onRecord) onRecord(false); };
    drill.onClick = [this] { if (onRecord) onRecord(true); };
    clear.onClick = [this] {
        if (!armed) {
            armed = true;
            clear.setButtonText("Conferma");
            notifyUser(utf("Eliminare tutte le sessioni e l’audio in memoria? Premi Conferma."));
            return;
        }
        stopPreview();
        try {
            Archive(archivePath).clear();
            session = {}; stats = {}; history = {}; take.reset();
            dirty = false; dbError.clear();
            notifyUser("Archivio svuotato.");
        } catch (const std::exception& e) { dbError=utf(e.what()); }
        refresh(false);
    };
    addAndMakeVisible(report);
    report.setMultiLine(true,true);
    report.setReadOnly(true);
    report.setScrollbarsShown(true);
    report.setFont(juce::Font(juce::FontOptions(15.f)));
    report.setColour(juce::TextEditor::backgroundColourId, ink);
    report.setColour(juce::TextEditor::outlineColourId, ink);
    report.setColour(juce::TextEditor::textColourId, juce::Colour(0xffebf3fa));
    for (auto* l : {&location,&instruction,&status,&latencyLabel}) {
        addAndMakeVisible(l);
        l->setColour(juce::Label::textColourId, soft);
        l->setFont(juce::Font(juce::FontOptions(13.f)));
    }
    instruction.setColour(juce::Label::textColourId, teal);
    instruction.setFont(juce::Font(juce::FontOptions(15.f)));
    location.setFont(juce::Font(juce::FontOptions(15.f,juce::Font::bold)));
    addAndMakeVisible(cursor);
    cursor.setSliderStyle(juce::Slider::LinearHorizontal);
    cursor.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    cursor.setColour(juce::Slider::trackColourId,teal);
    cursor.onValueChange=[this] { selectBeat(); };
    cursor.setTitle("Movimento da riascoltare");
    addAndMakeVisible(correction);
    correction.setRange(-150,150,1);
    correction.setValue(0);
    correction.setSliderStyle(juce::Slider::IncDecButtons);
    correction.setTextBoxStyle(juce::Slider::TextBoxLeft,false,58,24);
    correction.setTextValueSuffix(" ms");
    latencyLabel.setText("Latenza extra",juce::dontSendNotification);
    addAndMakeVisible(note);
    note.addItem("Nessuna",1);
    for (int m=23; m<=78; ++m) note.addItem(nameOf(m),m+2);
    note.setTitle("Correggi la nota");
    note.onChange = [this] {
        const auto i = size_t(cursor.getValue());
        if (active || analysing() || i>=session.notes.size() || note.getSelectedId()<=0) return;
        auto& o=session.notes[i];
        o.midi=note.getSelectedId()==1 ? -1 : note.getSelectedId()-2;
        if (o.midi<0) o.timed=false;
        store(); refresh(false);
    };
    backBeat.setTitle("Movimento precedente"); forwardBeat.setTitle("Movimento successivo");
    backBeat.onClick=[this] { cursor.setValue(cursor.getValue()-1,juce::sendNotificationSync); };
    forwardBeat.onClick=[this] { cursor.setValue(cursor.getValue()+1,juce::sendNotificationSync); };
    hear.onClick=[this] { listen(); };
    next.onClick=[this] {
        auto it = std::upper_bound(focus.examples.begin(),focus.examples.end(),size_t(cursor.getValue()));
        if (it == focus.examples.end()) it=focus.examples.begin();
        if (it != focus.examples.end()) cursor.setValue(double(*it),juce::sendNotificationSync);
        listen();
    };
    setSize(736,586);
    refresh(false);
}

void ImprontaPanel::paint(juce::Graphics& g) {
    g.fillAll(ink);
    g.setColour(card);
    g.fillRoundedRectangle(18.f,60.f,700.f,78.f,10.f);
    g.fillRoundedRectangle(18.f,370.f,700.f,80.f,10.f);
    g.setColour(teal);
    for (int i=0; i<5; ++i) {
        const int h[] = {10,19,27,16,8};
        g.fillRoundedRectangle(float(22+i*6),32.f-float(h[i])*.5f,3.f,float(h[i]),1.5f);
    }
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::FontOptions(23.f,juce::Font::bold)));
    g.drawText("Impronta",64,12,180,38,juce::Justification::centredLeft);
    g.setColour(soft);
    g.setFont(juce::Font(juce::FontOptions(13.f)));
    g.drawText(utf("Walking in quarti   ·   Scopri come suoni"),197,14,300,36,juce::Justification::centredLeft);
    g.drawText(utf("Solo in locale. Note in archivio, audio in memoria fino alla prossima registrazione o alla chiusura."),
               21,451,696,22,juce::Justification::centredLeft);
    g.drawText(utf("Registra il brano e il loop selezionati, fino a 15 minuti. Gli esercizi sono esclusi dal rapporto settimanale."),
               21,472,696,20,juce::Justification::centredLeft);
}

void ImprontaPanel::resized() {
    recent.setBounds(504,17,106,30); weeks.setBounds(614,17,104,30);
    instruction.setBounds(30,63,676,72);
    report.setBounds(20,146,696,216);
    location.setBounds(28,376,313,32);
    note.setBounds(346,378,108,28);
    hear.setBounds(464,378,96,28); next.setBounds(568,378,138,28);
    backBeat.setBounds(30,412,36,28); forwardBeat.setBounds(670,412,36,28);
    cursor.setBounds(72,412,592,28);
    status.setBounds(16,494,705,32);
    record.setBounds(18,534,132,34); drill.setBounds(158,534,142,34);
    latencyLabel.setBounds(316,534,96,34); correction.setBounds(410,536,137,30);
    clear.setBounds(582,534,136,34);
}

void ImprontaPanel::open() {
    if (dirty) store();
    if (weekly || session.notes.empty()) readHistory();
    if (session.notes.empty()) weekly=history.week.sessions>0;
    refresh(true);
}
void ImprontaPanel::readHistory() {
    try {
        history=Archive(archivePath).load(juce::Time::currentTimeMillis());
        if (!dirty) dbError.clear();
    } catch (const std::exception& e) { dbError=utf(e.what()); }
}
void ImprontaPanel::store() {
    stats={}; stats.add(session);
    dirty=true;
    try {
        Archive(archivePath).save(stamp,session);
        dirty=false;
        dbError.clear();
    } catch (const std::exception& e) { dbError=utf(e.what()); }
}

void ImprontaPanel::notifyUser(juce::String s) { notice=s; updateStatus(); }
void ImprontaPanel::updateStatus() {
    status.setText(dbError.isEmpty() ? notice : utf("Archivio locale: ")+dbError,juce::dontSendNotification);
}

void ImprontaPanel::refresh(bool selectExample) {
    armed=false; clear.setButtonText("Cancella dati");
    const bool busy=active || analysing();
    const bool hasTake=!weekly && !session.notes.empty() && !busy;
    const auto& data = weekly ? history.week : stats;
    focus=suggest(data);
    recent.setToggleState(!weekly,juce::dontSendNotification);
    weeks.setToggleState(weekly,juce::dontSendNotification);
    for (auto* b : {&weeks,&recent,&clear,&record}) b->setEnabled(!busy);
    drill.setEnabled(!busy && !focus.exercise.empty());
    correction.setEnabled(!busy);
    juce::String title;
    if (busy) title = active ? "Registrazione in corso. Premi Stop in Giro." : "Analisi del basso in corso...";
    else if (!data.sessions) title = utf("Accendi Basso dal vivo, seleziona il giro e premi Registra giro. Suona una nota per movimento. Dopo Stop potrai ascoltare e correggere ogni passaggio.");
    else title = utf(focus.finding + (focus.exercise.empty() ? "" : "\n" + focus.exercise));
    instruction.setText(title,juce::dontSendNotification);
    std::string summary = weekly ? history.describeWeeks() : describe(stats);
    if (!weekly && !session.notes.empty()) summary=std::string(session.drill?"ESERCIZIO":"GIRO LIBERO")+"   ·   "+session.key+"\n"+summary;
    if (!weekly && session.notes.empty())
        summary="PRIMA SESSIONE\n\nScegli il canale di ingresso in Radice. Impronta ascolta il segnale pulito prima degli effetti. "
                "Il conteggio iniziale non influisce sulle statistiche.\n\n"
                "La latenza della scheda viene compensata automaticamente. Se gli attacchi sono sistematicamente in ritardo per una latenza aggiuntiva nota, aggiungila in millisecondi prima di registrare.";
    report.setText(busy ? juce::String() : utf(summary),false);
    report.setCaretPosition(0);
    if (weekly) stopPreview();
    note.setEnabled(hasTake); hear.setEnabled(hasTake); cursor.setEnabled(hasTake);
    backBeat.setEnabled(false); forwardBeat.setEnabled(false);
    next.setEnabled(hasTake && !focus.examples.empty());
    if (hasTake) {
        cursor.setRange(0,double(std::max<size_t>(1,session.notes.size()-1)),1);
        cursor.setEnabled(session.notes.size()>1);
        if (selectExample) cursor.setValue(focus.examples.empty()?0.:double(focus.examples.front()),juce::dontSendNotification);
        selectBeat();
    } else {
        note.setSelectedId(0,juce::dontSendNotification);
        location.setText(weekly?"Riascolto nella scheda Sessione":"Riascolto dopo la registrazione",juce::dontSendNotification);
    }
    updateStatus();
}

void ImprontaPanel::selectBeat() {
    const auto i=size_t(cursor.getValue());
    if (i>=session.notes.size()) return;
    backBeat.setEnabled(i>0); forwardBeat.setEnabled(i+1<session.notes.size());
    const auto& o=session.notes[i];
    juce::String text="Giro "+juce::String(o.chorus)+"   "+juce::String(o.bar)+"."+juce::String(o.beat)+"   "+utf(o.chord);
    const auto c=giro::parseChord(o.chord);
    if (o.midi>=0 && c.valid && !c.nc) text+="   grado "+utf(degree(o.midi-c.rootPc));
    if (o.timed) text+="   "+juce::String(o.offsetMs)+" ms";
    location.setText(text,juce::dontSendNotification);
    note.setSelectedId(o.midi<0?1:o.midi+2,juce::dontSendNotification);
}

std::pair<int,int> ImprontaPanel::drillBars() const {
    if (weekly || focus.examples.empty()) return {-1,-1};
    const auto selected=size_t(cursor.getValue());
    auto it=std::lower_bound(focus.examples.begin(),focus.examples.end(),selected);
    const size_t i=it==focus.examples.end()?focus.examples.back():*it;
    if (i<1 || i>=session.notes.size()) return {-1,-1};
    // Include the lead-in even when both chords fall in the same bar.
    const size_t pre=i>=2 && session.notes[i-2].chorus==session.notes[i].chorus?i-2:i-1;
    return {session.notes[pre].bar-1,session.notes[i].bar-1};
}
juce::String ImprontaPanel::goal() const { return utf(focus.exercise); }

bool ImprontaPanel::begin(const giro::Sequence& seq, const juce::String& key, bool guided, double sr, double latency) {
    if (active || analysing()) return false;
    if (dirty) {
        store();
        if (dirty) {
            updateStatus();
            return false;
        }
    }
    const double delay=latency+correction.getValue()*.001;
    stopPreview();
    try {
        auto fresh=std::make_unique<Take>(seq,sr,delay);
        take=std::move(fresh);
    } catch (const std::exception& e) { notifyUser(utf(e.what())); return false; }
    session={key.toStdString(),guided,0,{}};
    stamp=juce::Time::currentTimeMillis();
    stats={}; weekly=false; dirty=false; notice.clear();
    {
        const juce::ScopedLock lock(manager.getAudioCallbackLock());
        interrupted=false;
        active=true;
    }
    refresh(false);
    return true;
}

void ImprontaPanel::finish() {
    if (!active) return;
    {
        const juce::ScopedLock lock(manager.getAudioCallbackLock());
        active=false;
    }
    session.seconds=juce::roundToInt(take->duration());
    auto* audio=take.get();
    job=std::async(std::launch::async,[audio]{return audio->transcribe();});
    refresh(false);
}

bool ImprontaPanel::poll() {
    if (!analysing() || job.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return false;
    try {
        session.notes=job.get();
        if (!session.notes.empty()) store();
        if (take->full()) notice="Limite di 15 minuti raggiunto.";
        else if (interrupted) notice="Ingresso interrotto. Analisi della parte disponibile.";
        else if (!stats.notes) notice="Nessuna nota stabile. Verifica livello e ingresso in Radice.";
        else notice=utf("Scorri i movimenti e correggi le note dal menu. Una preferenza musicale non è un errore.");
    } catch (const std::exception& e) { notice=utf(e.what()); }
    refresh(true);
    return true;
}

void ImprontaPanel::listen() {
    if (!take || active || analysing() || weekly || session.notes.empty()) return;
    if (canPreview && !canPreview()) { notifyUser("Ferma Giro prima del riascolto."); return; }
    const auto i=std::min(size_t(cursor.getValue()),session.notes.size()-1);
    const juce::ScopedLock lock(manager.getAudioCallbackLock());
    from=std::max(0., session.notes[i>=3?i-3:0].seconds-.12);
    until=i+2<session.notes.size()?session.notes[i+2].seconds:take->duration();
    position=from;
    replay=true;
}

void ImprontaPanel::stopPreview() {
    const juce::ScopedLock lock(manager.getAudioCallbackLock());
    replay=false;
}
void ImprontaPanel::deviceChanged() {
    if (active) interrupted=true;
    replay=false;
}

bool ImprontaPanel::process(const float* a,const float* b,int source,bool live,double before,double after,
                            const juce::AudioSourceChannelInfo& info,double sr) {
    if (active && !interrupted.load()) {
        if (!live || !a) interrupted=true;
        else {
            take->append(a,b,source,info.numSamples,before,after);
            if (take->full()) interrupted=true;
        }
    }
    if (!replay || sr<=0 || info.buffer->getNumChannels()<1) return false;
    float* dst=info.buffer->getWritePointer(0,info.startSample);
    take->play(dst,info.numSamples,from,until,sr,position);
    for (int c=1;c<info.buffer->getNumChannels();++c) info.buffer->copyFrom(c,info.startSample,dst,info.numSamples);
    if (position>=until) replay=false;
    return true;
}

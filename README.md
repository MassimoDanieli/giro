# Giro

App nativa (C++ / JUCE) per giri di accordi play-along: griglia stile lead sheet, basso (walking nello swing, con note di approccio), comping e batteria, **import MIDI con riconoscimento degli accordi**, e **accordo corrente evidenziato in rosso** durante la riproduzione.

- Su macOS i suoni sono quelli del synth General MIDI di Apple (DLSMusicDevice): contrabbasso, piano, batteria. Su Linux/Windows un synth interno.
- **Import da iReal Pro**: incolla un link `irealb://` (un brano, più brani o una playlist) oppure apri/trascina l'export HTML della playlist: ripetizioni, finali 1./2., `x`, `r`, coda e segno vengono espansi in una griglia lineare; stile e tempo stimati dallo stile iReal.
- Stili: swing, bossa, straight 8, ballad, shuffle blues. Metri da 2/4 a 7/4.
- Tempo (anche dal vivo), trasposizione (riscrive la griglia), loop su un intervallo di battute, count-in, numero di giri, mix dei tre strumenti, tasto **Senza basso** (o `B`) per suonarlo tu.
- **Basso dal vivo**: colleghi il basso alla scheda audio e lo suoni sul giro attraverso [Radice](https://github.com/MassimoDanieli/radice), il rig NAM + IR compilato dentro Giro.
- Libreria salvata in `~/Library/Application Support/Giro/library.json` (6 giri d'esempio al primo avvio).

## Basso dal vivo (Radice)

1. Premi **Basso dal vivo**. La prima volta si apre **Audio…**: scegli scheda, ingresso e uscita, poi chiudi la finestra. macOS chiede il permesso per il microfono: serve per qualsiasi ingresso audio.
2. **Radice…** apre il rig completo: capture NAM, cab IR, EQ, compressore, delay, riverbero, accordatore, preset `.radice`. In alto scegli Input 1 o Input 2.
3. **Senza basso** (o `B`) toglie il basso di Giro.

- Parte sempre spento e si spegne da solo se la scheda viene scollegata, per evitare il Larsen. L'ingresso resta chiuso finché è spento.
- Dal rig passa solo il tuo basso; un limiter protegge la somma con l'accompagnamento. Il delay segue i BPM di Giro con SYNC e il tempo dell'host attivi.
- Rig e scheda audio sono ricordati in `settings.xml`, accanto alla libreria. Mappa MIDI e libreria di capture sono in comune con l'app Radice.
- Se il livello resta su "nessun segnale": System Settings → Privacy & Security → Microphone → Giro.
- Per la latenza scegli in **Audio…** un buffer di 64 o 128 campioni.

Per aggiornare Radice cambia commit e versione in `CMakeLists.txt` (e il commit di NAM, se Radice l'ha cambiato).

## Impronta · Scopri come suoni

Impronta analizza il walking **in quarti** sul giro che stai suonando. Il normale pulsante **Play** lascia la registrazione spenta. Tutto funziona sul computer, anche senza connessione o account.

### Prima prova

1. Scegli **Blues in F** e un tempo comodo, ad esempio 80 BPM. Imposta almeno tre giri. Per concentrarti su un cambio, seleziona le battute di partenza e di arrivo.
2. Attiva **Basso dal vivo**. In **Audio…** scegli la scheda. In **Radice…** seleziona il canale usato dal basso. Controlla il livello e ascolta l’accompagnamento in cuffia.
3. Apri **Impronta** nella barra dei comandi o nel menu **Basso**. Premi **Registra giro**. Giro esclude temporaneamente il basso automatico e ascolta l’ingresso selezionato prima degli effetti. Puoi cambiare BPM mentre suoni.
4. Suona una nota per movimento. Premi **Stop** o **REC / Stop**, oppure lascia finire i giri. L’analisi parte alla fine. Un cambio di dispositivo o l’interruzione dell’ingresso terminano la presa. Limite di 15 minuti per registrazione.
5. In **Sessione** sposta il cursore tra i movimenti. **Ascolta** riproduce il basso pulito attorno al punto selezionato. **Altro esempio** passa all’occorrenza successiva della figura segnalata. Usa il menu delle note per correggere l’altezza o scegliere **Nessuna**. Le statistiche si aggiornano senza duplicare la sessione.
6. Con **Esercizio x 4** suona seguendo la consegna che compare sotto la griglia. Se la sessione individua un cambio sullo stesso brano, Giro isola il passaggio e poi ripristina il loop. Con un suggerimento generale, un altro brano o il rapporto settimanale, si usa il giro attualmente selezionato. Vengono attivati count-in e quattro ripetizioni solo per l’esercizio.

### Leggere il rapporto

- **Sessione** mostra la copertura (note riconosciute / movimenti), gradi rispetto all’accordo, note dell’accordo, estensione, direzione, salti e attacchi. Ogni percentuale include il denominatore. Una scelta frequente può essere intenzionale.
- **Cambi** considera solo due movimenti consecutivi con note osservate e accordi validi nello stesso chorus. Si misura prima la frequenza degli arrivi sulla fondamentale. Fra questi, da sotto e da sopra significano un semitono reale, con l’ottava corretta. Un’inversione scritta con basso diverso dalla fondamentale è esclusa dagli obiettivi di risoluzione.
- **Figure** cerca i primi quattro movimenti su un unico accordo e raggruppa gli ultimi due gradi dello stesso accordo e il primo del successivo per qualità e distanza fra le fondamentali, anche in tonalità diverse. Una lacuna interrompe la sequenza. Le ripetizioni di gradi sono ammesse. Le figure più frequenti riportano anche il numero di sessioni distinte.
- **Tempo** mostra lo scarto mediano rispetto alla griglia, la dispersione centrale (IQR) e, con almeno 12 attacchi, la mediana del primo e dell’ultimo terzo della presa. Un valore positivo indica ritardo. Giro sottrae le latenze di ingresso e uscita dichiarate dal dispositivo. **Latenza extra** permette di compensare un ulteriore ritardo misurato prima di avviare una presa. Evita di interpretare ogni scarto come un errore musicale.
- **7 giorni** confronta due finestre mobili di sette giorni, separa le tonalità della settimana e mostra un andamento su otto settimane. Gli esercizi guidati sono esclusi dalle statistiche del repertorio libero.
- **Suggerimenti** usa regole locali. Segnala un approccio presente in almeno il 65% di cinque o più arrivi, oppure una figura presente in almeno tre passaggi e nella metà delle occasioni comparabili. A parità di altre condizioni privilegia le figure osservate in più sessioni. Non assegna voti alla creatività.

### Dati e limiti

La trascrizione stima al massimo una nota per quarto. Il rilevatore confronta due finestre del segnale e lascia vuoti i punti incerti. Slide, doppie note, ottavi, rumore, corde che continuano a vibrare e attacchi leggeri possono produrre errori. L’attacco entra nelle statistiche temporali solo quando è distinguibile. Verifica a orecchio i passaggi importanti. I test con segnali sintetici non misurano l’accuratezza sul tuo strumento.

L’audio mono per il riascolto resta in RAM, a frequenza ridotta, fino a una nuova presa, alla cancellazione o alla chiusura. Aspetta il rapporto prima di uscire. **Impronta** salva data, durata, tonalità, tipo di sessione, posizione, accordo, nota e scarto temporale in `impronta.sqlite3` accanto a `library.json`. Il database resta sul disco fino alla cancellazione. **Cancella dati → Conferma** elimina l’intero storico di Impronta e l’ultima presa, lasciando intatti brani e preset. Non servono servizi di IA.

## Compilare su Mac

Impronta usa la libreria di sistema SQLite 3 (SDK di macOS, su Debian/Ubuntu pacchetto `libsqlite3-dev`). CMake deve poter trovare gli header e la libreria.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release      # scarica JUCE 8.0.17 da GitHub la prima volta
cmake --build build --target Giro -j8
open build/Giro_artefacts/Release/Giro.app     # oppure trascinala in /Applications
```

Con un JUCE già sul disco: `cmake -B build -DGIRO_JUCE_DIR=/percorso/JUCE`.
Per lavorarci in Xcode: `cmake -B xcode -G Xcode && open xcode/Giro.xcodeproj`.

Il workflow `.github/workflows/build.yml` compila su macOS e Linux, esegue i test e pubblica `Giro-mac.zip` come artifact di ogni push.

## Test

```bash
cmake --build build --target giro_tests giro_ireal_tests giro_engine_test giro_live_test && (cd build && ctest --output-on-failure)
```

`giro_ireal_tests` confronta l'import iReal con i vettori del progetto pyRealParser; `giro_tests` copre parsing degli accordi, formato della griglia, trasposizione (es. Blues in F → C), parser SMF e riconoscimento accordi; `giro_engine_test` fa un render offline del motore audio (timing, count-in, cambio tempo, stop); `giro_live_test` verifica offline il percorso ingresso → Radice → somma.

Il target `giro_tests` compila anche `impronta_tests`. Per provare il solo motore di analisi con un compilatore C++17 e SQLite, senza JUCE, dalla radice del repository puoi usare

```bash
c++ -std=c++17 -O2 tests/test_impronta.cpp impronta/*.cpp core/theory.cpp core/chart.cpp core/patterns.cpp -lsqlite3 -o /tmp/giro-impronta-tests
/tmp/giro-impronta-tests
```

Il test usa gli eventi del generatore di Giro come riferimento per altezze e tempi e aggiunge casi per silenzio, rumore, armoniche, note tenute, cambi di BPM e archivio. Il test live verifica il pannello e il riascolto con un archivio temporaneo.

## Struttura

```
core/      C++17 puro, nessuna dipendenza
  theory    simboli di accordo, spelling, trasposizione
  chart     formato testo della griglia (| ... |, _, %, NC, [A]) e appiattimento in battiti
  midi      parser Standard MIDI File + riconoscimento accordi (template matching, stima tonalità)
  ireal     import link iReal Pro (irealb:// e irealbook://), de-offuscamento, espansione di ripetizioni e finali
  patterns  dal giro alla lista di eventi MIDI per stile (basso, comping, batteria)
impronta/  C++17, senza JUCE
  Take      acquisizione a memoria limitata, rilevamento del periodo e degli attacchi
  Analysis  statistiche armoniche e melodiche, figure e suggerimenti
  History   persistenza locale e confronto temporale (SQLite)
app/       JUCE
  ImprontaPanel  controlli, analisi in background, correzioni e riascolto
  Engine    scheduler sample-accurate + synth (AU DLSMusicDevice su Mac, SimpleSynth altrove)
  LiveBass  ingresso audio → Radice → somma con l'accompagnamento
  Chart     disegno della griglia, evidenziazione rossa, loop
  Main      finestra, libreria, trasporto, editor
tests/     test del core e del motore
```

## Formato della griglia

```
[A]
| F7 | Bb7 | F7 | Cm7 F7 |
| Bb7 | Bdim7 | F7 | Am7b5 D7 |
| Gm7 | C7 | F7 D7 | Gm7 C7 |
```

Battute separate da `|`; più accordi nella stessa battuta divisi in parti uguali; `_` tiene l'accordo un battito in più (`A7 _ _ Eb7` = 3+1); `%` ripete la battuta precedente; `NC` nessun accordo; `[A]` apre una sezione.

## Release firmate e notarizzate

Il workflow `.github/workflows/release.yml` parte a ogni tag `v*` (es. `git tag v0.1.1 && git push --tags`): compila universal (arm64 + x86_64), esegue i test e pubblica il DMG nella Release di GitHub.

- **Con i secret qui sotto**: firma con il Developer ID, notarizza con Apple, applica lo staple → `Giro-<versione>.dmg`.
- **Senza secret**: firma ad-hoc → `Giro-<versione>-unsigned.dmg`, pubblicata come pre-release. Al primo avvio: tasto destro sull'app → Apri.

Secret (Settings → Secrets and variables → Actions):

| Secret | Contenuto |
|---|---|
| `MAC_CERT_P12` | certificato **Developer ID Application** esportato da Portachiavi come `.p12`, in base64 (`base64 -i cert.p12 \| pbcopy`) |
| `MAC_CERT_PASSWORD` | password scelta all'esportazione del `.p12` |
| `ASC_KEY_ID` | Key ID della API key di App Store Connect (Users and Access → Integrations → App Store Connect API) |
| `ASC_ISSUER_ID` | Issuer ID della stessa pagina |
| `ASC_KEY_P8` | contenuto del file `AuthKey_XXXX.p8` |

## Licenza

Il codice di Giro è MIT (`LICENSE`). L'app compilata contiene Radice, che è AGPL-3.0-only, e si distribuisce quindi secondo la AGPL-3.0 (`LICENSE-AGPL-3.0`). NAM core è MIT; JUCE è usato sotto AGPLv3.

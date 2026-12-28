# Radice dentro Giro

Approvato da Max il 28 dicembre 2026.

**Perché:** suonare il proprio basso, col suono di Radice, sul giro che Giro accompagna, in una sola app.

## Cosa fa
- **Basso dal vivo** (spento a ogni avvio, contro il Larsen) apre l'ingresso audio e lo passa in Radice.
- **Radice…** apre il rig completo in una finestra. **Audio…** sceglie scheda, ingressi e MIDI.
- Solo l'ingresso passa dal rig; piano, batteria e basso sintetico si sommano dopo, puliti. Un limiter evita il clipping della somma.
- Giro dà i propri BPM al rig (delay con SYNC + tempo dell'host).
- Un rig unico per tutta l'app, ricordato insieme alla scheda audio.

## Fuori
Rig per brano, versione iPad, modifiche a Radice.

## Approcci
1. **Sorgenti di Radice scaricati a commit fisso e compilati in Giro — scelto.** Un'app sola, un solo Radice da mantenere.
2. Copiare i file: due copie che divergono.
3. Ospitare l'AU installato: chi usa Giro deve installare anche Radice.

## Vincoli
- Giro e Radice usano lo stesso JUCE (8.0.17-security). L'app passa a C++20 e CMake 3.24; `core/` resta C++17.
- Radice è AGPL-3.0-only: il codice di Giro resta MIT, l'app compilata si distribuisce come AGPL-3.0.
- macOS: testo del permesso microfono ed entitlement `audio-input` nella firma.

## Passi
1. CMake: compilare Radice (Processor, Editor, Workbench) e NAM core nel target Giro.
2. `app/LiveBass`: ingresso → rig → somma → limiter, playhead con i BPM; test offline `tests/test_live.cpp`.
3. `MainComponent`: tre comandi, finestre, impostazioni in `settings.xml`.
4. Entitlement, CI, licenza, README.

## Casi da provare
Ingresso spento: il microfono non si sente mai. Ingresso mono. Blocco più grande del previsto. Cambio di sample rate. Stato del rig corrotto o vuoto.

# ZYGOTE COMP — Manuale utente

Versione 0.1.0 (anteprima di sviluppo, 20/12/2026). Formato VST3 per Windows (64 bit).

## 1. Che cos'è
ZYGOTE COMP è un processore di dinamica per **voce cantata e parlata**. Oltre a livellare il
volume come un compressore, distingue gli eventi vocali che un compressore tradizionale tratta
tutti allo stesso modo: **sibilanti**, **pop delle plosive**, **attacchi consonantici**, **respiri
e pause**. Ogni decisione è DSP deterministico e spiegabile (nessuna intelligenza artificiale,
nessuna connessione di rete) e la latenza è **zero**.

Non fa miracoli: non rimuove rumore, riverbero, distorsione o clipping presenti nella
registrazione. Quando la sorgente ha problemi che la dinamica non può riparare, il risultato lo
mostrerà.

## 2. Installazione
0. Versione pronta: scarica `ZYGOTE-COMP-v0.1.0-windows-x64-VST3.zip` dalla pagina Releases di
   https://github.com/ZygoteCode/ZYGOTE-COMP ed estrai la cartella `ZYGOTE COMP.vst3`.
1. Se compili dai sorgenti, il plugin si trova in
   `build\release\Source\ZygoteComp_artefacts\Release\VST3\ZYGOTE COMP.vst3` (cartella).
2. Copia l'intera cartella `ZYGOTE COMP.vst3` in `C:\Program Files\Common Files\VST3`
   (servono i diritti di amministratore), oppure aggiungi la cartella di build ai percorsi di
   scansione del tuo DAW (REAPER: *Preferences → Plug-ins → VST*).
3. Riesegui la scansione dei plugin nel DAW. Il plugin appare come **ZYGOTE COMP**
   (produttore *ZygoteCode*, categoria *Fx | Dynamics*).

Per compilarlo dai sorgenti vedi `README.md`.

## 3. Avvio rapido
1. Inserisci ZYGOTE COMP sulla traccia voce (mono o stereo).
2. Scegli un **modo** (riga in alto). Un clic carica anche i valori consigliati per quel modo;
   **Ctrl+clic** cambia solo la strategia di elaborazione lasciando i tuoi controlli invariati.
3. Regola **Threshold** finché il meter **GR** mostra 3–6 dB di riduzione sulle frasi forti.
4. Usa **Amount** per dosare l'intera elaborazione (0 % = completamente trasparente).
5. Compensa il livello con **Output** oppure attiva **AUTO GAIN** per confronti a pari loudness.

In alternativa: attiva **AUTO**, fai suonare almeno 10–20 secondi di voce e lascia che il plugin
proponga soglia, ratio, de-ess, protezione dai pop, lift e filtro del sidechain.

## 4. I modi (strategie di elaborazione)
I modi non sono semplici preset: cambiano costanti interne e regole del motore AVDA.

| Modo | Per che cosa | Carattere della strategia |
|---|---|---|
| **Natural** | voce espressiva, intervento minimo | rivelatore lento, molta memoria di frase, picchi solo di sicurezza |
| **Studio** | uso generale, equilibrato | valori medi su tutti i motori |
| **Intimate** | parlato a distanza ravvicinata | forte protezione dai pop, congelamento pieno nelle pause, lift |
| **Broadcast** | parlato costante | controllo dei picchi fermo, lift, congelamento pieno |
| **Singing** | canto, note tenute | rivelatore lento (non insegue il vibrato), memoria alta |
| **Power Vocal** | voce densa e in primo piano | rivelatore veloce, picchi stretti, niente congelamento |
| **Transparent** | controllo prevedibile | compressore RMS a ginocchio morbido senza comportamenti adattivi |

## 5. Controlli
**Principali**
- **Threshold** — livello (potenza, dB) da cui inizia il livellamento. Una sinusoide a fondo scala
  vale −3 dB in questa scala.
- **Amount** — profondità di tutte le azioni dinamiche (GR, lift, de-ess, taglio pop).
- **Attack / Release** — costanti di tempo del leveler (convenzione 63 %). Dopo una compressione
  prolungata **Phrase Memory** aggiunge un secondo stadio di rilascio più lento.
- **Mix** — miscela dry/wet (compressione parallela). Input/Output — guadagni prima e dopo.

**Avanzati**
- **Ratio, Knee** — curva di compressione del leveler.
- **Peak Ceiling** — soglia del controllo dei picchi, relativa alla soglia principale.
- **Articulation** — protegge gli attacchi consonantici (meno compressione sulle consonanti).
- **Sibilance** — impedisce alle sibilanti di comandare la compressione di tutta la voce.
- **De-Ess / Sib Freq** — riduzione a banda divisa solo della sibilanza *eccessiva per quella voce*.
- **Plosive / Pop Cut / Pop Freq** — impedisce ai pop di comandare la compressione e, solo durante
  il pop, applica un taglio delle basse (nessun passa-alto permanente).
- **Phrase Memory** — rilascio più lento dopo frasi compresse a lungo e congelamento del guadagno
  in pause e respiri (il rumore di fondo non viene "pompato" su).
- **Lift** — sollevamento massimo delle frasi deboli, limitato automaticamente dal rumore di fondo.
- **SC HPF** — filtro passa-alto dei rivelatori.
- **Auto Amount** — quanto AUTO si sposta dai valori del modo verso la propria raccomandazione.
- **Character / Drive** — colorazione opzionale *ispirata* a tendenze di circuiti (non
  un'emulazione): *FET-Inspired* aggiunge un'armonica pari che cresce con la riduzione di
  guadagno; *Transformer-Inspired* satura solo le basse frequenze. Off o Drive 0 % = intatto.
- **AUTO GAIN** — compensazione di loudness lenta (≈10 s), utile per confronti A/B onesti.
- **BYPASS** — bypass senza clic (dissolvenza di 20 ms), collegato al bypass del DAW.

## 6. AUTO
Con **AUTO** attivo il plugin analizza solo la voce attiva (livelli, dinamica, variazione fra
frasi, sibilanti, pop, rumore di fondo) e, raggiunta una confidenza sufficiente (≈10 s di voce),
regola soglia, ratio, de-ess, protezione pop, lift e SC HPF con isteresi. **Se muovi tu un
controllo, AUTO non lo tocca più**; **APPLY RECOMMENDED** applica subito tutti i valori consigliati e
annulla queste esclusioni. Lo stato è visibile nella barra dei motori ("AUTO listening …",
"AUTO active"). AUTO non stima genere, identità, emozioni o parole: solo grandezze acustiche.

## 7. Preset
- Barra in alto: **<** / **>** per scorrere, clic sul nome per il menu per categorie (con
  ★ Preferiti), **★** per aggiungere ai preferiti, **SAVE** per salvare, **…** per rinominare,
  duplicare, eliminare (nel cestino) e aprire la cartella.
- **123 preset di fabbrica** in 8 categorie (Spoken Voice, Singing, Microphone and Recording,
  Dynamic Problems, Creative Processing, Broadcast and Loudness, Mode Starters, Utility). Ogni preset
  dichiara sorgente prevista, risultato atteso e limiti (menu **…** → *About this preset*).
- I preset presuppongono una voce registrata con picchi intorno a −10…−6 dBFS: adatta Threshold o
  Input al tuo livello. Un asterisco accanto al nome indica modifiche non salvate.
- Preset utente: `Documenti\ZYGOTE COMP\Presets\User` (file JSON leggibili e versionati).

## 8. Leggere l'interfaccia
- **IN / OUT** — livelli di picco con mantenimento. **GR** — riduzione totale.
- **Vista dinamica** — in alto livello d'ingresso (grigio) e d'uscita (bianco); in basso i
  contributi separati alla riduzione: leveler (azzurro), picchi (ambra), sibilanti (viola), pop
  (rosso) e lift (verde).
- **Barra dei motori** — VOICE (voce attiva), ARTICULATION, SIBILANCE, PLOSIVE si accendono quando
  il rispettivo rivelatore interviene; a destra livello di frase, rumore di fondo, stato AUTO.

## 9. Dati tecnici
- Latenza: **0 campioni**. Ingressi: mono→mono, stereo→stereo (guadagno collegato: immagine
  stereo invariata). Frequenze: 44,1 / 48 / 88,2 / 96 / 176,4 / 192 kHz.
- CPU misurata (impostazioni più pesanti, stereo, un core del sistema di sviluppo): ~1,2 % a
  44,1/48 kHz, ~2,6–3 % a 96 kHz, ~5–6 % a 192 kHz.
- Nessuna allocazione di memoria, lock o accesso a disco nel thread audio (verificato da test).

## 10. Limiti noti
- Senza lookahead, i primi istanti di un transitorio più rapido dell'attacco possono superare il
  Peak Ceiling.
- I pop con energia quasi tutta sopra 60 Hz vengono riconosciuti meno di frequente.
- Le soglie dei rivelatori sono state tarate e misurate su un corpus vocale sintetico etichettato:
  la taratura su registrazioni reali è in corso (vedi `Analysis/Reports/M3_REPORT.md`).
- In pause e respiri ZYGOTE COMP alza il rumore meno di un compressore veloce, ma più di un
  livellatore molto lento: è un compromesso a favore della costanza del livello e delle code di frase.

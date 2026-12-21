# ZYGOTE COMP — Manuale utente

Versione 0.2.0 (20/12/2026). Formato VST3 per Windows (64 bit), più un'applicazione Standalone.

## 1. Che cos'è
ZYGOTE COMP è un processore di dinamica per **voce cantata e parlata**. Oltre a livellare il
volume come un compressore, distingue gli eventi vocali che un compressore tradizionale tratta
tutti allo stesso modo: **sibilanti**, **pop delle plosive**, **attacchi consonantici**, **respiri
e pause**. Dalla versione 0.2 fa anche due cose che i compressori in genere non sanno fare:

- **porta sillabe forti e deboli allo stesso livello** (e viceversa), con un guadagno per sillaba
  che non deforma la sillaba stessa (*Syllable*);
- **porta la voce lontana dal microfono al livello della voce vicina**, distinguendo un cambio di
  distanza da un cambio di intenzione espressiva (*Distance*).

Ogni decisione è DSP deterministico e spiegabile (nessuna intelligenza artificiale, nessuna
connessione di rete). La latenza è **zero** per impostazione; un **lookahead** facoltativo
(5–40 ms, dichiarato al DAW) migliora il livellamento sillabico.

Non fa miracoli: non rimuove rumore, riverbero, distorsione o clipping presenti nella
registrazione. Quando la sorgente ha problemi che la dinamica non può riparare, il risultato lo
mostrerà.

## 2. Installazione
0. Versione pronta: scarica `ZYGOTE-COMP-v0.2.0-windows-x64-VST3.zip` dalla pagina Releases di
   https://github.com/ZygoteCode/ZYGOTE-COMP ed estrai la cartella `ZYGOTE COMP.vst3`.
1. Se compili dai sorgenti, il plugin si trova in
   `build\release\Source\ZygoteComp_artefacts\Release\VST3\ZYGOTE COMP.vst3` (cartella).
2. Copia l'intera cartella `ZYGOTE COMP.vst3` in `C:\Program Files\Common Files\VST3`
   (servono i diritti di amministratore), oppure aggiungi la cartella di build ai percorsi di
   scansione del tuo DAW (REAPER: *Preferences → Plug-ins → VST*).
3. Riesegui la scansione dei plugin nel DAW. Il plugin appare come **ZYGOTE COMP**
   (produttore *ZygoteCode*, categoria *Fx | Dynamics*).

Le sessioni e i preset salvati con la 0.1 si aprono con la 0.2 e suonano esattamente come prima:
tutti i motori nuovi partono spenti.

## 3. Avvio rapido
1. Inserisci ZYGOTE COMP sulla traccia voce (mono o stereo).
2. Scegli un **modo** (riga in alto). Un clic carica anche i valori consigliati per quel modo;
   **Ctrl+clic** cambia solo la strategia di elaborazione lasciando i tuoi controlli invariati.
3. Regola **Threshold** finché il meter **GR** mostra 3–6 dB di riduzione sulle frasi forti.
4. Usa **Amount** per dosare l'intera elaborazione (0 % = completamente trasparente).
5. Sillabe irregolari? Alza **Syllable** (riga principale). Voce che si allontana dal microfono?
   Alza **Distance**.
6. Compensa il livello con **Output** oppure attiva **AUTO GAIN** per confronti a pari loudness.

In alternativa: attiva **AUTO**, fai suonare almeno 10–20 secondi di voce e lascia che il plugin
proponga soglia, ratio, de-ess, protezione dai pop, lift e filtro del sidechain.

## 4. I modi (strategie di elaborazione)
I modi non sono semplici preset: cambiano costanti interne e regole del motore AVDA.

| Modo | Per che cosa | Carattere della strategia | Sillabe / distanza suggerite |
|---|---|---|---|
| **Natural** | voce espressiva, intervento minimo | rivelatore lento, molta memoria di frase, picchi solo di sicurezza | spente |
| **Studio** | uso generale, equilibrato | valori medi su tutti i motori | spente |
| **Intimate** | parlato a distanza ravvicinata | forte protezione dai pop, congelamento pieno nelle pause, lift | Syllable 20 % |
| **Broadcast** | parlato costante | controllo dei picchi fermo, lift, congelamento pieno | Syllable 30 %, Distance 40 % |
| **Singing** | canto, note tenute | rivelatore lento (non insegue il vibrato), memoria alta | Syllable 15 %, Speed 20 ms, Sensitivity 6 dB |
| **Power Vocal** | voce densa e in primo piano | rivelatore veloce, picchi stretti, niente congelamento | Syllable 25 % |
| **Transparent** | controllo prevedibile | compressore RMS a ginocchio morbido senza comportamenti adattivi | spente |

## 5. Controlli
**Riga principale**
- **Threshold** — livello (potenza, dB) da cui inizia il livellamento. Una sinusoide a fondo scala
  vale −3 dB in questa scala.
- **Attack / Release** — costanti di tempo del leveler (convenzione 63 %). Dopo una compressione
  prolungata **Phrase Memory** aggiunge un secondo stadio di rilascio più lento.
- **Amount** — profondità di tutte le azioni dinamiche (GR, lift, de-ess, taglio pop, sillabe,
  distanza).
- **Syllable** — quanto del dislivello fra sillabe viene corretto (vedi §6).
- **Distance** — quanto del calo di livello dovuto alla distanza viene recuperato (vedi §7).
- **Mix** — miscela dry/wet (compressione parallela). Input/Output — guadagni prima e dopo.

**Pagina DYNAMICS** (sezione avanzata)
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

**Intestazione e barra in basso**
- **AUTO GAIN** — compensazione di loudness lenta (≈10 s), utile per confronti A/B onesti.
- **BYPASS** — bypass senza clic (dissolvenza di 20 ms), collegato al bypass del DAW.
- **LOOKAHEAD** — Off (latenza zero) oppure 5 / 10 / 20 / 30 / 40 ms. Il DAW compensa la latenza.
  Conviene cambiarlo a trasporto fermo (durante la riproduzione il cambio è sfumato in 20 ms, ma
  alcuni DAW aggiornano la compensazione solo al riavvio). I preset non lo cambiano mai.

## 6. Sillabe forti e deboli allo stesso livello (Syllable)
Il motore trova i **nuclei vocalici** (la vocale di ogni sillaba), ne misura la loudness e assegna
a ciascuna sillaba **un solo guadagno**, tenuto costante su tutta la vocale. Così la sillaba forte
scende, quella debole sale, ma la forma di ogni sillaba (attacco, coda, consonanti) resta la sua.
Fra una sillaba e l'altra il guadagno torna verso 0 dB: le consonanti mantengono il loro livello e
il rumore nelle pause non viene modulato.

Pagina **SYLLABLE**:
- **Target** — dove si incontrano le sillabe. *Weak* (0 %): le forti scendono al livello delle
  deboli. *Typical* (50 %): entrambe vanno verso il livello tipico. *Strong* (100 %): le deboli
  salgono al livello delle forti. È il controllo del "viceversa".
- **Max Boost / Max Cut** — limiti del guadagno per sillaba. Max Boost 0 dB = solo tagli (nessun
  rumore aggiunto); Max Cut 0 dB = solo boost. I boost si fermano comunque 20 dB sopra il rumore di
  fondo.
- **Tolerance** — differenze più piccole di questo valore restano: è il contrasto naturale fra
  sillabe accentate e atone. 0 dB livella ogni differenza; 2–3 dB corregge solo le sillabe che
  "escono".
- **Speed** — velocità del passaggio al guadagno di ogni sillaba (più breve = più netto).
- **Sensitivity** — quanto deve scendere il livello fra due sillabe per considerarle separate.
  Valori bassi separano di più le sillabe legate; valori alti le raggruppano.
- **Context** — quante sillabe recenti definiscono il livello tipico (breve = segue la frase,
  lungo = un riferimento su più frasi).

**Latenza zero o lookahead?** A latenza zero il plugin deve ascoltare l'inizio di una sillaba prima
di decidere: i tagli partono circa 10 ms dentro la sillaba, i boost circa 25–30 ms più la
transizione. Con **LOOKAHEAD 20–40 ms** la stessa decisione arriva prima che la sillaba esca dal
plugin, e il guadagno è già al suo posto all'inizio della sillaba.

Quando usarlo: parlato con parole "mangiate" o accenti troppo marcati, rap, voci non allenate,
dialoghi da rendere intelligibili. Con moderazione nel canto (il livello sale naturalmente con
l'altezza della nota: usa Tolerance 2–3 dB, Speed 20 ms e **Sensitivity 6 dB**, altrimenti il
vibrato — che modula l'intensità di 4–7 dB — spezza le note lunghe in più "sillabe"). Inutile su
cori e bus a più voci.

## 7. Voce lontana allo stesso livello della voce vicina (Distance)
Quando il parlante si allontana dal microfono il livello cala (circa −6 dB per raddoppio della
distanza, meno in una stanza riverberante), un microfono direzionale perde i bassi dell'effetto di
prossimità e la stanza si sente di più. Quando invece il parlante **sceglie** di parlare più piano,
il livello cala ma cambia anche il timbro: la voce diventa più scura. Il motore usa questa differenza:
un calo con il timbro invariato è trattato come distanza e recuperato; un calo con il timbro più scuro
di uno sforzo ridotto è trattato come intenzione e lasciato quasi intatto. Il timbro di ogni vocale è
confrontato con quello tipico *di quella vocale* per il tuo parlante. I cali piccoli (sotto ~5 dB) sono
lasciati al leveler: lì il timbro cambia troppo poco per distinguere i due casi.
Dalla 0.3.1 il motore segue anche la **melodia**: una nota più bassa è naturalmente più piana (circa
0,75 dB per semitono nel canto), quindi le note basse di una melodia non vengono più prese per una voce
lontana. Funziona allo stesso modo in tutti i modi, parlato e canto.
Quanto recupera, su voci vere (Distance 100 %, Effort Guard 75 %, da 2 s dopo il cambio): 70–86 % di un
calo di 10 dB nelle note lunghe e nelle canzoni di cantanti allenati, 74 % nel parlato, 56 % in
registrazioni di dilettanti; un cambio di sforzo vero viene annullato per lo 0–8 %. Nel parlato servono
circa 4 secondi per recuperare metà del calo: per una voce che si muove di continuo abbassa **Response**.

Pagina **DISTANCE**:
- **Max Gain** — guadagno massimo che il motore può aggiungere. In ogni caso alza solo una voce
  che sta almeno 12 dB sopra il rumore di fondo, e il rumore rialzato resta almeno 25 dB sotto la
  voce vicina. Nelle pause dei tratti lontani il rumore sale dello stesso guadagno: se disturba,
  limita Max Gain.
- **Response** — velocità con cui segue un cambio di distanza (il guadagno sale con questo tempo e
  scende quattro volte più in fretta, così chi torna vicino non resta troppo alto).
- **Effort Guard** — protezione della dinamica espressiva. Al 75 % (predefinito) un calo che "suona"
  chiaramente come sforzo ridotto non viene compensato; al 100 % basta un indizio meno netto; 0 % = ogni
  calo viene compensato (livellatore verso l'alto).
- **Proximity** — riporta i bassi che un microfono direzionale perde allontanandosi, in proporzione
  al guadagno di distanza. Con microfoni omnidirezionali (lavalier, boundary) lascialo a 0 %.
- **LEARN CLOSE** — premilo mentre il parlante è nella posizione normale, vicina: livello, timbro e
  altezza di quel momento diventano il riferimento da ripristinare (salvato con la sessione). Senza
  Learn il riferimento viene seguito automaticamente. Una sessione salvata con una versione precedente
  alla 0.3.1 ritrova il livello appreso; il timbro, che ora si misura in modo diverso, viene imparato di
  nuovo dalla voce vicina. Per rifissare tutto premi di nuovo LEARN CLOSE.
- **AUTO REFERENCE** — dimentica il riferimento appreso e torna a quello automatico.
- **Room** (0.3) — riduce il riverbero tardivo, la coda della stanza che fa sembrare lontana una
  voce, usando il tempo di riverbero che stima dalla registrazione (letto nella riga di stato:
  "T60 0,45 s"). **Richiede LOOKAHEAD 20 ms o più**: lavora dentro il lookahead e non aggiunge
  latenza propria; con meno lookahead la riga di stato lo segnala e la manopola non ha effetto.
  Valori alti possono suonare "lavorati": ascolta. Non toglie il rumore della stanza.

Nelle pause il guadagno resta fermo (niente "respiro" del rumore di fondo). Senza Room una voce
lontana torna al livello giusto ma resta più "ambientata".

## 8. Respiri (Breath)
**Breath** (pagina DYNAMICS) abbassa i respiri udibili fino al valore scelto (0 = Off, fino a
−20 dB) e lascia stare il resto. Un suono è trattato come respiro se sta ben sotto le vocali del
parlante ma sopra il rumore della stanza, non ha tono (aperiodico), non è una sibilante né un pop,
non è attaccato a una vocale e dura più di una consonante ma meno di un passaggio sussurrato (oltre
~1 s il motore lo lascia stare). Funziona a latenza zero; con LOOKAHEAD 20–40 ms prende anche
l'inizio di ogni respiro. Misurato sul corpus etichettato (M11): con Breath −12 dB i respiri scendono
di 6,7–9,0 dB a latenza zero e di 7,9–10,2 dB con lookahead 40 ms; con −20 dB di 9,2–13,9 e 11,2–16,6 dB.
Vocali, finali di frase, sibilanti, aspirazioni e occlusive restano entro 0,1 dB.

## 9. Consegna: loudness e true peak (pagina DELIVERY)
- **LOUDNESS TARGET** — porta l'uscita a una loudness integrata (ITU-R BS.1770 / EBU R128): −23 LUFS
  (broadcast), −19 LUFS (file podcast mono: suona come −16 in stereo), −16 LUFS (podcast), −14 LUFS
  (piattaforme di streaming). Il guadagno si muove piano (al massimo 3 dB/s) e resta fermo nelle pause
  e nei respiri; dopo una ventina di secondi è a regime. Misurato: entro 0,3 LU dal target con il
  leveler del modo Broadcast, entro ~0,8 LU su materiale il cui livello deriva di 2 dB nel minuto.
- **TRUE PEAK** — limitatore true peak sovracampionato alla fine della catena: nessun campione e
  nessun picco fra i campioni (come lo legge un misuratore BS.1770) supera il **Ceiling** (dBTP,
  predefinito −1). Aggiunge circa 2,3 ms di latenza (108 campioni a 48 kHz), dichiarati al DAW; i
  preset non lo accendono né lo spengono (come il LOOKAHEAD). Usalo sempre con il target.
- **Lettura** — M (momentaneo), S (breve termine), I (integrato), LRA (escursione di loudness),
  TP max (picco true massimo), guadagno del target e limitazione in corso. **RESET METER** riparte
  da zero (integrato, LRA e picco).
- Se il target chiede molta limitazione al ceiling, il risultato resta un po' sotto: abbassa il
  target o tieni i picchi più bassi con il leveler.

## 10. AUTO
Con **AUTO** attivo il plugin analizza solo la voce attiva (livelli, dinamica, variazione fra
frasi, sibilanti, pop, rumore di fondo) e, raggiunta una confidenza sufficiente (≈10 s di voce),
regola soglia, ratio, de-ess, protezione pop, lift e SC HPF con isteresi. **Se muovi tu un
controllo, AUTO non lo tocca più**; **APPLY RECOMMENDED** applica subito tutti i valori consigliati e
annulla queste esclusioni. Lo stato è visibile nella barra dei motori ("AUTO listening …",
"AUTO active"). AUTO non stima genere, identità, emozioni o parole: solo grandezze acustiche.
AUTO non tocca i controlli Syllable, Distance, Breath, Room né la pagina DELIVERY.

## 11. Preset
- Barra in alto: **<** / **>** per scorrere, clic sul nome per il menu per categorie (con
  ★ Preferiti), **★** per aggiungere ai preferiti, **SAVE** per salvare, **…** per rinominare,
  duplicare, eliminare (nel cestino) e aprire la cartella.
- **149 preset di fabbrica** in 10 categorie (Spoken Voice, Singing, Microphone and Recording,
  Dynamic Problems, Creative Processing, Broadcast and Loudness, Mode Starters, Utility, Syllable
  and Distance e, dalla 0.3, **Delivery and Room**: target di loudness, Breath e Room). Nella 0.2 ogni preset esistente ha ricevuto una scelta esplicita per i
  motori nuovi (attivi dove servono, spenti su cori, preset di carattere, headset a distanza fissa,
  telefono); la descrizione lo indica. Ogni preset dichiara sorgente prevista, risultato atteso e
  limiti (menu **…** → *About this preset*).
- I preset presuppongono una voce registrata con picchi intorno a −10…−6 dBFS: adatta Threshold o
  Input al tuo livello. Un asterisco accanto al nome indica modifiche non salvate.
- I preset non salvano e non cambiano il **LOOKAHEAD**, l'interruttore **TRUE PEAK** né il riferimento
  appreso di Distance (i preset con Room ricordano nella descrizione che serve LOOKAHEAD ≥ 20 ms).
- Preset utente: `Documenti\ZYGOTE COMP\Presets\User` (file JSON leggibili e versionati).

## 12. Leggere l'interfaccia
- **IN / OUT** — livelli di picco con mantenimento. **GR** — riduzione totale.
- **Vista dinamica** — in alto livello d'ingresso (grigio) e d'uscita (bianco); al centro la corsia
  **sillabe/distanza** (zero al centro, ±12 dB): barre rosa verso l'alto = boost di sillaba, verso
  il basso = taglio di sillaba, linea azzurra = guadagno di distanza; in basso i contributi separati
  alla riduzione: leveler (azzurro), picchi (ambra), sibilanti (viola), pop (rosso) e lift (verde).
- **Barra dei motori** — VOICE (voce attiva), ARTICULATION, SIBILANCE, PLOSIVE, SYLLABLE (si accende
  sui nuclei sillabici) e DISTANCE (luminosità proporzionale al guadagno di distanza); a destra
  livello di frase, rumore di fondo, guadagno di distanza, latenza e stato AUTO.
- Pagine **SYLLABLE** e **DISTANCE**: lettura in tempo reale del guadagno di sillaba, del deficit
  di distanza, dell'evidenza di "sforzo" (quanto il calo attuale somiglia a uno sforzo ridotto) e,
  con Room, del T60 stimato e della riduzione della coda.
- Pagina **DELIVERY**: loudness M / S / I, LRA, TP max, guadagno del target e limitazione.

## 13. Dati tecnici
- Latenza: **0 campioni** (lookahead Off); con il lookahead `round(ms × fs / 1000)` campioni (es.
  960 a 48 kHz con 20 ms), più il limitatore TRUE PEAK se attivo (108 campioni a 48 kHz, 102 a
  44,1, 180 a 96, 324 a 192), dichiarati al DAW. Ingressi: mono→mono, stereo→stereo (guadagno
  collegato: immagine stereo invariata). Frequenze: 44,1 / 48 / 88,2 / 96 / 176,4 / 192 kHz.
- CPU misurata (caso peggiore con **tutti** gli stadi accesi, lookahead 20 ms, stereo, un core del
  sistema di sviluppo): 6,2–7,2 % a 44,1/48 kHz, 11–13 % a 96 kHz, 19–23 % a 192 kHz
  (`Analysis/Reports/PERF_v0.3.1.md`). Room e TRUE PEAK costano circa 1,3 % ciascuno a 48 kHz e girano
  solo da accesi; l'analisi degli altri motori gira anche quando sono spenti, così attivarli è immediato.
- Nessuna allocazione di memoria, lock o accesso a disco nel thread audio (verificato da test,
  anche con tutti i motori 0.2 e il lookahead attivi).

## 14. Limiti noti
- Senza lookahead, i primi istanti di un transitorio più rapido dell'attacco possono superare il
  Peak Ceiling, e il guadagno di una sillaba debole arriva dopo l'inizio della sillaba.
- I pop con energia quasi tutta sopra 60 Hz vengono riconosciuti meno di frequente.
- Syllable segue i nuclei vocalici, non le parole: sillabe molto veloci e legate vengono
  raggruppate; sussurri e fricative non sono sillabe per il motore (non vengono alzati).
- Distance da solo non toglie il riverbero (serve Room, con LOOKAHEAD ≥ 20 ms); nelle stanze rumorose il margine sul rumore (voce almeno 12 dB
  sopra il rumore, rumore rialzato almeno 25 dB sotto la voce vicina) limita il recupero delle voci
  molto lontane; l'unico indizio di sforzo è il timbro: chi canta o parla piano **senza** scurire la voce
  viene trattato come lontano, un registro più scuro e più piano viene trattato come sforzo, e in banda
  telefonica o con le alte frequenze coperte dal rumore la protezione non vede lo sforzo (abbassa Max Gain
  e usa LEARN CLOSE); gli allontanamenti che costano meno di ~5 dB sono lasciati al leveler.
- Breath: un respiro fatto di rumore a banda stretta (un fischio) sembra intonato e resta com'è; con
  valori alti può toccare la coda di una fricativa debole a inizio parola lunga più di ~100 ms.
- Room riduce la coda ma non rende asciutta una voce lontana; la stima del tempo di riverbero si
  assesta in una decina di decadimenti (alcuni secondi di parlato con pause); non toglie il rumore
  della stanza; valori alti possono suonare artificiali.
- Il target di loudness è ad anello aperto: con molta limitazione al ceiling resta un po' sotto.
- Distance è tarato e misurato anche su voci vere (cantanti, canzoni, parlato letto: `M12_REPORT.md`), ma
  gli allontanamenti sono simulati e nel parlato lo è anche lo sforzo: mancano registrazioni reali a più
  distanze e parlato piano/forte dello stesso parlante.
- Le soglie degli altri rivelatori sono state tarate e misurate su materiale vocale sintetico etichettato
  (voce sintetica, stanza modellata al primo ordine): la taratura su registrazioni reali resta da fare
  (vedi `Analysis/Reports/M3_REPORT.md`, `M10_REPORT.md` e `M11_REPORT.md`).

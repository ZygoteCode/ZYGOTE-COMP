# M3 — Evidenza AVDA: confronto con baseline e ablazione

> Motore DSP 0.1.0, 20/12/2026, dopo le correzioni elencate in DEVELOPMENT_LOG (inviluppi a
> potenza media, congelamento geometrico, sicurezza riferita all'uscita, HPF sul peak engine,
> maschere a complemento). **Rieseguito con il motore 0.2.0** (pavimento di rumore a minimum
> statistics; motori sillabico e di distanza spenti nel modo Studio): tutti i valori di questo
> estratto sono invariati entro 0,01 dB (GR extra sui pop forti +1,15 invece di +1,14 dB), perché
> questi corpus iniziano con una pausa e ne contengono di frequenti. **Rieseguito con il motore
> 0.2.1** (indizio di pitch nel motore di distanza, spento in tutte queste configurazioni): tutte le
> metriche di `metrics.json` identiche a quelle della 0.2.0 (nessun valore diverso). **Rieseguito con il motore 0.3.0**
> (Breath, Room Reduction, consegna e normalizzazione per vocale, tutti spenti o inattivi in queste
> configurazioni): di nuovo identico, nessun valore diverso. **Anche con il motore 0.3.1** (distanza ritarata
> su voci vere, spenta in queste configurazioni): nessun valore diverso. Rigenerazione completa:
> `.venv\Scripts\python.exe Analysis\Python\run_m3_comparison.py` →
> `Analysis/Reports/generated/m3_comparison/report.md` + `metrics.json` (tutte le metriche, tutti i corpus).

## Metodo in breve
- **Corpus sintetico etichettato** (`Analysis/Python/zc/voice.py`), 30 s per corpus, fs 48 kHz:
  parlato M/F, canto M/F, e tre varianti di stress (sibilanti aspre +3 dB; pop forti +10…+18 dB
  come impulso di pressione con passa-alto di microfono; caso limite di pop sinusoidali 60–150 Hz).
  Le statistiche degli eventi seguono i valori pubblicati raccolti in RESEARCH §5.
- **Pari lavoro**: la soglia di ogni processore è calibrata perché la GR media sulle vocali valga
  6,0 dB (scarto ottenuto ≤ 0,05 dB). Impostazioni comuni: ratio 4, knee 6 dB, attack 8 ms,
  release 120 ms. AVDA = modo Studio, lift 0.
- **Baseline**: A/A′ picco, B RMS, C cresta adattivo, D doppio release, E doppio front-end con
  congelamento, B e E anche con HPF del sidechain a 80 Hz (confronto equo: è una funzione standard).
- **Metriche** (MEASUREMENT_PROTOCOL §5), ↓ = meglio: GR extra sugli eventi rispetto alle vocali
  vicine; duck dopo un pop; **pop residuo** (energia < 150 Hz del pop rispetto alla voce, uscita vs
  ingresso: negativo = colpo attenuato); quanto respiri e pause vengono alzati rispetto alle
  vocali; deviazione standard del livello vocale su finestre da 400 ms; ΔCVR.

## Risultati principali (estratto)

| Corpus | Metrica | B RMS | B + HPF | C cresta | D | E | E + HPF | **AVDA** |
|---|---|---|---|---|---|---|---|---|
| Sibilanti aspre | GR extra sulle sibilanti ↓ | +0,31 | +0,38 | +1,54 | +0,28 | +0,20 | +0,25 | **−1,59** |
| Pop forti (impulso) | GR extra sui pop ↓ | +4,06 | +0,24 | +4,35 | +3,89 | +5,36 | +0,81 | +1,14 |
| Pop forti (impulso) | duck dopo il pop ↓ | +2,18 | **−0,61** | +0,10 | +2,06 | +2,60 | +0,07 | −0,30 |
| Pop forti (impulso) | pop residuo ↓ | −2,12 | −0,17 | **−4,93** | −2,26 | −4,87 | −0,73 | −3,80 |
| Parlato M | pop residuo ↓ | +0,29 | +1,41 | +1,19 | +0,30 | −0,57 | −0,03 | **−1,92** |
| Parlato F | pop residuo ↓ | +1,90 | +4,05 | +0,96 | +1,46 | +1,25 | +2,10 | **+0,03** |
| Parlato M | rumore nelle pause alzato ↓ | 5,73 | 5,78 | 5,52 | 3,59 | **2,10** | 2,15 | 3,94 |
| Parlato M | respiri alzati ↓ | 5,52 | 5,56 | 5,02 | 2,59 | **1,68** | 1,71 | 3,52 |
| Parlato M | dev. std livello ↓ | 1,44 | **1,41** | 1,64 | 1,90 | 2,34 | 2,32 | 1,46 |
| Canto F | dev. std livello ↓ | **1,72** | **1,72** | 2,39 | 2,73 | 3,28 | 3,28 | 2,28 |
| Pop 60–150 Hz (caso limite) | GR extra sui pop ↓ | +2,96 | +2,05 | +2,51 | +2,83 | +4,04 | +2,68 | +2,09 |

**Ablazione** (AVDA completo → senza il motore indicato; differenza positiva = il motore aiuta):

| Motore tolto | Effetto misurato |
|---|---|
| Sibilance Protection | GR extra sulle sibilanti aspre da −1,59 a +0,05 dB: il motore vale **1,6 dB** |
| Plosive Management | pop residuo da −3,80 a −1,45 dB (pop forti) e da −1,92 a +0,72 (parlato M): **2,4–2,6 dB** |
| Phrase Memory | respiri/pause alzati da 3,5–3,9 a 5,6–5,8 dB: **≈2 dB** in meno di rumore e respiri sollevati, al costo di +0,2 dB di deviazione del livello |
| Articulation | ΔCVR più alto di 0,1–0,4 dB con il motore: consonanti meno attenuate rispetto alle vocali (effetto piccolo) |
| Peak Engine | riduce la deviazione del livello (−0,3 dB) ma aggiunge GR sui pop forti (+0,9 dB) |

## Conclusioni (valide per questo corpus sintetico)
1. **Sibilanti**: AVDA è l'unico processore che non attenua la voce sulle sibilanti aspre; il merito
   è del motore sibilanti (ablazione). ✔
2. **Pop**: su parlato normale AVDA attenua il colpo più di ogni baseline (residuo −1,92 dB M,
   +0,03 dB F, contro i migliori −0,57 dB di E e +0,96 dB di C). Sui pop forti la baseline **C**
   (tempi dal fattore di cresta) toglie *più* colpo (−4,93 contro −3,80 dB) comprimendo tutto il
   segnale durante il pop (+4,35 dB) senza duck successivo (+0,10 dB); AVDA lo fa con +1,14 dB di
   riduzione broadband e nessun duck (−0,30 dB). C però è la baseline peggiore sulle sibilanti aspre
   (+1,54 dB) e attenua le consonanti (ΔCVR −1,8 dB). Un semplice HPF del sidechain evita la GR ma
   lascia il pop intatto o relativamente più forte. ✔ con riserva (verificato con tutte le baseline)
3. **Pause e respiri**: AVDA sta fra i compressori veloci (A/B/C) e i livellatori lenti (D/E):
   ~1,8 dB meglio di A/B/C, ~1,8 dB peggio di E. È un compromesso con la costanza del livello
   (AVDA ≈ B, E peggiore di ~0,9 dB) e con le code di frase (AVDA le solleva di più). ⚠
   Nel canto la costanza di AVDA (2,28 dB) è a metà fra B (1,72) ed E (3,28).
4. **Caso limite di pop sinusoidali 60–150 Hz**: il rivelatore (banda sotto 60 Hz) ne trova solo il
   38 %; AVDA resta comunque allineato alla migliore baseline. ⚠ Limite dichiarato.

## Limiti di validità
- Corpus **sintetico**: utile per misure ripetibili con verità nota, non sostituisce voci reali
  (MEASUREMENT_PROTOCOL §7). Nessuna affermazione di superiorità percettiva è fatta qui: servono
  test d'ascolto (§8).
- Un solo set di impostazioni (pari lavoro a 6 dB, Studio). Altri modi e livelli di GR vanno misurati.
- Soglie dei rivelatori ancora [DA CALIBRARE] su materiale reale.

## Prossimi passi tecnici
- Rivelatore di sonorità (periodicità su banda decimata) per congelare il leveler su respiri/pause
  senza trattenere le code di frase sonore: è la via per superare il compromesso del punto 3.
- Rivelazione dei pop con energia sopra 60 Hz (seconda banda con criteri più severi), da validare
  contro i falsi positivi sulle voci gravi.
- Ripetere tutto sul corpus reale con licenza adeguata e con test d'ascolto ABX/MUSHRA-like.

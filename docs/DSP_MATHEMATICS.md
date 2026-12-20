# ZYGOTE COMP — Matematica DSP dell'architettura AVDA

> Stato: **v0.1 (Milestone 1)**. Ogni equazione qui descritta corrisponde a una classe in
> `Source/DSP/` e ad almeno un test in `Tests/`. Quando un valore numerico è una **scelta di
> progetto** (non un fatto stabilito) è marcato **[SCELTA]**; quando deve ancora essere
> calibrato con misure è marcato **[DA CALIBRARE]**. I riferimenti bibliografici sono in
> `docs/RESEARCH.md`.

---

## 0. Convenzioni e notazione

| Simbolo | Significato | Dominio |
|---|---|---|
| $f_s$ | frequenza di campionamento | 44 100 … 192 000 Hz |
| $n$ | indice di campione | $\mathbb{N}$ |
| $C$ | numero di canali | 1 (mono) o 2 (stereo) |
| $u_c[n]$ | ingresso dell'host, canale $c$ | float32, nominalmente $[-1,1]$, non limitato |
| $x_c[n]$ | ingresso dopo l'Input Gain | double |
| $\mathrm{GR}$ | riduzione di guadagno in dB, $\ge 0$ = attenuazione | $[0, B]$ |
| $\tau$ | costante di tempo in secondi | $(0, \infty)$ |

**Livelli.** Per una potenza (energia media) $e$: $L = 10\log_{10}\max(e, 10^{-12})$; per
un'ampiezza $a$: $L = 20\log_{10}\max(|a|, 10^{-6})$. Entrambi hanno pavimento $-120$ dB, così
nessun logaritmo diverge.

**Costanti di tempo.** Un filtro a un polo $y[n] = a\,y[n-1] + (1-a)\,v[n]$ con
$$a(\tau) = e^{-1/(\tau f_s)}$$
raggiunge il 63,2 % di un gradino dopo $\tau$ secondi; il tempo di salita 10–90 % vale
$\tau\ln 9 \approx 2{,}197\,\tau$. **Tutti i tempi esposti all'utente (attack, release) sono
costanti di tempo $\tau$** (convenzione 63,2 %). Il protocollo di misura verifica entrambe le
grandezze. Poiché $a$ è calcolato da $\tau$ e $f_s$, il comportamento temporale è identico a
ogni frequenza di campionamento (test `one-pole step response…` a 44,1/48/96/192 kHz).

**Precisione numerica.** Stati di filtri e inviluppi in `double`; i buffer audio restano
`float`. Motivo: con $\tau = 10$ s e $f_s = 192$ kHz, $1-a \approx 5{,}2\cdot10^{-7}$, valore
che in float32 (epsilon $1{,}19\cdot10^{-7}$) sarebbe quantizzato con errore relativo
dell'ordine del 10 %. Il costo di `double` scalare su x86-64 è uguale a `float`.

**Denormali.** Il callback audio abilita FTZ/DAZ (`ScopedFlushDenormals`), e gli ingressi dei
rivelatori passano per `sanitise()` (NaN/Inf → 0), così un singolo campione corrotto non può
avvelenare stati ricorsivi.

---

## 1. Primitivi

### 1.1 Smoother a un polo
$$y[n] = v[n] + a\,(y[n-1] - v[n]),\qquad 0 \le a < 1.$$
Guadagno in continua unitario; ogni passo è una combinazione convessa di $y[n-1]$ e $v[n]$,
quindi $\min(y[n-1], v[n]) \le y[n] \le \max(y[n-1], v[n])$: **stabilità BIBO** immediata.
Codice: `OnePole` (`DSP/Core/OnePole.h`).

### 1.2 Smoother attack/release a ramificazione
$$y[n] = v[n] + a[n]\,(y[n-1]-v[n]),\qquad a[n] = \begin{cases} a_A & v[n] > y[n-1]\\ a_R[n] & \text{altrimenti}\end{cases}$$
Per la GR "attack" è la direzione di GR crescente. $a_R[n]$ può variare campione per campione
(release dipendente dal programma, §4.2, §4.1): resta una combinazione convessa, quindi
stabile per qualunque sequenza $a_R[n] \in [0,1)$. Codice: `AttackRelease`.

### 1.3 Rivelatore di energia (media quadratica)
$$e[n] = e[n-1] + (1-a)\,(v^2[n] - e[n-1]).$$
La risposta all'impulso $h(t) = \tau^{-1}e^{-t/\tau}$ riduce la varianza di una stima su rumore
stazionario quanto una finestra rettangolare di durata $T_{eq} = 2\tau$ (perché
$\int h^2 / (\int h)^2 = 1/(2\tau)$). Serve per confrontare i rivelatori AVDA con le finestre
rettangolari di ITU-R BS.1770 (400 ms momentary, 3 s short-term).

### 1.4 Filtro a variabili di stato trapezoidale (TPT SVF)
Discretizzazione trapezoidale con pre-warping (Simper 2013; Zavalishin, *The Art of VA Filter
Design*):
$$g = \tan\frac{\pi f_c}{f_s},\quad k = \frac1Q,\quad a_1 = \frac{1}{1+g(g+k)},\quad a_2 = g a_1,\quad a_3 = g a_2$$
$$\begin{aligned}
v_3 &= v_0 - s_2, & v_1 &= a_1 s_1 + a_2 v_3, & v_2 &= s_2 + a_2 s_1 + a_3 v_3,\\
s_1 &\leftarrow 2v_1 - s_1, & s_2 &\leftarrow 2v_2 - s_2,\\
\mathrm{lp} &= v_2, & \mathrm{bp} &= v_1, & \mathrm{hp} &= v_0 - k v_1 - v_2.
\end{aligned}$$

**Identità complementare** (esatta in aritmetica reale, verificata a $10^{-12}$ nei test):
$$\mathrm{lp} + k\,\mathrm{bp} + \mathrm{hp} = v_0 .$$
AVDA la usa per costruire tagli dinamici di banda $y = x - c\cdot\mathrm{banda}(x)$ che sono
**bit-identici a $x$ quando $c=0$**: un processore di banda inattivo non colora il segnale.

Funzioni di trasferimento analogiche ($s$ normalizzato a $\omega_c$):
$H_{lp} = 1/(s^2+ks+1)$, $H_{bp,norm} = ks/(s^2+ks+1)$ (guadagno 1 al centro), $H_{hp} = s^2/(s^2+ks+1)$.
Stabile per ogni $g>0$, $k>0$; la struttura TPT conserva la topologia, quindi è robusta alla
modulazione dei coefficienti (test con salti casuali di frequenza ogni 16 campioni).
$f_c$ è limitata a $0{,}49 f_s$. Codice: `Svf` (`DSP/Spectral/Svf.h`).

### 1.5 Mappa di confidenza (smoothstep)
$$S(x;\,\ell,h) = t^2(3-2t),\qquad t = \mathrm{clamp}\!\left(\frac{x-\ell}{h-\ell},0,1\right).$$
Monotona, limitata in $[0,1]$, $C^1$. **Tutte le confidenze dei rivelatori AVDA sono prodotti di
smoothstep su feature espresse in dB**, quindi ogni decisione è leggibile come "la feature $X$ è
tra $\ell$ e $h$ dB". Niente soglie rigide, niente salti.

---

## 2. Curve statiche

### 2.1 Compressione verso il basso con ginocchio morbido
(Giannoulis, Massberg & Reiss, JAES 2012). Con soglia $T$, rapporto $R\ge1$, larghezza del
ginocchio $W\ge0$ (dB):
$$\mathrm{GR}(L) = \begin{cases}
0 & 2(L-T) < -W\\[2pt]
\left(1-\frac1R\right)\dfrac{(L-T+W/2)^2}{2W} & |2(L-T)| \le W\\[6pt]
\left(1-\frac1R\right)(L-T) & 2(L-T) > W
\end{cases}$$
Continua, derivata continua (pendenza da 0 a $1-1/R$ attraverso il ginocchio), monotona non
decrescente. $W\to0$ dà il ginocchio duro. Codice: `softKneeGainReduction`.

### 2.2 Budget morbido
Per limitare la GR totale senza introdurre la curvatura che $\tanh$ darebbe anche a valori
piccoli:
$$\Phi_B(z) = \begin{cases} z & z \le B - K/2\\ z - \dfrac{(z-B+K/2)^2}{2K} & |z-B| < K/2\\ B & z \ge B+K/2\end{cases}$$
Identità sotto il ginocchio, $C^1$, monotona, **limitata esattamente da $B$**. Codice: `softBudget`.

---

## 3. Catena di analisi (sidechain)

### 3.1 Scomposizione in bande (per canale)
Cinque TPT SVF sul segnale $x_c$:

| Banda | Filtro | Default | Uso |
|---|---|---|---|
| $x_{vlf}$ | LP, $Q=0{,}707$, 60 Hz | fisso [SCELTA] | **rivelazione** plosive (sotto il pitch) |
| $x_{lo}$ | LP, $Q=0{,}707$, $f_p$ | 150 Hz [DA CALIBRARE], range 60–300 Hz | **taglio** dinamico plosive |
| $x_b$ | BP normalizzato, $Q=0{,}5$, 600 Hz | fisso [SCELTA] | "corpo" sonoro / voicing (≈250–1400 Hz) |
| $x_s$ | BP normalizzato, $Q_s=0{,}8$, $f^{sib}$ | 6 kHz [DA CALIBRARE], range 3–12 kHz | rivelazione e taglio sibilanti |
| $x_{hi}$ | HP, $Q=0{,}707$, 3 kHz | fisso [SCELTA] | energia articolatoria |

Le bande si sovrappongono di proposito: non formano una partizione, ognuna è un sensore.

Motivazioni dalla ricerca (RESEARCH §5): l'unico rivelatore di pop a singolo canale pubblicato
(Shiota 2015) usa energia sotto 40 Hz, scelta apposta sotto il pitch; iZotope documenta la
rivelazione a 20–80 Hz e l'occupazione delle plosive fino a 300 Hz (talvolta 500 Hz). Per questo
la banda di **rivelazione** (60 Hz) è separata dalla banda di **taglio** ($f_p$). La /s/ adulta ha
i primi picchi a 3,5–5 kHz con energia prevalente sopra 4 kHz e valori più alti di 1,3–1,7 kHz
nelle voci femminili adolescenti (Koenig et al. 2013): da qui il default 6 kHz con banda larga
($Q_s = 0{,}8$, circa 3,4–10,5 kHz a −3 dB) e il controllo di frequenza esposto.

### 3.2 Potenze collegate fra canali
Il guadagno è unico per tutti i canali (immagine stereo invariata), quindi le feature sono
medie di potenza:
$$P_\beta[n] = \frac1C\sum_{c=1}^{C} x_{\beta,c}^2[n],\qquad \beta\in\{x, lo, b, s, hi\}.$$

### 3.3 Inviluppi
Rivelatori di energia **a potenza media** (one-pole simmetrico, §1.3, applicato a $P_\beta$),
livelli $L = 10\log_{10}E$:

| Inviluppo | $\tau$ |
|---|---|
| $E_{vlf,f}$, $E_{b,f}$, $E_{s,f}$, $E_{hi,f}$ (veloci) | 5 ms, **identica per tutte le bande** |
| $E_{hi,s}$ | 80 ms |
| $E_{vlf,s}$ | 300 ms |
| $E_{st}$ (breve termine, attività) | 30 ms |

**Perché potenza media e costante comune** (risultato di calibrazione, DEVELOPMENT_LOG
20/12/2026): la prima versione usava inviluppi "peak-riding" (attack 0,5 ms, release 15 ms). Un
inviluppo del genere si assesta vicino ai picchi della potenza istantanea, quindi il suo livello
supera la potenza media di una quantità che dipende dalla **forma d'onda** della banda (fattore di
cresta). Nei rapporti fra bande ($\rho_p$, $\rho_s$, $D_{hb}$) questi scarti non si cancellano: su
un pop sinusoidale sovrapposto a una vocale armonica $\rho_p$ risultava ~7 dB più basso del
valore analitico (6 dB misurati contro ~13 dB attesi), con oscillazioni al periodo della F0. Con
stimatori di potenza media alla stessa costante di tempo i rapporti misurano davvero il bilancio
energetico fra bande (10–12 dB misurati).

Tutti **[SCELTA, DA CALIBRARE]**: i valori veloci seguono la durata tipica degli eventi
consonantici (decine di ms, vedi RESEARCH §5); quelli lenti rappresentano il "contesto" contro cui
si misura la novità. $E_{st}$ usa la costante di 30 ms dell'inviluppo di attività di ITU-T P.56.

### 3.4 Sidechain composito
Le protezioni AVDA non moltiplicano riduzioni di guadagno: **modificano ciò che i rivelatori
vedono**. Le componenti da rimuovere sono costruite come **complemento della banda opposta**:
$$d_{lo} = x - \mathrm{HP}_{f_p}(x) = \mathrm{lp} + k\,\mathrm{bp},\qquad d_{hi} = x - \mathrm{LP}_{3k}(x) = \mathrm{hp} + k\,\mathrm{bp}$$
così che $x - m\,d_{lo} = (1-m)\,x + m\,\mathrm{HP}(x)$ e, per la disuguaglianza triangolare con
$|H_{HP}| \le 1$ (Butterworth), **il guadagno non supera mai 1 a nessuna frequenza**.

> Correzione da misura (DEVELOPMENT_LOG 20/12/2026): la prima versione sottraeva una frazione
> dell'uscita passa-basso, $x - m\,\mathrm{LP}(x)$. Sopra il taglio l'uscita LP è sfasata fino a
> −180°, quindi la sottrazione **amplifica**: $H = 1 - m/(s^2+ks+1)$ vale $1 + j/k$ al taglio con
> $m = 1$ (+1,8 dB). Sui pop forti la maschera finiva per *aumentare* la GR (picco 1,83 dB contro
> 1,05 senza maschera). Test: `Complement-based band removal never boosts`.

Per canale:
$$s^{lev}_c = x_c - m_p\,d_{lo,c} - m_h^{lev}\,d_{hi,c},\qquad s^{pk}_c = \mathrm{HP}_{f_{hpf}}\!\big(x_c - m_p\,d_{lo,c} - m_s\,d_{hi,c}\big)$$
con maschere $m \in [0,1]$:
$$m_p = P_p\,\hat c_p,\qquad m_s = P_s\,\hat c_s,\qquad m_h^{lev} = \min\!\big(1,\ \max(m_s,\ \kappa_a P_a\,\hat c_a)\big),$$
dove $P_p, P_s, P_a \in [0,1]$ sono i controlli Plosive, Sibilance, Articulation e $\hat c$ le
confidenze lisciate dei rivelatori (§4.3–4.5), $\kappa_a = 0{,}8$ [SCELTA].

Proprietà: (i) se tutte le confidenze sono 0, $s_c = x_c$ esattamente; (ii) il sidechain è una
combinazione lineare a pesi lentamente variabili di versioni filtrate di $x$ — nessuna
nonlinearità nascosta; (iii) il sidechain non è udibile, quindi la modulazione delle maschere non
produce artefatti.

Il sidechain del leveler passa infine per un passa-alto TPT a $f_{hpf}$ (default 80 Hz, range
20–300 Hz): $\tilde s^{lev}_c = \mathrm{HP}_{f_{hpf}}(s^{lev}_c)$. Applicarlo **dopo** la
composizione mantiene esatta l'algebra delle maschere.

---

## 4. I motori AVDA

### 4.1 A — Peak Control Engine (percorso veloce)
Livello di picco nel **dominio post-leveler** (per non contare due volte la stessa
attenuazione, §4.7):
$$L_{pk}[n] = 20\log_{10}\max_c |s^{pk}_c[n]| - \mathrm{GR}_{lev}[n].$$
Soglia di picco relativa alla soglia principale, alzata durante le consonanti:
$$T_{pk}[n] = T + H + A\,P_a\,\hat c_a[n],$$
$H$ = Peak Ceiling (default +14 dB [DA CALIBRARE]: fattore di cresta vocale tipico più margine),
$A$ = tolleranza articolatoria (4 dB [SCELTA]).
$$\mathrm{GR}^*_{pk} = \mathrm{GR}(L_{pk};\,T_{pk}, R_{pk}, W_{pk}),\qquad R_{pk} = 10,\ W_{pk} = 4\text{ dB [SCELTA, per modo]}.$$
Smoothing con il rivelatore **smooth decoupled** di Giannoulis et al. (2012), raccomandato come
quello con meno artefatti e senza discontinuità di pendenza:
$$y_1[n] = \max\big(\mathrm{GR}^*[n],\ a_R y_1[n-1] + (1-a_R)\mathrm{GR}^*[n]\big),\qquad y[n] = a_A y[n-1] + (1-a_A) y_1[n],$$
(il rilascio misurato vale circa $\tau_A + \tau_R$, irrilevante con $\tau_{pA} = 0{,}1$ ms) e
**release adattivo alla densità**:
$$\tau_{pR}[n] = \tau_{pR,0}\,(1 + \beta_d\,d[n]),\qquad d \in [0,1]$$
dove $d$ è la densità di eventi transitori recenti (§4.6). Picchi isolati → release breve (nessun
"buco"); picchi densi → release più lungo (niente fluttuazione di guadagno a frequenza sillabica,
meno distorsione da modulazione). $\tau_{pR,0} = 40$ ms, $\beta_d = 2$ [SCELTA].

**Limitatore di sicurezza.** Le maschere tolgono plosive e sibilanti dal rivelatore di picco;
per garantire comunque un limite, un secondo rivelatore guarda il segnale **completo**:
$$L_{sf} = 20\log_{10}\max_c|x_c| - \mathrm{GR}_{lev},\quad \mathrm{GR}^*_{sf} = \mathrm{GR}(L_{sf};\ T+H+S,\ \infty,\ 2\text{ dB}),\quad S = 6\text{ dB}.$$
$$\mathrm{GR}_{pk} = \max\big(\mathrm{smooth}(\mathrm{GR}^*_{pk}),\ \mathrm{smooth}(\mathrm{GR}^*_{sf})\big).$$
Senza lookahead il picco iniziale di un transitorio più rapido dell'attack supera la soglia
(overshoot): è misurato dal protocollo (MEASUREMENT_PROTOCOL §4.4), non nascosto.

### 4.2 B — Vocal Leveling Engine (percorso lento)
Rivelatore RMS sul sidechain composito filtrato:
$$e_{lev}[n] = e_{lev}[n-1] + (1-a_{lev})\Big(\tfrac1C\sum_c (\tilde s^{lev}_c)^2 - e_{lev}[n-1]\Big),\qquad L_{lev} = 10\log_{10} e_{lev}$$
con $\tau_{lev}$ dipendente dal modo (25 ms in STUDIO, 60 ms in SINGING: vedi §6). Il valore di
25 ms è coerente con la scala sillabica del modello di loudness tempo-variante di Moore–Glasberg
(ISO 532-3; dai coefficienti pubblicati ≈22 ms attack / 50 ms release), mentre la scala di frase
dello stesso modello (≈100 ms / 2 s) motiva $\tau_{ph} = 2$ s in §4.6.
GR statica: $\mathrm{GR}^*_{lev} = \mathrm{GR}(L_{lev};\,T, R, W)$. Lo stadio veloce usa lo
smoothing **smooth branching** perché qui le costanti di tempo sono quelle impostate dall'utente
e devono essere esatte (Giannoulis et al. 2012). Default attack 8 ms, release 120 ms: dentro gli
intervalli orientati all'intelligibilità (attack 2–5 ms … release 60–150 ms) riportati da Souza
(2002), con attack leggermente più lento per ridurre l'overshoot scambiabile per un burst
consonantico.

**Release dipendente dalla storia della GR (modello a due stati).**
$$\begin{aligned}
g_f[n] &= \mathrm{AR}\big(\mathrm{GR}^*_{lev}[n];\ \tau_A,\ \tau_{R}\big) && \text{stato veloce}\\
g_m[n] &= g_m[n-1] + (1-a_M)\,\big(g_f[n] - g_m[n-1]\big) && \text{memoria, } \tau_M\\
\mathrm{GR}^{raw}_{lev}[n] &= \max\big(g_f[n],\ \kappa_M\, g_m[n]\big)
\end{aligned}$$
Interpretazione: $g_m$ si "carica" solo se la compressione dura. Dopo un evento breve di durata
$\delta \ll \tau_M$, $g_m \approx g\,\delta/\tau_M$ è piccolo e il rilascio segue $\tau_R$ (veloce).
Dopo una compressione prolungata $g_m \approx g_f$: quando l'ingresso cala, $g_f$ rilascia in fretta
fino a $\kappa_M g_m$, poi il rilascio prosegue con $\tau_M$ (lento). È un rilascio a due stadi
che emerge da un sistema lineare stabile più un massimo — lo stesso *comportamento* documentato
per l'LA-2A (rilascio rapido parziale seguito da rilascio lento dipendente dalla storia), ottenuto
senza modellare la fotocella. $\kappa_M \in [0,1]$ è il controllo Phrase Memory; $\tau_M = 1{,}2$ s
[SCELTA, DA CALIBRARE].

**Congelamento nelle pause (gated leveling).** Se il rivelatore di attività (§4.6) dichiara pausa
($A[n]=0$), il rilascio di $g_f$ e $g_m$ è sospeso (la GR può solo crescere) e una deriva lenta
$\tau_{drift} = 5$ s riporta la GR verso zero:
$$A[n]=0:\quad g \leftarrow g\,e^{-1/(\tau_{drift} f_s)}\ \text{se}\ \mathrm{GR}^*_{lev} \le g .$$
Effetto: il rumore di fondo e i respiri nelle pause non vengono "pompati" su dal rilascio.
L'intensità del congelamento è legata anch'essa al controllo Phrase Memory.

**Sollievo articolatorio.** Una consonante che segue una vocale forte eredita la GR della vocale
e viene attenuata. Durante le consonanti rilevate:
$$\mathrm{GR}_{lev} = \mathrm{GR}^{raw}_{lev} - \alpha_r\,P_a\,\hat c_a\,\min\!\big(\mathrm{GR}^{raw}_{lev},\ R_{max}\big),$$
con $\alpha_r = 0{,}5$, $R_{max} = 3$ dB [SCELTA]. Il sollievo non supera mai la GR esistente: non
può amplificare oltre l'unità.

**Lift verso l'alto (opzionale).** Per frasi deboli, guadagno positivo limitato e protetto dal
rumore:
$$U^*[n] = \mathrm{clamp}\Big(\alpha_U (T - L_{ph}[n]),\ 0,\ \min\big(U_{max},\ L_{ph}[n]-L_{fl}[n]-\theta_{snr}\big)\Big)$$
applicato solo se $A[n]=1$, lisciato con $\tau_U = 0{,}8$ s e congelato nelle pause. $L_{ph}$ è il
livello di frase, $L_{fl}$ il pavimento di rumore (§4.6), $\theta_{snr} = 25$ dB, $\alpha_U = 0{,}5$
[SCELTA]. Con $U_{max} = 0$ (default nella maggior parte dei modi) il lift è spento.

### 4.3 C — Articulation Preservation Engine
Feature (dB):
$$\Delta_{hi} = L_{hi,f} - L_{hi,s}\ \ (\text{novità HF}),\qquad D_{hb} = L_{hi,f} - L_{b,f}\ \ (\text{dominanza HF sul corpo}).$$
Confidenza grezza:
$$c_a = S(\Delta_{hi};\,3, 9)\cdot S(D_{hb};\,-12, -3)\cdot S(L_{hi,f} - L_{fl};\,6, 12)\cdot \gamma_{dur}\cdot\gamma_{rate}$$
- il primo fattore richiede un aumento rapido di energia HF;
- il secondo esclude le vocali (dove il corpo domina) — **un evento HF non è automaticamente una
  consonante**: una vocale "squillante" ha energia nella zona 2–4 kHz ma molta più energia nella
  banda del corpo;
- il terzo esclude eventi a livello di rumore;
- $\gamma_{dur}$: se l'attività HF dura oltre $T_{max} = 80$ ms la confidenza decade con
  $\tau = 40$ ms (un'energia HF sostenuta non è un transitorio articolatorio: hi-hat, rumore);
- $\gamma_{rate}$: se la frequenza degli onset supera 14/s la confidenza scala a zero entro 22/s
  (salvaguardia contro bleed e rumore impulsivo; la frequenza sillabica misurata va da 4,3 a 9,1
  sillabe/s fra parlanti, media 6,63/s, RESEARCH §5).
- il vibrato modula l'intensità a 5–10 Hz del 23–38 %: su una vocale tenuta questa modulazione
  sta nella banda del corpo, quindi il fattore $S(D_{hb})$ impedisce che il vibrato venga scambiato
  per onset consonantici.

Tutte le soglie **[DA CALIBRARE]** sul corpus sintetico etichettato e sul corpus reale.
Confidenza lisciata: $\hat c_a = \mathrm{AR}(c_a;\ 0{,}5\text{ ms},\ 30\text{ ms})$.
Uscite: offset di soglia per il Peak Engine (§4.1), maschera HF del leveler (§3.4), sollievo (§4.2).

### 4.4 D — Sibilance Protection Engine
Classificazione per **dominanza spettrale** (indipendente dal livello):
$$\rho_s = L_{s,f} - L_{b,f},\qquad c_s = S(\rho_s;\ -10, 0)\cdot S(L_{s,f}-L_{fl};\ 6, 12),\qquad \hat c_s = \mathrm{AR}(c_s;\ 0{,}5\text{ ms}, 20\text{ ms}).$$
Uso 1 — **protezione** (default): maschera $m_s$ (§3.4): la sibilante non pilota la GR broadband.

Uso 2 — **de-essing opzionale a banda divisa**, solo per sibilanza *eccessiva*: l'eccesso è
misurato rispetto al livello tipico delle vocali della frase $L_{ph,b}$ (§4.6), non rispetto a una
soglia assoluta, così la sibilanza naturale di quella voce resta intatta:
$$E_s = \max\big(0,\ L_{s,f} - (L_{ph,b} + \theta_d)\big),\qquad \mathrm{GR}^*_s = \min\big(D_{max},\ (1-1/R_s)\,E_s\big)\cdot \hat c_s$$
$\theta_d = 0$ dB, $R_s = 3$ [DA CALIBRARE]; $D_{max}$ = controllo De-Ess (default piccolo).
$\mathrm{GR}_s = \mathrm{AR}(\mathrm{GR}^*_s;\ 0{,}3\text{ ms}, 25\text{ ms})$.
Applicazione audio (campana dinamica alla frequenza $f^{sib}_s$, larghezza $Q_s$):
$$y_c = x_c - \big(1 - 10^{-\mathrm{GR}_s/20}\big)\,x_{s,c}\ \Rightarrow\ H(s) = \frac{s^2 + g_s k s + 1}{s^2 + k s + 1},\ \ g_s = 10^{-\mathrm{GR}_s/20}$$
cioè un EQ a campana con guadagno $g_s$ al centro e unitario lontano. Con $\mathrm{GR}_s = 0$ il
percorso è bit-identico all'ingresso.

### 4.5 E — Plosive Management Engine
$$\rho_p = L_{vlf,f} - L_{b,f}\ \ (\text{dominanza VLF}),\qquad \Delta_p = L_{vlf,f} - L_{vlf,s}\ \ (\text{eccesso VLF improvviso})$$
$$c_p = S(\rho_p;\ 0, 10)\cdot S(\Delta_p;\ 6, 15)\cdot S(L_{vlf,f}-L_{fl};\ 10, 20)\cdot\gamma^{p}_{dur}$$
$\gamma^p_{dur}$ fa decadere la confidenza se la dominanza VLF dura oltre 120 ms: i pop durano
20–100 ms (Shiota 2015), mentre un'energia LF sostenuta è contenuto legittimo, effetto
prossimità o rumble, non un colpo d'aria.
Distinzione dal contenuto LF legittimo: la fondamentale e l'effetto prossimità sono
**accompagnati** da armoniche e formanti nella banda del corpo ($\rho_p$ piccolo) e **non sono
improvvisi** rispetto al contesto LF della frase ($\Delta_p$ piccolo). Le soglie sono relative,
non assolute, perché l'effetto prossimità può aggiungere oltre 20 dB a 100 Hz a 5 cm (RESEARCH §5):
una soglia assoluta scatterebbe su ogni voce grave ripresa da vicino. Soglie **[DA CALIBRARE]**.
$\hat c_p = \mathrm{AR}(c_p;\ 0{,}3\text{ ms}, 40\text{ ms})$.

Uso 1 — maschera $m_p$ (§3.4) per entrambi i rivelatori broadband.
Uso 2 — taglio LF dinamico, **solo durante l'evento** (nessun passa-alto permanente):
$$\mathrm{GR}^*_{lo} = \min\big(D_p,\ \max(0,\ \Delta_p - 6)\big)\cdot\hat c_p,\qquad y_c = x_c - c\,d_{lo,c} = (1-c)\,x_c + c\,\mathrm{HP}_{f_p}(x_c),\quad c = 1-10^{-\mathrm{GR}_{lo}/20}$$
cioè un crossfade fra il segnale e la sua versione passa-alto: uno shelf basso con guadagno in
continua $10^{-\mathrm{GR}_{lo}/20}$, unitario in alto e **senza risonanza** (mai sopra 0 dB).
$D_p$ = controllo Plosive Cut. Anche il rivelatore del Peak Engine passa per l'HPF del sidechain:
l'energia sotto $f_{hpf}$ è compito della gestione plosive, non del controllo dei picchi.

### 4.6 F — Phrase Memory Engine
Stato multi-scala, tutto deterministico:

1. **Pavimento di rumore** (minimum statistics, da v0.2): minimo del livello a breve termine
   $L_{st}$ (30 ms) sugli ultimi 8 s, conservato come 32 minimi di sotto-finestre da 250 ms
   (costo O(1) per campione):
   $L_{fl}[n] = \min_{j=0..31} m_j$, con $m_j$ il minimo della $j$-esima sotto-finestra; una volta
   stabilito il livello di frase $L_{fl} \le L_{ph} - 20$ dB; limitato a $[-110, -20]$ dBFS; nessun
   aggiornamento nei primi 90 ms (l'inviluppo a 30 ms si sta ancora caricando). Segue un rumore che
   cresce entro 8 s, dimentica un singolo buco profondo dopo 8 s e, nel parlato denso senza pause,
   conserva il gap più profondo degli ultimi 8 s invece di risalire verso il parlato (Martin 2001,
   principio della minimum statistics).
   *v0.1* usava $L_{fl}[n] = \min(L_{st}[n], L_{fl}[n-1] + r_{up}/f_s)$ con $r_{up}$ = 20 dB/s nel
   primo secondo e 2 dB/s dopo, partendo dall'inviluppo scarico (≈ −110 dB): per molti secondi il
   pavimento stava molto sotto il rumore reale e ogni guardia SNR costruita su di esso era troppo
   permissiva (trovato misurando la guardia di rumore della compensazione di distanza, v0.2).
2. **Attività vocale con isteresi**: attiva se $L_{st} > L_{fl} + 12$ dB e $L_{st} > -70$ dBFS;
   torna inattiva quando $L_{st} < L_{fl} + 8$ dB per più di 200 ms (hangover di ITU-T P.56).
   [SCELTA, DA CALIBRARE]
3. **Livello di frase** con integrazione *gated* (solo durante attività, altrimenti mantenuto):
   $e_{ph} \leftarrow e_{ph} + A[n](1-a_{ph})(\overline{(s^{lev})^2} - e_{ph})$, $\tau_{ph} = 2$ s,
   con avvio a media cumulativa ($\tau = \min(2, 0{,}05 + t_{attivo})$ s) così la stima è utile già
   dopo pochi decimi di secondo; $L_{ph} = 10\log_{10}e_{ph}$; analogamente $L_{ph,b}$ sulla banda
   del corpo. Considerato "stabilito" dopo 0,5 s di attività.
4. **Stato di basso livello (respiri)**: $\lambda = S(L_{ph} - L_{st};\ 14, 20)$. I respiri stanno
   16–29 dB sotto il parlato circostante, l'aspirazione delle occlusive solo 7–13 dB (Trouvain
   2020, Werner 2023; RESEARCH §5): la soglia separa i due casi. Il congelamento del leveler usa
   $\max(1-A,\ \lambda)$, così un respiro viene trattato come una pausa (niente rilascio che lo alzi),
   mentre le code di frase (in genere entro 6–15 dB) vengono rilasciate normalmente e restano
   intelligibili.
5. **Densità di transitori**: contatore che decade ($\tau = 1$ s) incrementato a ogni onset
   articolatorio o evento di picco → frequenza $r_o$ in eventi/s; $d = \mathrm{clamp}(r_o / 8, 0, 1)$.
6. **Memoria di GR** $g_m$ (§4.2).

Il congelamento effettivo vale $f = F_{modo}\cdot P_{mem}\cdot\max(1-A,\lambda)$, con $F_{modo}$
dalla tabella dei modi (§6) e $P_{mem}$ il controllo Phrase Memory.

Il Phrase Memory **non fa riconoscimento semantico**: stima solo energia, attività e storia della
GR.

### 4.7 G — Perceptual Gain Coordination Engine
Composizione broadband:
$$\mathrm{GR}_{bb} = \Phi_B\big(\mathrm{GR}_{lev} + \mathrm{GR}_{pk}\big),\qquad G_{bb} = a\,\big(U - \mathrm{GR}_{bb}\big) + M\quad[\text{dB}]$$
Perché la **somma** è corretta qui e non è una "moltiplicazione arbitraria di riduzioni
indipendenti": $\mathrm{GR}_{pk}$ è calcolata sul livello già ridotto da $\mathrm{GR}_{lev}$ (§4.1),
quindi la somma in dB equivale esattamente a due compressori feed-forward in **serie** (leveler poi
picco) che condividono il rivelatore — senza latenza aggiuntiva e senza doppio conteggio.
Le protezioni non entrano come moltiplicatori di GR: agiscono **a monte** (maschere del sidechain,
offset di soglia) e **a valle in modo limitato** (sollievo $\le$ GR esistente). Il budget
$\Phi_B$ ($B = 30$ dB, $K = 6$ dB) rende la GR totale limitata qualunque cosa chiedano i motori.

$a \in [0,1]$ è il controllo **Amount**: scala in dB tutte le azioni dinamiche (GR broadband, lift,
de-ess, taglio plosive). Scalare la GR in dB equivale a una pendenza effettiva
$1 - a(1-1/R)$ sopra soglia; $a = 0$ rende il processore trasparente.

Uscita del percorso dinamico:
$$y_c = 10^{G_{bb}/20}\Big(x_c - (1-g_s)\,x_{s,c} - (1-g_{lo})\,x_{lo,c}\Big),\qquad g_s = 10^{-a\mathrm{GR}_s/20},\ g_{lo} = 10^{-a\mathrm{GR}_{lo}/20}.$$

**Proprietà di stabilità** (documentate e testate):
1. Nessun anello di retroazione dall'uscita ai rivelatori (architettura feed-forward).
2. Ogni ricorsione è un filtro a un polo con $|a|<1$ o una combinazione convessa (§1.1–1.2), oppure
   un TPT SVF con $g,k>0$.
3. Le mappe statiche (§2) sono limitate e $C^1$; $0 \le \mathrm{GR}_{bb} \le B$, $0 \le U \le U_{max}$,
   $0\le \mathrm{GR}_s \le D_{max}$, $0 \le \mathrm{GR}_{lo} \le D_p$ ⇒ il guadagno totale è limitato
   in $[-(B + D_{max} + D_p),\ U_{max} + M]$ dB.
4. I parametri continui sono lisciati (one-pole, 30–50 ms, a frequenza di controllo) prima di
   entrare nelle curve, quindi un salto di soglia non produce un salto di GR.

**Make-up.** Manuale (Output Gain) oppure *Auto Gain*: media gated, molto lenta ($\tau = 10$ s), del
guadagno applicato durante l'attività, con segno opposto, limitata a $[0, 24]$ dB. Compensa il
livello medio (utile per confronti A/B a pari loudness) senza annullare il livellamento di frase.

---

## 5. Uscita, mix e bypass
$$w_c = \mathrm{mix}\cdot \mathrm{char}(y_c) + (1-\mathrm{mix})\,x_c,\qquad \mathrm{out}_c = g_{out}\,w_c .$$
Il dry è preso dopo l'Input Gain; con latenza zero dry e wet sono allineati campione per campione.
Con il lookahead (§13) dry, wet e bypass leggono tutti le copie ritardate degli stessi segnali,
quindi restano allineati fra loro e con la latenza dichiarata all'host.
Bypass dell'host: crossfade lineare di 20 ms tra $\mathrm{out}_c$ e $u_c$ (segnali correlati ⇒ il
crossfade lineare non produce buchi di livello). `char` è lo stadio di colorazione opzionale (§7),
identità quando disattivato.

---

## 6. Modi operativi come strategie DSP
I modi cambiano **costanti interne e regole di composizione**, non i valori dei parametri
dell'utente (che restano onorati). Tabella iniziale [SCELTA, DA CALIBRARE]:

| Strategia | NATURAL | STUDIO | INTIMATE | BROADCAST | SINGING | POWER VOCAL | TRANSPARENT |
|---|---|---|---|---|---|---|---|
| $\tau_{lev}$ rivelatore RMS | 40 ms | 25 ms | 30 ms | 20 ms | 60 ms | 10 ms | 25 ms |
| memoria $\tau_M$ | 1,8 s | 1,2 s | 1,5 s | 1,0 s | 1,5 s | 0,6 s | disattivata |
| congelamento $F_{modo}$ | 0,8 | 0,8 | 1,0 | 1,0 | 0,8 | 0 | 0 |
| sollievo articolatorio $\alpha_r$ / $R_{max}$ | 0,7 / 3 | 0,5 / 3 | 0,5 / 3 | 0,3 / 2 | 0,6 / 3 | 0,4 / 3 | 0 |
| Peak $R_{pk}$ / $W_{pk}$ / attack | 6 / 6 / 0,2 ms | 10 / 4 / 0,1 ms | 8 / 4 / 0,1 ms | 20 / 2 / 0,05 ms | 6 / 6 / 0,2 ms | 12 / 3 / 0,1 ms | 10 / 4 / 0,1 ms |
| release base picco / $\beta_d$ | 60 ms / 3 | 40 ms / 2 | 50 ms / 2 | 30 ms / 1 | 60 ms / 3 | 40 ms / 1 | 40 ms / 0 |
| tolleranza articolatoria $A$ / $\kappa_a$ | 5 / 0,9 | 4 / 0,8 | 4 / 0,8 | 2 / 0,6 | 5 / 0,8 | 3 / 0,7 | 4 / 0,8 |
| margine di sicurezza $S$ | 6 | 6 | 6 | 3 | 6 | 4 | 6 |
| $\alpha_U$ del lift | 0,5 | 0,5 | 0,6 | 0,7 | 0,4 | 0,5 | 0,5 |

Il lift è onorato in ogni modo se l'utente lo imposta; ogni modo ha inoltre **valori suggeriti**
per i parametri dell'utente (`modeDefaults`: per esempio lift 4 dB in INTIMATE, 6 dB in
BROADCAST, protezioni a zero in TRANSPARENT) che l'interfaccia applica quando l'utente sceglie il
modo; l'automazione del solo parametro Mode cambia la strategia senza toccare gli altri parametri.
Le transizioni fra strategie sono lisciate (30 ms) come i parametri.

Motivazioni sintetiche: SINGING usa un rivelatore lento perché una finestra RMS più breve del
periodo del vibrato (≈150–200 ms a 5–7 Hz) insegue la modulazione d'ampiezza del vibrato e la
trasforma in "warble" di guadagno; con $\tau = 60$ ms un one-pole attenua una modulazione a 6 Hz
di ≈8 dB ($|H| = 1/\sqrt{1+(2\pi\cdot6\cdot0{,}06)^2}$). TRANSPARENT disattiva ogni comportamento
adattivo (memoria, congelamento, sollievo, release adattivo): è un compressore RMS a ginocchio
morbido con limitatore di sicurezza, prevedibile per costruzione. BROADCAST privilegia il
controllo dei picchi e il livellamento verso l'alto.

---

## 7. Colorazione ispirata ai circuiti (opzionale)
Separata dal motore dinamico, posta dopo il make-up e prima del mix, **spenta di default**.
Ogni modello riproduce *una* tendenza fisica documentata (RESEARCH §2) nella forma più semplice
spiegabile; nessuno dichiara di emulare un apparecchio. Con drive $d = 0$ l'uscita è **identica bit
per bit** all'ingresso (test `Character stage is the exact identity at zero drive`).

- **FET-inspired** — un JFET usato come resistenza controllata in tensione distorce di più (armonica
  pari) quanto più è spinto verso il pinch-off, cioè quanta più attenuazione produce:
  $$y = x + d\,k(\mathrm{GR})\,\big(x^2 - \langle x^2\rangle\big),\qquad k = 0{,}05 + 0{,}25\min(\mathrm{GR}/12\ \mathrm{dB},\,1)$$
  $\langle x^2\rangle$ è una media one-pole a 5 Hz: il termine aggiunto non porta DC (verificato).
  Polinomio di 2° ordine ⇒ armoniche fino a $2f$: aliasing solo per contenuto sopra $f_s/4$.
- **Transformer-inspired** — il flusso nel nucleo cresce come $V/f$, quindi satura solo il
  contenuto a bassa frequenza e ad alto livello (prevalentemente 3ª armonica):
  $$y = x + d\big(\tanh(g\,l)/g - l\big),\qquad l = \mathrm{LP}_{200\,\mathrm{Hz}}(x),\quad g = 1 + 9d$$
  Misurato: a 50 Hz e 0,8 di ampiezza la 3ª armonica supera l'1 %; a 1 kHz è oltre 20 volte minore.
- **Optical-style** — non è uno stadio di colorazione: il rilascio a due stadi con memoria (§4.2) ne
  riproduce il comportamento dinamico.

I due drive sono lisciati separatamente (uno per modello), così il cambio di modello è una
dissolvenza di 30 ms senza clic.

## 9. Adattamento automatico (AUTO)
**Statistiche** (`VoiceAnalyzer`, thread audio, a frequenza di controllo, solo con voce attiva e
fuori dallo stato di basso livello): istogrammi a 0,5 dB del livello del leveler e del livello di
frase, quota di tempo con sibilanti ($\hat c_s > 0{,}5$) ed eccesso medio sibilante rispetto al
corpo, numero di pop (fronti di $\hat c_p$), onset articolatori, potenze medie VLF/corpo/HF,
pavimento di rumore. Pubblicazione ogni 250 ms con triplo buffer lock-free.

**Raccomandazione** (`recommendSettings`, funzione pura e deterministica; [SCELTE DI PROGETTO]):
- confidenza $= \min(1,\ t_{attivo}/20\ \mathrm{s})$; applicazione solo con confidenza ≥ 0,5;
- ratio $= R_{modo}\cdot\mathrm{clamp}\big(1 + (DR - 16)/24,\ 0{,}7,\ 1{,}5\big)$ con $DR = P_{95} - P_{10}$;
- soglia tale che il 90° percentile riceva la GR obiettivo del modo $G_m$ (Natural 3, Studio 5,
  Intimate 5, Broadcast 8, Singing 4, Power Vocal 9, Transparent 4 dB):
  $T = P_{90} - G_m/(1 - 1/R)$;
- de-ess $= \mathrm{clamp}\big((\bar E_s + 3)\cdot\min(1, q_s/0{,}15),\ 0,\ 8\big)$ dB ($\bar E_s$ eccesso
  medio, $q_s$ quota sibilante);
- plosive: > 4 pop/min ⇒ protezione 1,0 e taglio ≥ 12 dB; > 1/min ⇒ ≥ 0,85 e ≥ 9 dB;
- HPF del sidechain a 120 Hz se $10\log_{10}(\bar P_{vlf}/\bar P_{corpo}) > -6$ dB;
- lift $= \mathrm{clamp}\big((R_{frase} - 4)/2,\ 0,\ 6\big)$ dB solo se $R_{frase} > 6$ dB e SNR > 35 dB.

**Controllo** (`AutoController`, message thread, 2 Hz, anche a editor chiuso): valore applicato
$= v_{modo} + a\,(v_{racc} - v_{modo})$ con $a$ = Auto Amount; isteresi (soglia 1,5 dB, ratio 0,25,
de-ess 1 dB, plosive 0,1, taglio 1,5 dB, lift 1 dB, HPF 10 Hz); un parametro spostato dall'utente
non viene più toccato (override) fino a "Apply Recommended", che applica tutto e azzera gli
override. Le transizioni passano per il normale smoothing dei parametri. Nessuna stima di genere,
identità, emozione o contenuto linguistico.

---

## 10. Estensione v0.2: composizione dei nuovi motori
Due nuovi motori agiscono come guadagni in dB **prima** del leveler, e un lookahead opzionale
ritarda il percorso audio rispetto all'analisi:
$$G_{pre} = g_{syl} + g_{dist}\qquad(\text{H, §11 e I, §12, prima di Amount})$$
$$e'_{lev} = e_{lev}\,10^{G_{pre}/10},\qquad L'_{pk} = L_{pk} + G_{pre} - \mathrm{GR}_{lev},\qquad L'_{sf} = L_{sf} + G_{pre} - \mathrm{GR}_{lev}$$
cioè leveler, motore di picco e limitatore di sicurezza vedono il segnale come H e I lo hanno già
corretto (composizione in serie, come per il picco dopo il leveler in §4.7). Il lift riempie solo
il deficit rimasto dopo la compensazione di distanza e condivide con essa la guardia SNR:
$$U^* = \mathrm{clamp}\big(\alpha_U (T - (L_{ph} + g_{dist})),\ 0,\ \min(U_{max},\ L_{ph} - L_{fl} - 25 - g_{dist})\big).$$
Guadagno broadband finale (Amount $a$ scala anche H e I):
$$G_{bb} = a\,\big(G_{pre} + U - \mathcal{H}_D(\mathrm{GR}_{bb})\big) + M$$
con $\mathcal{H}_D$ la sagomatura di lookahead (§13; identità per $D = 0$). Con $s = 0$, Distance
$= 0$ e lookahead spento il percorso è **identico bit per bit** a v0.1: verificato rieseguendo
tutta la suite di test di v0.1 senza modifiche.

## 11. H — Syllable-Synchronous Gain (livellamento sillabico)
Obiettivo: portare sillabe forti e deboli verso un livello comune **senza appiattire la forma
interna di ogni sillaba**. Un compressore fa una cosa diversa: lavora sull'inviluppo istantaneo,
quindi deforma ogni sillaba (attack e release dentro il nucleo), non può alzare una sillaba debole
senza alzare tutto, e il suo release fa dipendere il guadagno di una sillaba da quella precedente.
H assegna **un guadagno per sillaba**, costante sul nucleo vocalico.

### 11.1 Segnali
$$V = 10\log_{10}\mathrm{OnePole}_{15\,ms}(p_{body}),\quad H = 10\log_{10}\mathrm{OnePole}_{15\,ms}(p_{hi}),\quad \Lambda = 10\log_{10}\mathrm{OnePole}_{10\,ms}(p_K)$$
$V$: banda del corpo (≈250–1450 Hz, regione di F1), livello "vocalico"; 15 ms smussano il ripple
di F0 e conservano la modulazione sillabica a 2–8 Hz (Villing et al. 2006: inviluppi lisciati a
10–20 Hz). $p_K$: potenza pesata K (approssimazione BS.1770 di §7), proxy di loudness.
Sonorità: $\nu = S(V - H;\,-3, 3)\cdot S(V - L_{vlf};\,-10, -4)$ — il corpo domina la banda alta
(non fricativa, non sussurro) e non è sovrastato dalla banda sotto 60 Hz (non un pop; il secondo
test è largo perché le voci basse con fondamentale forte restino sonore).

### 11.2 Nuclei (macchina a stati, isteresi $\Delta$ = Sensitivity, default 4 dB)
Gate $\Gamma$ = voce attiva ∧ non respiro ∧ non pop ($c_P < 0{,}5$) ∧ $\nu > 0{,}5$
∧ $V - L_{fl} > 12$ dB. "Non respiro" = $\lambda < 0{,}5$, oppure suono sonoro di basso livello che
dura più di 0,6 s (conteggio con perdita): è un passaggio più piano, non un respiro (0,2–0,6 s).
- **Idle → Nucleo** quando $\Gamma$ e $V > V_{min} + \Delta$ ($V_{min}$: minimo dalla fine del
  nucleo precedente).
- **Confine dentro un tratto sonoro**: dopo almeno 40 ms, se $V_{peak} - V_{valley} \ge \Delta$ e
  $V - V_{valley} \ge \Delta$ (discesa e risalita di $\Delta$) la sillaba si chiude e ne inizia
  un'altra.
- **Fine**: $V < V_{peak} - (\Delta + 3)$ oppure perdita di $\Gamma$; i nuclei sotto 40 ms non
  vengono contati.
Le soglie a 2–4 dB per i minimi fra picchi sono quelle dei rivelatori di nuclei della letteratura
(note di ricerca, §1); i rivelatori pubblicati sono però offline: questo è causale.

### 11.3 Livello della sillaba
$$L_k = \max_{n\,\in\,\text{nucleo},\ V[n]\,\ge\,V_{peak}-3}\ \Lambda[n]$$
Il massimo della loudness a breve termine predice la loudness del parlato (modello Moore–Glasberg).
Lo smoothing asimmetrico di quel modello (≈22 ms attack, 50 ms release) è stato provato e
scartato: un inseguitore di picco converge al regime alla velocità del suo release, quindi la
stima di una vocale stabile cresceva per ~150 ms e il guadagno scivolava dentro il nucleo
(misurato: 0,6–0,9 dB). L'inviluppo simmetrico a 10 ms è stabile entro 0,1 dB dopo ~50 ms.
**Maturità**: una prima stima a 10 ms dall'inizio del nucleo può solo **tagliare** (una stima
precoce è per costruzione bassa, quindi un boost calcolato da essa farebbe overshoot sull'attacco
di una sillaba debole); i boost aspettano la stima matura (25 ms, oppure $\Lambda$ scende di 0,5 dB
dal massimo); la stima si raffina a ogni crescita di 0,25 dB **solo nei primi 100 ms** del nucleo:
la crescita successiva (un crescendo su una nota tenuta) è dell'interprete e non viene inseguita,
così una nota lunga tiene il guadagno deciso al suo inizio.
**Continuità ai confini interni**: se un nucleo inizia a un confine dentro un tratto sonoro (sillabe
legate, o un avvallamento dentro una nota cantata) il guadagno della sillaba precedente fa da prior:
resta il bersaglio finché non esiste la nuova stima, e prima della maturità può solo scendere. Senza
questa regola ogni confine interno faceva cadere un boost per ~25 ms: misurato come 1,2 dB di
variazione di guadagno dentro le note cantate (M10, prima versione).

### 11.4 Riferimento robusto
$$\mu_k = \mu_{k-1} + \alpha\,\mathrm{clip}(L_k - \mu_{k-1},\ \pm 2{,}5\sigma),\qquad \mathrm{MAD}_k = \mathrm{MAD}_{k-1} + \alpha\big(\min(|L_k-\mu_{k-1}|, 2{,}5\sigma) - \mathrm{MAD}_{k-1}\big)$$
$$\sigma = 1{,}25\,\mathrm{MAD},\qquad \alpha = \frac{2}{N+1}\ (N = \text{Context, default 9}),\qquad T_k = \mu + (2q-1)\,\sigma$$
$q$ = Target: 0,5 il livello tipico; 0 le sillabe deboli ($\mu - \sigma$, ≈16° percentile di una
dispersione normale); 1 le forti ($\mu + \sigma$, ≈84°). Le prime 3 sillabe passano intatte.
**Perché non la mediana su finestra** (prima versione): con accento alternato forte/debole la
mediana delle ultime $N$ sillabe vale il livello della classe in maggioranza, che si inverte a ogni
sillaba quando la finestra scorre: le sillabe si **scambiavano** di livello invece di incontrarsi.
La stima ricorsiva si muove al massimo di $\alpha\cdot2{,}5\sigma$ per sillaba (una sillaba urlata
non la trascina) e non ha questo salto (test "alternating stress converges").

### 11.5 Guadagno
$$d = T_k - L_k,\qquad e = \max(0,\ |d| - \mathrm{tol}),\qquad g^*_k = \mathrm{clamp}\big(s\,\mathrm{sgn}(d)\,e,\ -C,\ \min(B,\ L_k - L_{fl} - 20)\big)$$
$s$ = Syllable (amount), tol = Tolerance (deviazioni più piccole restano come contrasto di accento
naturale), $B$/$C$ = Max Boost/Max Cut, margine SNR 20 dB sui boost. Con $s \le 1$ una sillaba non
supera mai il riferimento (come la macro di livellamento di Melodyne, che avvicina ogni nota alla
media senza attraversarla).
Traiettoria: dentro il nucleo, dopo la prima stima, $g \leftarrow g^* + a_t(g - g^*)$ con
$\tau_t$ = Speed (default 10 ms); fuori dai nuclei (consonanti, gap, pause)
$g \leftarrow a_v\,g$ con $\tau_v = 3\tau_t$.
**Perché tornare a 0 fra i nuclei invece di mantenere il guadagno**: con il mantenimento la
consonante iniziale di una sillaba eredita il guadagno della precedente, quindi il suo CVR cambia di
$g_{k-1} - g_k$; con il rilascio verso 0 cambia di $g_k$. Per guadagni poco correlati
$E[(g_{k-1}-g_k)^2] = 2\sigma_g^2 > E[g_k^2] = \sigma_g^2$, e con un riferimento locale i guadagni
tendono a essere anticorrelati (accento alternato): il rilascio dimezza almeno la varianza del CVR.
Le pause tornano così a 0 dB: il rumore di fondo non viene modulato dal parlato (la comodulazione
fra voce e fondo è il costo principale del controllo veloce del guadagno: Stone & Moore 2003, 2007).
**Proprietà**: $|g| \le \max(B, C)$; un valore per sillaba; deterministico; nessuna allocazione.
**Latenza zero**: i tagli partono ~10 ms dopo l'inizio del nucleo, i boost ~25 ms più la
transizione, quindi a latenza zero l'attacco di una sillaba debole resta in parte al livello
originale. Con 20–40 ms di lookahead la stessa traiettoria precede la sillaba all'uscita (§13).

## 12. I — Distance Compensation (voce lontana al livello di quella vicina)

### 12.1 Fisica di riferimento
Campo diretto $\propto 1/r$; campo riverberante circa costante; uguali alla distanza critica $r_c$
(Etter 2013): $p(r)/p(r_0) = \sqrt{(1/r_c^2 + 1/r^2)/(1/r_c^2 + 1/r_0^2)}$,
$\mathrm{DRR}(r) = 20\log_{10}(r_c/r)$ — oltre $r_c$ il livello smette di calare. Effetto di
prossimità di un cardioide sul diretto: $|H| = \sqrt{1 + (f_c/f)^2}$, $f_c = c/(4\pi r)$:
+14,9 dB a 100 Hz a 5 cm, +9,3 dB a 10 cm, +2,6 dB a 30 cm, +0,5 dB a 80 cm (calcolato; coincide con
le note di ricerca). Lo sforzo vocale cambia anche lo spettro: l'alpha ratio sale di 0,4–0,7 dB per
dB di livello (Sundberg & Nordenberg 2006); le ampiezze delle formanti A1/A2/A3 di 11/12,4/13 dB
per 10 dB (Liénard & Di Benedetto 1999). Lo sforzo alza anche la frequenza fondamentale: circa 5 Hz
per dB nelle vocali di Liénard & Di Benedetto (0,4–0,7 semitoni per dB fra 120 e 200 Hz), e F0 è
"sostanzialmente influenzata" dallo sforzo in Traunmüller & Eriksson (2000). La distanza, invece, non
cambia né F0 né la periodicità della voce diretta (la riverberazione abbassa un po' la periodicità
misurata, non F0).

### 12.2 Indizi (solo su voce attiva e chiaramente sonora: $S(V - H;\,3, 9) > 0{,}5$, non pop)
I respiri sono esclusi dallo stato di basso livello del Phrase Memory ($\lambda \ge 0{,}5$), tranne
quando il suono sonoro "di basso livello" dura più di 0,6 s (conteggio con perdita): è un passaggio
più piano o più lontano, non un respiro (0,2–0,6 s). Senza questa eccezione i primi secondi dopo ogni
calo di livello erano invisibili al motore finché il livello di frase (2 s) non si adeguava, e di un
passaggio piano venivano misurate solo le sillabe più forti (trovato con la telemetria di
inclinazione e deficit).
Tutte le medie sono **in dB**, con avvio a media cumulativa (il primo valore vale com'è, poi il tempo
di media cresce fino a $\tau$: una media in dB che parte da 0 dB impiegherebbe secondi a scendere al
livello reale).
- **Livello** $L_m$ (v0.2.1): livello pesato K (inviluppo 10 ms) mediato **sui soli nuclei vocalici**
  rilevati dal motore H, $\tau$ = 0,6 s. **Comanda il guadagno.** In v0.2.0 il guadagno seguiva una
  potenza pesata K con attack 150 ms / release 600 ms su tutta la voce, che inseguiva i cambi di
  livello fra parole: in un passaggio più piano di 5 dB il deficit arrivava a 11,8 dB e il guadagno
  saliva su quelle buche (misurato con la telemetria `distance_deficit`). Provata e scartata anche la
  media in dB su **tutti** i frame sonori: attacchi e code delle sillabe la tenevano ~10 dB sotto le
  vocali, rumorosa e lenta (dopo un allontanamento il residuo restava a 7,7 dB invece di < 3: due test
  unitari fallivano).
- $L_f$: potenza pesata K a 150 ms simmetrici su tutta la voce: vede subito un calo fresco (peso dei
  riferimenti) e stringe subito il margine di rumore.
- $L_s$: lo stesso livello di $L_m$ sui nuclei, a 2 s: il livello abbinato nel tempo con $T$ e $P$.
- **Inclinazione** $T$: media in dB (2 s di nuclei vocalici) di
  $\tilde H - \tilde V$, aggiornata **solo dentro i nuclei** (gli attacchi, le
  code e la coda della stanza di una voce più piana hanno la banda alta vicina al rumore e risultano
  più brillanti della vocale: misurato, nascondevano gran parte di un cambio di sforzo), dove ogni banda è prima
  ripulita del proprio pavimento di rumore: $\tilde H = 10\log_{10}\max(10^{H/10} - 10^{N_H/10},\ 0{,}03\cdot10^{H/10})$,
  $N_H$ = minimum statistics di $H$ su 8 s (idem per $V$). Senza la sottrazione la banda alta di una
  voce più piana affonda nel rumore della stanza, che la sostiene e nasconde l'inclinazione più scura
  (misurato con un pavimento a −66 dBFS: un calo di sforzo di 12 dB mostrava 1,4 dB di calo
  d'inclinazione invece di 4,2). Mediare il rapporto in dB, invece di
  fare il rapporto di due potenze mediate, conta: con le medie di potenza il contenuto vecchio (più
  forte) domina entrambe le bande finché non decade, e un cambio di inclinazione compariva ~2 s dopo
  il cambio di livello a cui appartiene (misurato), abbastanza perché il guadagno salisse su un
  cambio che era in realtà di sforzo.
- **Pitch** $P$ (v0.2.1): F0 in semitoni rispetto a 100 Hz, $12\log_2(f_0/100)$, dal tracker YIN del
  §12.7, mediato in semitoni su 2 s di nuclei vocalici **periodici** (periodicità
  $\ge 0{,}7$, $55 \le f_0 \le 1000$ Hz). Respiri, sussurri e voce *creaky* non sono periodici e non
  entrano. Misurato sul corpus M10 (voce maschile sintetica, rumore a −66 dBFS): spostando F0 di
  −2,0 / −3,0 / −1,25 semitoni la media del motore si sposta di −2,4 / −2,9 / −0,8 semitoni (il
  contenuto dei tratti è diverso, da qui gli scarti).
- **Profondità** $M$: escursione picco–valle di $V$ (inseguitori a 250 ms, media 1 s). Indizio solo
  secondario: la profondità di modulazione segue il DRR solo in campo lontano e gli stimatori
  ciechi deterministici di DRR sono inaffidabili (ACE challenge, Eaton et al. 2016: ρ ≈ 0), quindi
  $M$ può solo ridurre l'evidenza di sforzo, mai creare guadagno.

### 12.3 Modello sforzo contro distanza
$$D_m = \max(0, L_{m,ref} - L_m),\quad D_s = \max(0, L_{s,ref} - L_s),\quad D_T = T_{ref} - T,\quad D_P = P_{ref} - P,\quad D_M = M_{ref} - M$$
$$e_T = S\!\left(\frac{D_T}{k_e \max(D_s, 3)};\ 0{,}3,\ 0{,}8\right),\qquad e_P = S\!\left(\frac{D_P}{k_p \max(D_s, 3)};\ 0{,}3,\ 0{,}8\right),\qquad k_e = 0{,}2\ \mathrm{dB/dB},\ k_p = 0{,}25\ \mathrm{st/dB}$$
$$\varepsilon^* = \big[1 - (1 - e_T)(1 - e_P)\big]\,S(D_s;\,1, 3)\,\big(1 - S(D_M;\,2, 6)\big)$$
$\varepsilon$ = $\varepsilon^*$ lisciato a 0,5 s. Un calo di livello accompagnato dall'inclinazione più
scura **o** dal pitch più basso che lo sforzo prevede è sforzo; un calo a inclinazione invariata (o più
brillante, come un cardioide che perde la prossimità) e a pitch invariato è distanza. L'OR
probabilistico ($1 - (1-e_T)(1-e_P)$) basta che uno dei due indizi sia chiaro: l'inclinazione è
cieca in banda stretta e indebolita dal rumore della stanza, il pitch manca nei sussurri e nella voce
*creaky*. $e_P = 0$ nel modo **Singing** (F0 segue la melodia) e finché non esiste un riferimento di
pitch.
L'evidenza richiede un deficit lento già stabilito ($S(D_s; 1, 3)$, e il denominatore non scende
sotto 3 dB): con un deficit piccolo il rapporto trasformerebbe mezzo dB di fluttuazione
dell'inclinazione in evidenza piena di "sforzo" — trovato: sopprimeva la compensazione nei primi
secondi di un parlante che si allontana. $L_s$ è mediato **sulla stessa scala di tempo di $T$ e $P$**
(2 s): durante un cambio livello, inclinazione e pitch si muovono insieme e il loro rapporto è giusto
fin dall'inizio. Il tilt per frame differisce di diversi dB da vocale a vocale: con 300 ms di media
(prima versione) $T$ oscillava di ±4 dB e nascondeva un calo di sforzo di 3,6 dB.
**Taratura di $k_e$ per misura** (voce sintetica, M10): offline, un cambio di sforzo che sposta
l'alpha ratio di 0,4 / 0,5 / 0,7 dB per dB (intervallo della letteratura) sposta la nostra
inclinazione di 0,25 / 0,30 / 0,40–0,45 dB per dB; dentro il motore (nuclei, riferimenti che
accettano in parte un passaggio più piano) se ne vede circa 0,2, da cui $k_e$ = 0,2 (v0.2.0: 0,3).
Un parlante che si allontana da un cardioide (8 cm → 25/40/80 cm) la sposta di −0,29…−0,38 dB per dB
(più brillante); con un omni non la sposta: $k_e$ = 0,2 non crea evidenza di sforzo falsa in nessuno
dei due casi (evidenza 0 sui tratti lontani, residui di distanza come in v0.2.0: M10). **$k_p$** = metà del limite basso della
pendenza di Liénard espressa in semitoni: deliberatamente prudente. Entrambi da validare su voci
reali.

### 12.4 Riferimenti
$L_{m,ref}, L_{s,ref}, T_{ref}, P_{ref}, M_{ref}$ sono valori **tipici abbinati**, aggiornati insieme da
una media simmetrica ($\tau$ = 4 s) con peso e velocità
$$u = 1 - S(\max(D_f, D_m, D_s);\,3, 6)\,(1 - \mathrm{guard}\cdot\varepsilon),\qquad D_f = \max(0, L_{m,ref} - L_f),$$
$$\Delta R = (1 - a_{ref})\,u\,(1 + 2\,\mathrm{guard}\cdot\varepsilon)\,(X - R)\quad\text{per ogni riferimento } R \text{ e misura } X:$$
vicino o sopra il riferimento seguono la voce; con un deficit di 6 dB o più lo seguono solo nella
misura in cui il deficit è spiegato dallo sforzo (e la guardia lo chiede), così un calo di distanza
non diventa mai la nuova normalità, mentre un passaggio deliberatamente più piano viene accettato
in pochi secondi: con evidenza piena di sforzo fino a 2,5 volte più in fretta (v0.2.1; senza
evidenza la velocità resta quella di $\tau$ = 4 s). Prove (metriche rapide, guardia 75 %, perdita di
sforzo −5 / −8 / −12 dB solo inclinazione e con pitch; residuo omni 8 → 25 cm):

| variante | solo inclinazione | inclinazione + pitch | omni 25 cm |
|---|---|---|---|
| nessuna accelerazione | 17 / 13 / 24 % | 25 / 10 / 11 % | 2,7 dB |
| medie lente a 1 s di nuclei | 10 / 16 / 24 % | 19 / 11 / 8 % | 3,0 dB |
| riferimenti a 2 s fissi | 10 / 10 / 13 % | 15 / 5 / 7 % | 4,0 dB |
| velocità × (1 + guard·ε) | 16 / 10 / 19 % | 25 / 6 / 9 % | 3,1 dB |
| **velocità × (1 + 2 guard·ε)** (scelta) | **15 / 7 / 15 %** | **23 / 4 / 7 %** | **3,5 dB** |

Riferimenti fissi a 2 s aiutano lo sforzo quanto l'accelerazione, ma assorbono anche i piccoli
allontanamenti e le derive lente (un parlante che si allontana piano non verrebbe più compensato);
l'accelerazione agisce solo con l'evidenza. Residui del cardioide uguali in tutte le varianti
(entro 0,1 dB, salvo 25 cm: 0,8 dB con riferimenti a 2 s, 1,7 negli altri casi). Un limite resta:
2 s di nuclei sono 6–7 s di tempo reale (i nuclei occupano circa un terzo del parlato), quindi
dopo un cambio le medie lente si portano dietro il tratto precedente per diversi secondi: nel corpus
il calo di pitch del tratto a −5 dB arriva al motore per circa un terzo. Il peso usa il **maggiore** dei deficit: quello veloce $D_f$ vede un calo fresco
subito (i riferimenti si fermano prima che la media a 0,6 s se ne accorga), quelli più lenti tengono
fermi i riferimenti durante le parole più forti di un passaggio più piano (con il solo deficit
veloce i riferimenti seguivano un passaggio più piano assorbendone il cambio di inclinazione:
misurato, 3,5 dB di calo ridotti a ~0,5 dB). Avvio: $\tau$ cresce da 0,3 a 4 s nei primi secondi di
voce; il riferimento di pitch nasce quando ci sono 0,25 s di nuclei periodici. *Learn* fissa i
riferimenti ai valori correnti; sono salvati con la sessione (`levelMedium`, `levelSlow`, `tilt`,
`depth`, `pitch`). Una sessione v0.2.0 non ha `levelMedium`: viene ripreso da `levelSlow`, che è la
stessa misura sui nuclei (2 s invece di 0,6 s); non ha `pitch`, quindi l'indizio di pitch resta
spento fino al prossimo *Learn*.
*Prima versione scartata*: riferimenti che salivano solo, nei momenti più forti. Poiché il parlato
più forte è anche più brillante, l'inclinazione di riferimento diventava quella delle sillabe più
sforzate e il parlato normale sembrava "sforzo ridotto" in continuazione, sopprimendo la
compensazione (misurato sul segnale dimostrativo).

### 12.5 Guadagno e tono
$$w = 1 - \mathrm{guard}\cdot\varepsilon,\qquad G^* = \mathrm{clamp}\big(\mathrm{amount}\cdot w\cdot D_m\cdot S(D_m;\,3, 8),\ 0,\ \min(G_{max},\ R)\big)$$
$$R = \min\big(\min(L_m, L_f) - L_{fl} - 12,\ \ L_{m,ref} - L_{fl} - 25\big)$$
**Zona morta** $S(D_m; 3, 8)$ (v0.2.1; v0.2.0: $S(D; 1, 4)$): un deficit sotto ~5 dB è lasciato al
leveler, perché lì gli indizi sono troppo piccoli per distinguere sforzo e distanza (un calo di
sforzo di 5 dB sposta l'inclinazione di ~1 dB e il pitch di ~1 semitono, quanto fluttuano da sé).
Guadagno per $D_m$ = 5 / 6 / 8 / 10 dB (amount 1, $w$ = 1): 1,8 / 3,9 / 8 / 10 dB. Misurato (corpus
M10, metriche rapide, insieme al passaggio di $k_e$ da 0,3 a 0,2): la perdita di un calo di sforzo di
5 dB scende dal 34 % al 16 % (solo inclinazione), e i residui di distanza non peggiorano (40 cm:
3,8 → 3,4 dB; 80 cm: 7,6 → 7,2; 25 cm: 2,1 → 1,7), perché sparisce anche il piccolo guadagno spurio
nei tratti vicini. Il prezzo: un
allontanamento che costa meno di ~5 dB è corretto solo in parte, dal leveler a valle.
*Provata e scartata*: trattare un deficit nuovo come sforzo finché l'evidenza non ha avuto 1 s di
nuclei per formarsi. Nei primi 0,5–3 s il guadagno su un calo di sforzo scendeva appena
(−8 / −12 dB: 0,91 / 0,83 → 0,78 / 0,64 dB), mentre su un allontanamento si dimezzava
(40 / 80 / 25 cm: 2,73 / 3,57 / 0,76 → 1,42 / 2,51 / 0,51 dB).
La voce viene alzata solo se sta almeno 12 dB sopra il pavimento, e il pavimento rialzato resta
almeno 25 dB sotto la voce vicina: è la versione relativa del soffitto del rumore di WebRTC AGC2
(guadagno ≤ soffitto − rumore stimato). Il guadagno non cambia il rapporto voce/rumore della voce
lontana; ciò che si sente è il salto del rumore di fondo fra tratti vicini e lontani, ed è questo
che il secondo termine limita. (Prima versione: $R = \min(L, L_f) - L_{fl} - 20$, che limitava a
~7 dB il recupero di una voce a 40 cm con 27 dB di SNR: M10, prima versione.)
$G$ segue $G^*$ solo durante la voce: sale con il tempo Response, scende quattro volte più in
fretta (chi torna vicino non resta sovra-amplificato); nelle pause **resta fermo**, così il fondo
non viene modulato dall'attività vocale. Il margine di rumore usa $\min(L_m, L_f)$ perché si stringa
appena la voce cala.
Tono: shelf basso TPT (Simper) a 200 Hz, $Q = 0{,}5$, guadagno $\kappa\,a\,G$ dB ($\kappa$ =
Proximity Restore): $A = 10^{dB/40}$, $g = \tan(\pi f/f_s)/\sqrt A$, $y = x + k(A-1)\,bp + (A^2-1)\,lp$;
a 0 dB i coefficienti sono nulli e l'uscita è identica all'ingresso. Proporzionale al guadagno di
distanza perché, nel modello del primo ordine, la perdita di bassi per dB di livello perso va da
≈0,9 (5→10 cm) a ≈0,3 (40→80 cm): il valore giusto dipende dalle distanze in gioco, quindi è un
controllo.

### 12.6 Limiti dichiarati
Nessuna de-riverberazione (togliere in tempo reale e in modo deterministico la stanza da una voce
lontana non è realistico; gli strumenti di dialogue matching lavorano offline); il margine SNR
limita la correzione delle voci molto lontane in stanze rumorose; con microfoni omni Proximity
Restore va a 0; nel canto l'inclinazione cambia anche con il registro, quindi la guardia può
scambiare per sforzo un cambio di registro: alzare la guardia e usare *Learn*; in banda stretta
(telefono) manca la banda alta e resta solo l'indizio di pitch. Nel parlato anche l'intonazione
sposta F0 (domande, enfasi): la media di 2 s sui nuclei e l'obbligo di un deficit di livello ne
limitano l'effetto, ma un passaggio più basso **e** più piano conta come sforzo anche se il parlante
si è allontanato. Allontanamenti sotto ~5 dB sono lasciati al leveler (zona morta, §12.5). Tutte le
tarature vengono da voci sintetiche: da validare su un corpus reale.

### 12.7 Tracker di pitch (YIN, v0.2.1)
YIN (de Cheveigné & Kawahara, JASA 2002) su una copia decimata del segnale mono:
- anti-alias: due passa-basso TPT del secondo ordine in cascata a 900 Hz ($Q = 1/\sqrt2$, quarto
  ordine Butterworth), poi un campione ogni $M = \mathrm{round}(f_s/8000)$ **sulla griglia globale
  dei campioni** (invariante alla dimensione del blocco): $f_{s,d}$ = 8000 Hz a 48/96 kHz, 7350 Hz a
  44,1 kHz;
- ogni 10 ms, su una finestra $W$ = 25 ms:
  $$d(\tau) = \sum_{j=0}^{W-1}\big(x_j - x_{j+\tau}\big)^2,\qquad d'(\tau) = \frac{d(\tau)\,\tau}{\sum_{k=1}^{\tau} d(k)},\qquad \tau \in [f_{s,d}/1000,\ f_{s,d}/55]$$
  il primo $\tau$ con $d'(\tau) < 0{,}15$, seguito fino al suo minimo locale (altrimenti il minimo
  globale), interpolazione parabolica; $f_0 = f_{s,d}/\tau^*$, periodicità $= 1 - d'(\tau^*)$ in
  $[0, 1]$ (≈ 1 per una vocale pulita, vicina a 0 per rumore, respiri e fricative); valori tenuti fra
  un'analisi e l'altra;
- memoria fissa (anello di 512 campioni, 256 ritardi), nessuna allocazione; costo $W\cdot\tau_{max}
  \approx 200 \cdot 145$ ≈ 29 000 moltiplicazioni-somme ogni 10 ms (≈ 3 milioni al secondo),
  concentrate nel campione dell'analisi.
Verificato (test unitari): $f_0$ entro l'1 % e periodicità > 0,85 per toni armonici a 70 / 115 /
220 / 440 / 800 Hz a 44,1 / 48 / 96 kHz; periodicità media < 0,5 sul rumore e 0 sul silenzio; segue
un cambio 120 → 180 Hz.

## 13. Lookahead opzionale
$D = \mathrm{round}(t_{LA} f_s)$, $t_{LA} \in \{0, 5, 10, 20, 30, 40\}$ ms, dichiarato all'host
come latenza. Il percorso audio legge copie ritardate di $x$, $u$ (bypass), $x_s$ e $x_{lo}$ (le
componenti dei tagli split-band); il dry del mix è $x$ ritardato. Le richieste di **riduzione**
($\mathrm{GR}_{bb}$, $\mathrm{GR}_s$, $\mathrm{GR}_{lo}$) passano per
$$\mathcal{H}_D(v)[n] = \frac{1}{D+1}\sum_{j=0}^{D}\ \max_{i=0..D} v[n-j-i]$$
(massimo scorrevole su $D+1$ campioni, poi media mobile su $D+1$): una richiesta che compare nel
sidechain al campione $n_0$ è raggiunta per intero esattamente quando l'evento arriva all'uscita,
è preceduta da una rampa lineare lunga $D$ e viene rilasciata solo dopo il passaggio dell'evento.
I guadagni bidirezionali ($g_{syl}$, $g_{dist}$, lift) non passano per $\mathcal H_D$: la loro
traiettoria precede semplicemente l'audio di $D$. Costo $O(1)$ per campione (coda monotona per il
massimo, somma corrente ricalcolata esattamente a ogni giro del buffer). Cambiare $D$ durante la
riproduzione: crossfade di 20 ms fra le due letture ritardate. $D = 0$: identità esatta.


---

## 8. Baseline convenzionali per i confronti
Implementate in `DSP/Dynamics/BaselineCompressor` con le stesse primitive, così i confronti
isolano l'architettura e non l'implementazione:

1. **Picco**: $L = 20\log_{10}|x|$, ginocchio duro, smoothing della GR a ramificazione.
2. **RMS**: $L = 10\log_{10}\mathrm{OnePole}(x^2;\tau_{rms})$, ginocchio duro.
3. **Ginocchio morbido**: come 2 con $W>0$.
4. **Release adattivo**: come 3 con rilascio a doppia costante di tempo,
   $\mathrm{GR} = \max(g_{fast}, g_{slow})$, $g_{slow}$ con attack e release più lenti.

Ogni comportamento AVDA verrà confrontato anche per **ablazione** (AVDA con il singolo motore
disattivato), per stabilire se quel motore migliora davvero le metriche (RESEARCH §7,
MEASUREMENT_PROTOCOL).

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

### 9.2 Syllable e Distance (v0.4)
Statistiche in più: a ogni sillaba finita la dispersione del motore H, $\sigma_s = 1{,}25\,\mathrm{MAD}$ dei
picchi di sillaba (istogramma a 0,25 dB), e la quota $q_d$ di tick attivi in cui il motore I legge distanza
(deficit > 4 dB con evidenza di sforzo < 0,3). Raccomandazione (dopo almeno 30 sillabe; Transparent escluso):
Syllable $= \mathrm{clamp}ig(s_{modo} + 0{,}15\,(	ilde\sigma_s - 3),\ 0,\ \max(s_{modo}, 0{,}6)ig)$ con
$	ilde\sigma_s$ mediana; Distance $= \maxig(d_{modo},\ \mathrm{clamp}(0{,}4 + 2(q_d - 0{,}05),\ 0{,}4,\ 0{,}8)ig)$
se $q_d > 0{,}05$. Isteresi 0,05. Ambito: una sessione salvata prima della v0.4 riceve `autoScope = 1` al
caricamento (AUTO non tocca Syllable e Distance) finché AUTO non viene riacceso. [SCELTE DI PROGETTO: soglie
non tarate su ascolti.]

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
livello reale). Dalla v0.3.1 le costanti sono le stesse in tutti i modi, parlato e canto.
- **Livello** $L_m$: livello pesato K (inviluppo 10 ms) mediato **sui soli nuclei vocalici**
  rilevati dal motore H, $\tau$ = 0,5 s (0,6 s fino alla v0.3.0). **Comanda il guadagno.** In v0.2.0 il guadagno seguiva una
  potenza pesata K con attack 150 ms / release 600 ms su tutta la voce, che inseguiva i cambi di
  livello fra parole: in un passaggio più piano di 5 dB il deficit arrivava a 11,8 dB e il guadagno
  saliva su quelle buche (misurato con la telemetria `distance_deficit`). Provata e scartata anche la
  media in dB su **tutti** i frame sonori: attacchi e code delle sillabe la tenevano ~10 dB sotto le
  vocali, rumorosa e lenta (dopo un allontanamento il residuo restava a 7,7 dB invece di < 3: due test
  unitari fallivano).
- $L_f$: potenza pesata K a 150 ms simmetrici su tutta la voce: vede subito un calo fresco (peso dei
  riferimenti) e stringe subito il margine di rumore.
- $L_s$: lo stesso livello di $L_m$ sui nuclei, a 1 s: il livello abbinato nel tempo con $T$.
- **Melodia** $P$ (v0.3.1): F0 in semitoni rispetto a 100 Hz, $12\log_2(f_0/100)$, dal tracker YIN del
  §12.7, sui soli nuclei **periodici** (periodicità $\ge 0{,}7$, $55 \le f_0 \le 1000$ Hz), mediata come
  $L_m$ ($P_m$) e come $L_s$ ($P_s$). Il livello di una voce cantata segue la melodia: sui 20 cantanti di
  VocalSet la pendenza mediana del livello sul pitch è 0,73 dB per semitono nelle scale, 0,78 negli
  arpeggi, 0,75 nelle canzoni (0,37 nel parlato di PTDB-TUG, 0,21 nelle canzoni di dilettanti di
  vocadito). In una scala lenta le note basse stavano fino a 16 dB sotto quelle alte: per la v0.3.0 erano
  una voce lontana. La pendenza $g$ si impara mentre la voce è vicina al riferimento, con una
  regressione ricorsiva regolarizzata:
  $$g = \mathrm{clamp}\!\left(\frac{C_{PL} + \lambda\, g_0}{C_{PP} + \lambda},\ 0,\ 1{,}5\right),\qquad g_0 = 0{,}8\ \mathrm{dB/st},\quad \lambda = 5\ \mathrm{st}^2$$
  ($C_{PP}$ varianza del pitch, $C_{PL}$ covarianza pitch–livello, medie esponenziali a 10 s di nuclei con
  il peso $u$ del §12.4). Il livello atteso all'altezza presente sostituisce il riferimento in ogni
  deficit (§12.3).
- **Inclinazione** $T$ (ridefinita in v0.3.1): media in dB (1 s di nuclei vocalici) di
  $\tilde H - L_K$, con $H$ = livello fra 3 e 8 kHz (passa-alto Butterworth di quarto ordine a 3 kHz,
  passa-basso di secondo ordine a 8 kHz, inviluppo 15 ms) e $L_K$ = livello pesato K. Aggiornata
  **solo dentro i nuclei** (gli attacchi, le code e la coda della stanza di una voce più piana hanno la
  banda alta vicina al rumore e risultano più brillanti della vocale) e ripulita dal rumore della banda:
  $$\tilde H = 10\log_{10}\max\big(10^{H/10} - 10^{N_H/10},\ 0{,}03\cdot10^{H/10}\big)$$
  Fino alla v0.3.0 era un passa-alto di **secondo** ordine a 3 kHz contro la banda di 600 Hz: a 600 Hz
  quel filtro attenua solo 28 dB, quanto la banda alta di una vocale scura sta sotto il suo corpo, e il
  corpo che trapelava copriva il cambiamento. Misurato su voci vere (finestre di 1,5 s di nuclei dopo il
  cambio, con normalizzazione per vocale; AUC = probabilità che una finestra di sforzo vero mostri più
  scurimento per dB di una di sola distanza; pendenza media sui cali di sforzo veri):

  | inclinazione | AUC canto | dB per dB di sforzo (canto) |
  |---|---|---|
  | 3 kHz, 2° ordine, contro la banda di 600 Hz (v0.3.0) | 0,81 | 0,49 |
  | 3 kHz, 2° ordine, contro il livello pesato K | 0,83 | 0,48 |
  | 3 kHz, 4° ordine, contro il livello pesato K | 0,86 | 0,70 |
  | **3–8 kHz, 4° ordine, contro il livello pesato K** | **0,86** | **0,73** |
  | 3 kHz, 6° ordine, contro il livello pesato K | 0,87 | 0,76 |

  La versione 3–8 kHz ha 6–7 dB di margine sul rumore in più del 6° ordine e vince nel motore completo.
  **Rumore della banda** $N_H$: minimo su 8 s dei soli frame **non periodici** (periodicità < 0,5:
  pause, consonanti) + 1 dB (il minimo su 8 s di un inviluppo di 15 ms sta 1,06 ± 0,09 dB sotto la media
  del rumore 3–8 kHz: misurato). Se si misura su tutti i frame, una ripresa che comincia già sulla voce
  prende la voce per rumore e legge 15 dB troppo scuro fino alla prima pausa (trovato con un test
  unitario). I primi 0,1 s sono ignorati: gli inviluppi si stanno ancora caricando dal silenzio.
  Mediare il rapporto in dB, invece di fare il rapporto di due potenze mediate, conta: con le medie di
  potenza il contenuto vecchio (più forte) domina finché non decade, e un cambio di inclinazione
  compariva ~2 s dopo il cambio di livello a cui appartiene (misurato).
- **Profondità** $M$: escursione picco–valle di $V$ (inseguitori a 250 ms, media 1 s). Indizio solo
  secondario: la profondità di modulazione segue il DRR solo in campo lontano e gli stimatori
  ciechi deterministici di DRR sono inaffidabili (ACE challenge, Eaton et al. 2016: ρ ≈ 0), quindi
  $M$ può solo ridurre l'evidenza di sforzo, mai creare guadagno.

### 12.3 Modello sforzo contro distanza
$$D_m = \max\big(0,\ L_{m,ref} + g\,[P_m - P_{m,ref}]_{\pm12} - L_m\big),\quad D_s = \max\big(0,\ L_{s,ref} + g\,[P_s - P_{s,ref}]_{\pm12} - L_s\big),\quad D_T = T_{ref} - T,\quad D_M = M_{ref} - M$$
$$e = S\!\left(\frac{D_T}{k_e \max(D_s, 3)};\ 0{,}3,\ 0{,}8\right) S(D_s;\,1, 3)\,\big(1 - S(D_M;\,2, 6)\big),\qquad k_e = 0{,}4\ \mathrm{dB/dB}$$
$\varepsilon$ = $e$ lisciata a 0,2 s (comanda il guadagno, §12.5); $A = S(\bar e;\ 0{,}5,\ 0{,}9)$ con $\bar e$ =
$e$ lisciata a 2 s (muove i riferimenti, §12.4). Un calo di livello accompagnato dall'inclinazione più
scura che lo sforzo prevede è sforzo; un calo a inclinazione invariata (o più brillante, come un
cardioide che perde la prossimità) è distanza; una nota più bassa e più piana di quanto la melodia
comporta non è né l'uno né l'altra.
L'evidenza richiede un deficit lento già stabilito ($S(D_s; 1, 3)$, e il denominatore non scende
sotto 3 dB): con un deficit piccolo il rapporto trasformerebbe mezzo dB di fluttuazione
dell'inclinazione in evidenza piena di "sforzo". $L_s$ è mediato **sulla stessa scala di tempo di $T$**:
durante un cambio livello e inclinazione si muovono insieme e il loro rapporto è giusto fin dall'inizio.
**Taratura di $k_e$ su voci vere** (v0.3.1): uno sforzo minore scurisce il canto di circa 0,7 dB per dB
(§12.2), un calo di solo livello di 0,0 ± 0,3; la soglia a metà strada è circa 0,3 dB per dB, cioè la
rampa 0,12–0,32 di $k_e$ = 0,4. Fino alla v0.3.0 $k_e$ era 0,2 (rampa 0,06–0,16), tarato sulla voce
sintetica: con 10 dB di deficit bastava una vocale più scura di 1,1 dB per accendere metà evidenza.
**Pitch come indizio di sforzo (v0.2.1), tolto in v0.3.1.** Lo sforzo alza F0 (§12.1), quindi un tono
più basso contava come sforzo minore, solo nei modi da parlato. Sulle voci vere l'indizio scambiava per
sforzo l'intonazione e, per chi canta in un modo da parlato, la melodia (recupero di un calo di solo
livello sui 20 cantanti: 27 % nel modo Studio contro 37 % nel modo Singing); tolto l'indizio e corretto
il livello per l'altezza, la protezione dello sforzo non peggiora (§12.9) e i modi si comportano allo
stesso modo. Un tono più basso ora spiega una parte del calo: con 0,8 dB per semitono, 2,5 semitoni
valgono 2 dB di deficit in meno.

### 12.4 Riferimenti
$L_{m,ref}, L_{s,ref}, P_{m,ref}, P_{s,ref}, T_{ref}, M_{ref}$ sono valori **tipici abbinati**, aggiornati
insieme da una media simmetrica ($\tau$ = 4 s, 0,3 s all'inizio) con peso e velocità
$$u = 1 - S(\max(D_f, D_m, D_s);\,3, 5)\,(1 - \mathrm{guard}\cdot A),\qquad D_f = \max(0, L_{m,ref} + g\,[P_m - P_{m,ref}]_{\pm12} - L_f),$$
$$\Delta R = (1 - a_{ref})\,u\,(1 + 2\,\mathrm{guard}\cdot A)\,(X - R)\quad\text{per ogni riferimento } R \text{ e misura } X:$$
vicino o sopra il riferimento seguono la voce; con un deficit di 5 dB o più lo seguono solo nella
misura in cui prove **sostenute** (2 s) lo spiegano con lo sforzo, così un calo di distanza non diventa
mai la nuova normalità, mentre un passaggio deliberatamente più piano viene accettato in alcuni secondi.
**Perché prove sostenute (v0.3.1).** Nella v0.3.0 $u$ usava l'evidenza veloce $\varepsilon$: su una canzone
vera, 3 s di una nota più scura durante un allontanamento abbassavano il riferimento di 12 dB, e il
riferimento non tornava più su (si alza solo con una voce più forte). Era la causa principale del
recupero al 37 % sulle note lunghe: senza guardia il deficit visto dal motore era il 98 % del calo, con
la guardia al 75 % scendeva al 70 %.
Il peso usa il **maggiore** dei deficit: quello veloce $D_f$ vede un calo fresco subito (i riferimenti si
fermano prima che la media a 0,5 s se ne accorga), quelli più lenti tengono fermi i riferimenti durante
le parole più forti di un passaggio più piano. Con lo stesso peso $u$ imparano la pendenza della melodia
e gli scarti delle vocali (§12.8). Il riferimento di pitch nasce quando ci sono 0,25 s di nuclei
periodici. *Learn* fissa i riferimenti ai valori correnti; sono salvati con la sessione (`levelMedium`,
`levelSlow`, `brightness`, `depth`, `pitch`). Sessioni precedenti: una v0.2.0 non ha `levelMedium` (viene
ripreso da `levelSlow`) né `pitch` (il livello non è corretto per la melodia fino al prossimo *Learn*);
fino alla v0.3.0 l'inclinazione salvata (`tilt`) era un'altra misura e non è convertibile: il motore la
impara di nuovo dalla voce vicina al livello fissato.

*Storia (v0.2.1)*: prove della velocità dei riferimenti con l'evidenza veloce (metriche rapide, voce
sintetica, guardia 75 %, perdita di sforzo −5 / −8 / −12 dB solo inclinazione e con pitch; residuo omni
8 → 25 cm):

| variante | solo inclinazione | inclinazione + pitch | omni 25 cm |
|---|---|---|---|
| nessuna accelerazione | 17 / 13 / 24 % | 25 / 10 / 11 % | 2,7 dB |
| medie lente a 1 s di nuclei | 10 / 16 / 24 % | 19 / 11 / 8 % | 3,0 dB |
| riferimenti a 2 s fissi | 10 / 10 / 13 % | 15 / 5 / 7 % | 4,0 dB |
| velocità × (1 + guard·ε) | 16 / 10 / 19 % | 25 / 6 / 9 % | 3,1 dB |
| velocità × (1 + 2 guard·ε) (v0.2.1) | 15 / 7 / 15 % | 23 / 4 / 7 % | 3,5 dB |

Riferimenti fissi a 2 s assorbono anche i piccoli allontanamenti e le derive lente (un parlante che si
allontana piano non verrebbe più compensato); l'accelerazione agisce solo con l'evidenza.
*Prima versione scartata*: riferimenti che salivano solo, nei momenti più forti. Poiché il parlato
più forte è anche più brillante, l'inclinazione di riferimento diventava quella delle sillabe più
sforzate e il parlato normale sembrava "sforzo ridotto" in continuazione, sopprimendo la
compensazione (misurato sul segnale dimostrativo).

### 12.5 Guadagno e tono
$$w = 1 - \min(1,\ 1{,}5\cdot\mathrm{guard}\cdot\varepsilon),\qquad G^* = \mathrm{clamp}\big(\mathrm{amount}\cdot w\cdot D_m\cdot S(D_m;\,3, 8),\ 0,\ \min(G_{max},\ R)\big)$$
$$R = \min\big(\min(L_m, L_f) - N - 12,\ \ L_{m,ref} - N - 25\big)$$
**Protezione** (v0.3.1): con evidenza piena la guardia al 75 % (predefinita) toglie tutto il guadagno;
fino alla v0.3.0 ($w = 1 - \mathrm{guard}\cdot\varepsilon$) ne lasciava un quarto anche davanti a uno sforzo certo, un
difetto nascosto finché i riferimenti si muovevano subito. Con la guardia al 100 % basta un'evidenza di 0,67.
**Rumore** $N$ (v0.3.1) $= \min(L_{fl}, N_{np})$, con $N_{np}$ = minimo su 8 s dei soli frame non periodici: nel canto
legato senza pause per 8 s il pavimento di frase $L_{fl}$ sale fino al minimo della voce stessa (misurato: da
−70 a −40 dBFS in una scala lenta) e il margine azzerava il guadagno.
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
Nessuna de-riverberazione nel motore I (la riduzione della coda è il §15); il margine SNR limita la
correzione delle voci molto lontane in stanze rumorose; con microfoni omni Proximity Restore va a 0.
L'unico indizio di sforzo è l'inclinazione: chi canta o parla *piano* senza scurire il timbro viene
trattato come lontano (succede con alcuni cantanti, §12.9), un cambio di registro più scuro e più piano
viene trattato come sforzo, e in banda telefonica, senza banda alta, la guardia non vede nulla: lì
conviene *Learn* e un Max Gain prudente. Un passaggio più piano **e** più lontano insieme conta come
sforzo per la parte che il timbro spiega. Allontanamenti sotto ~5 dB sono lasciati al leveler (zona
morta, §12.5). Le costanti sono scelte e verificate su voci vere, ma lo sforzo del parlato è simulato:
manca un corpus di parlato piano e forte dello stesso parlante.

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

### 12.8 Normalizzazione per vocale (v0.3)
L'inclinazione di un nucleo dipende dalla vocale: su 20 cantanti di VocalSet (CC BY 4.0, note
*pianissimo*) la dispersione dell'inclinazione fra le cinque vocali dello stesso cantante è di
3,4 dB (deviazione standard mediana), quanto l'effetto di 6–10 dB di sforzo; per questo servivano 2 s
di nuclei (6–7 s di parlato) per leggere un cambio. Ogni frame di nucleo riceve un'**etichetta di
vocale** dal tracker di formanti e la sua inclinazione si confronta con quella tipica *di quella
vocale* per questo parlante:
$$T_n = T - o_c,\qquad o_c = \overline{(T - X)}_c,\qquad X = \overline{T}\ (\tau = 4\ \mathrm{s}\ \text{su tutti i nuclei})$$
dove $\overline{\,\cdot\,}_c$ è la media sui frame della cella $c$ ($\tau$ = 2 s di tempo di quella
vocale, avvio cumulativo, usata dopo 0,2 s). $X$ e $o_c$ imparano **solo quanto i riferimenti**
(peso $u$ del §12.4): un cambio di distanza o di sforzo non entra nelle tabelle delle vocali. Dalla
v0.3.1 vale anche per il primo ascolto: una vocale mai sentita vicino al riferimento resta "sconosciuta"
($T_n = T$); prima il suo scarto partiva dal passaggio più piano e ne inghiottiva lo scurimento. Tolta
la dispersione fra vocali, $T$ e $L_s$ mediano su **1 s di nuclei** (2 s in v0.2.1, 0,8 s in v0.3.0).

**Tracker di formanti** (deterministico): copia decimata a ~8 kHz con passa-basso di ottavo ordine
a 3,2 kHz (con due sezioni a 3,6 kHz le armoniche alte, ripiegate, nascondevano le formanti basse di
/u/ e /o/: test), pre-enfasi $1 - 0{,}94z^{-1}$, finestra di Hamming di 25 ms ogni 10 ms,
predittore lineare di ordine 10 (Levinson–Durbin, finestra di ritardo, rumore bianco 1e-9),
inviluppo $1/|A(e^{j\omega})|^2$ su 96 frequenze fra 150 Hz e 3,2 kHz. F1 = il picco **più basso**
fra 200 e 1000 Hz entro 20 dB dal più forte (la prima regola, "il più forte", prendeva la F2
pre-enfatizzata di /u/ per la F1: test), F2 = il picco più basso analogo sopra
$\max(F_1 + 250, 700)$ Hz. Celle: F1 in 5 fasce (bordi 400 / 480 / 620 / 780 Hz) × F2 in 5 fasce (1000
/ 1300 / 1700 / 2100 Hz). Le frequenze delle formanti cambiano poco con lo sforzo (F1 di pochi Hz per
dB), le loro ampiezze molto: la cella è un'etichetta che sforzo e distanza lasciano stare. Con F0
alta la predizione lineare è attirata dalle armoniche (F1 di /u/ +23 % a F0 = 180 Hz): conta solo
che le vocali di un parlante cadano in celle diverse.

**Alternative misurate e scartate in v0.3.0** (metriche rapide del corpus M10 durante lo sviluppo, perdita di
sforzo −5 / −8 / −12 dB e residui omni 40 / 80 / 25 cm): normalizzare anche il livello (omni 2,8 / 7,1 /
6,9 dB contro 1,4 / 5,0 / 6,0 con la sola inclinazione); nessuna soglia sulla banda alta (omni 25 cm
6,0 dB); soglia a 8 dB (toglieva i frame più scuri della voce più piana, cioè l'indizio stesso: perdita
fino al 46 %); medie più corte senza normalizzazione (7 / 11 / 14 %: più veloci ma più rumorose). **Scelta**: perdita 3 / 10 / 3 %
(solo inclinazione) e 5 / 4 / 3 % (con il pitch), contro 15 / 7 / 15 % e 23 / 4 / 7 % della v0.2.1, con i
residui di distanza invariati sul cardioide e migliori sull'omni.

**Su voci vere** (VocalSet, 100 coppie *pp* → *forte* di 20 cantanti, script
`run_vocalset_effort.py`): l'inclinazione sale di 0,62 dB per dB di livello (mediana; stesso segno
nel 95 % delle coppie), tre volte la pendenza che il motore vedeva sul corpus sintetico (0,2): sulle
voci vere l'indizio è più forte di quanto la taratura sintetica supponga. H1–H2 scende con lo sforzo
ma con lo stesso segno solo nel 71 % dei casi, ed è falsato dall'effetto di prossimità dei cardioidi:
non usato. Il pitch delle note tenute non cambia fra *pp* e *forte* (−0,01 semitoni): nel canto non è
un indizio, come già previsto (spento nel modo Singing).

### 12.9 Voci vere: cause, tarature e verifiche (v0.3.1)
**Punto di partenza.** La v0.3.0, tarata sulla voce sintetica, su 20 cantanti veri (note lunghe)
recuperava solo il 37 % di un calo di solo livello (27 % nei modi da parlato), pur proteggendo lo sforzo
vero (4 % annullato). La scomposizione dalla telemetria, cantante per cantante: senza guardia il motore
recuperava il 71 %, con la guardia il deficit visto calava dal 98 % al 70 %. Non era quindi il peso
$w$, ma il riferimento che scendeva a ogni falso indizio.
**Metodo.** Banco di sviluppo con 406 casi: VocalSet (note lunghe, scale, arpeggi, canzoni), vocadito,
PTDB-TUG e il corpus sintetico di M10; ogni caso è una parte vicina seguita da un solo cambiamento
(calo di livello, allontanamento con stanza, sforzo minore vero o simulato). Gli ingressi del motore,
registrati una volta dal processore vero, rigirano in millisecondi: ogni variante si misura su tutti i
casi. Costanti scelte sui parlanti di indice pari (metà **A**), controllate su quelli di indice dispari
(metà **B**); le cause principali sono diventate test unitari che falliscono sulla v0.3.0. Il banco non è
nel repository; la misura ripetibile, con il renderer vero, è M12.
**Ablazione** (media pesata dei gruppi: *recupero* dei cali di livello e di distanza, *sforzo annullato*,
guadagno falso nella parte vicina):

| variante | recupero A / B | sforzo annullato A / B | guadagno falso A / B |
|---|---|---|---|
| v0.3.0 | 51 / 53 % | 13 / 15 % | 0,19 / 0,36 dB |
| **v0.3.1** | **67 / 69 %** | **9 / 9 %** | **0,14 / 0,02 dB** |
| senza livello atteso dalla melodia | 68 / 67 % | 15 / 14 % | 0,36 / 0,54 dB |
| riferimenti mossi dall'evidenza veloce | 59 / 62 % | 7 / 8 % | 0,10 / 0,01 dB |
| protezione $w = 1 - \mathrm{guard}\cdot\varepsilon$ (v0.3.0) | 70 / 71 % | 16 / 17 % | 0,16 / 0,02 dB |
| inclinazione della v0.3.0 | 68 / 69 % | 14 / 12 % | 0,12 / 0,02 dB |
| senza normalizzazione per vocale | 61 / 66 % | 9 / 8 % | 0,12 / 0,01 dB |
| scarti di vocale imparati anche lontano dal riferimento | 69 / 71 % | 11 / 13 % | 0,14 / 0,02 dB |
| margine con il solo pavimento di frase | 66 / 68 % | 9 / 9 % | 0,13 / 0,02 dB |
| $k_e$ = 0,2 / 0,3 / 0,5 (metà B) | 61 / 66 / 71 % | 6 / 7 / 11 % | — |

*Provati e scartati*: l'indizio di pitch accanto alla melodia (nessuna differenza fuori dal rumore); il
riavvio delle medie quando il livello salta (reazione più rapida, ma più sforzo annullato: 70 / 71 % di
recupero e 11 %); un integratore di prove con saturazione al posto delle medie
esponenziali (stesso compromesso); lo scarto delle osservazioni limitate dal rumore (inutile, con il
rumore misurato bene); aggiungere all'inclinazione la banda bassa (AUC 0,883 contro 0,876, falsata dalla
prossimità dei cardioidi).
**Risultati.** M12 (`Analysis/Reports/M12_REPORT.md`) confronta la v0.3.0 e la v0.3.1 con il renderer vero.
`run_vocalset_guard.py` (20 cantanti, note lunghe, Distance 100 %, Effort Guard 75 %): un calo di solo
livello è recuperato al 71 % nel modo Singing e al 72 % nel modo Studio (37 % e 27 % in v0.3.0), uno
sforzo minore vero è annullato allo 0 % in entrambi (4 % e 3 %). Il resto non recuperato viene dalla
zona morta (sei cantanti hanno un calo di meno di 7 dB), dal guadagno massimo di 12 dB (otto lo
superano) e dai primi secondi di reazione.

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

## 14. Breath — controllo dei respiri (v0.3)
Abbassa i respiri udibili fino alla profondità Breath (0–20 dB) e lascia stare parlato, sillabe deboli
e consonanti. Indizi relativi al parlante (RESEARCH §5: respiri 16–29 dB sotto il parlato, 200–600 ms,
aperiodici, di solito nelle pause; aspirazione delle occlusive 7–13 dB sotto la vocale per 30–60 ms;
/s/ e /ʃ/ dominate dalla banda sopra 3 kHz):
$$\ell = \mathbb 1_{ref}\;S(L_v - L_{st};\,6,12)\;S(L_{st} - L_{fl};\,4,10)\;\big(1 - S(p;\,0{,}35,0{,}65)\big)\;S(V - H;\,-10,-4)\;(1 - c_P)\;S(t_v;\,0{,}02,0{,}06)\;(1 - g)$$
con $L_{st}$ livello a 30 ms, $L_v$ livello dei nuclei vocalici del parlante (§12, 2 s di nuclei),
$L_{fl}$ pavimento di rumore, $p$ periodicità YIN, $V - H$ bilanciamento corpo/acuti, $c_P$ confidenza
delle plosive, $t_v$ tempo dall'ultimo frame periodico (non un /h/ attaccato a una vocale). **Attaccato**
(v0.4): $g = 1$ per tutta la durata di un evento (prodotto dei primi sei fattori > 0,3, 30 ms di tenuta) che
comincia **senza pausa** dall'ultima vocale; pausa = bande veloci del corpo e degli acuti entrambe entro 3 dB
dal pavimento, vocale = frame periodico entro 20 dB dal livello delle vocali. È una fricativa attaccata
(/f/ o /h/ lunga dentro una parola), non un respiro. (Primo tentativo: 40 ms dalla fine della vocale; la
periodicità YIN e il livello a 30 ms durano oltre una pausa di 50 ms e ogni respiro risultava attaccato.)
Sul corpus: fricative lunghe −0,5…−1,0 → 0,0 dB a Breath 12 dB, respiri invariati; parlato vero (5 parlanti
PTDB-TUG): fotogrammi di voce abbassati oltre 1 dB dal 9,7–15,7 % allo 0,2–1,6 %. Durata:
$run$ cresce mentre $\ell > 0{,}5$ e cala quattro volte più in fretta;
$d = S(run;\,0{,}04,0{,}08)\,(1 - S(run;\,0{,}9,1{,}3))$ (più corto è una consonante, più lungo un
sussurro o un rumore). Domanda $= \mathrm{Breath}\cdot\ell\cdot d$, attacco 10 ms, rilascio 40 ms; passa
per la stessa media a tenuta $\mathcal H_D$ delle riduzioni (§13): con il lookahead è in posizione quando
il respiro arriva all'uscita. Applicata dopo il leveler (che nei passaggi di basso livello tiene il
guadagno) ed esatta ad Amount 0.
*Tarature trovate misurando* (corpus etichettato): il livello di frase legge ~5 dB sotto le vocali, per
cui i respiri più forti sembravano parlato; il riferimento è diventato il livello dei nuclei e la finestra
$S(\cdot;\,6,12)$ (i respiri 16–29 dB sotto la potenza delle vocali stanno 11–24 dB sotto questo
riferimento, che è una media in dB); durata minima e tempo dall'ultima voce più corti (prima l'attacco
sfumato dei respiri restava quasi tutto fuori). Un respiro fatto di rumore a banda stretta (un fischio)
legge periodico e resta com'è: il rivelatore sbaglia dalla parte di non toccare.

## 15. Room Reduction — riduzione del riverbero tardivo (v0.3)
Fa suonare meno "lontana" una voce che il motore I ha già riportato al livello giusto. Modello
statistico del riverbero tardivo (Lebart, Boucher & Denbigh 2001): risposta della stanza come rumore a
decadimento esponenziale $h(t) = b(t)e^{-\delta t}$, $\delta = 3\ln 10/T_{60}$; la coda dopo $T_l$ è la
coda del segnale sentito $T_l$ prima:
$$\lambda_{late}(k,l) = e^{-2\delta T_l}\,\lambda_y(k, l - N_l),\qquad G = \max\!\big(G_{min},\ 1 - \lambda_{late}/\lambda_y\big),\qquad G_{min} = 10^{-18\,a/20}$$
$\lambda_y$ = spettro di potenza lisciato (10 ms, media dei canali), $T_l$ = 64 ms (sopra il limite di
50 ms di C50/D50, ISO 3382-1: le prime riflessioni restano), $a$ = Room × Amount. Contro il "rumore
musicale": rapporto fra stime lisciate in frequenza (5 bin), guadagno lisciato in frequenza (3 bin) e
nel tempo (10 ms) con salita immediata sugli attacchi (+6 dB sulla media del bin); il minimo dopo il
lisciamento, così $a = 0$ dà esattamente 1. STFT WOLA (radice di Hann, 75 %), N = 512 a 44,1/48 kHz,
1024 a 88,2/96, 2048 a 176,4/192 (circa 11 ms): latenza N, **assorbita dal lookahead** (lo stadio legge
l'ingresso N campioni prima del percorso audio e la sua uscita torna allineata). Disponibile con
LOOKAHEAD ≥ 20 ms; l'analisi (rivelatori, motori) resta sul segnale originale; le componenti dei
tagli split-band sono ricostruite sul segnale ridotto; ingresso e uscita in dissolvenza di 20 ms.
Il modello suppone un segnale dominato dal riverbero e abbassa un po' anche il suono stazionario
diretto: $1 - e^{-2\delta T_l}$, cioè −0,5 / −2,3 / −4,6 dB a $T_{60}$ = 0,3 / 0,6 / 1,0 s (misurato
−0,47 / −2,22 / −4,39 dB); il leveler a valle ne recupera il livello medio.
**Stima cieca del $T_{60}$**: banda 300 Hz–4 kHz, energia in frame di 10 ms, pavimento per minimum
statistics, decadimenti liberi (cadute che non risalgono più di 3 dB), regressione da −5 a −25 dB sotto
l'inizio fino a pavimento + 7 dB (≥ 6 frame, ≥ 80 ms, ≥ 6 dB, residuo ≤ 1,5 dB), evidenza di stanza
asciutta dalle cadute rapide fino al pavimento, 25° percentile degli ultimi 24 decadimenti (un suono
può spegnersi più lentamente della stanza, non più in fretta), lisciatura logaritmica, 0,15–2 s.
**Decadimenti a due pendenze** (v0.3, trovato misurando): con il parlante vicino la voce diretta cade di
colpo a ogni fine di frase e la coda della stanza segue molto più in basso; la stima leggeva la caduta
diretta e scendeva a 0,15 s per una stanza da 0,45 s, così a 80 cm la riduzione non faceva quasi
nulla. La parte bassa della caduta (da 15 dB sotto l'inizio a pavimento + 6 dB) è ora regredita a parte
e, se implica un $T_{60}$ più lungo di 1,5 volte, è quella della stanza: con rapporto diretto/riverbero
+12 / +20 dB la stima sbaglia di −3 / −2 % (prima crollava).

## 16. Consegna: loudness, target e true peak (v0.3)
**Misuratore** (ITU-R BS.1770-4 / EBU R128): pesatura K con i due biquad progettati per ogni frequenza
di campionamento dai parametri analogici di libebur128 (a 48 kHz riproducono la tabella della norma
entro 1e-15), $L = -0{,}691 + 10\log_{10}\sum_i z_i$ (pesi di canale 1; un file mono a −19 LUFS suona
come uno stereo a −16, AES TD1004); momentaneo 400 ms e breve termine 3 s ogni 100 ms; integrato su
blocchi di 400 ms ogni 100 ms con soglia assoluta −70 LUFS e relativa −10 LU, tramite istogramma a
0,01 LU che conserva conteggi ed energie (programmi di qualsiasi durata, errore < 0,01 LU); LRA (EBU
Tech 3342) dai valori a breve termine, soglia relativa −20 LU, 95° − 10° percentile; true peak con
interpolatore 4× (seno finestrato di Kaiser, β 6, 16 tap per fase, filtro di Nyquist) secondo la regola
dei fattori della norma. Casi EBU Tech 3341 1–5 entro ±0,1 LU, Tech 3342 esatti.
**Target**: misura la loudness BS.1770 del segnale *prima* del guadagno su una finestra mobile con
oblio (τ 20 s, istogramma a 0,1 LU, stesso gating), e porta il guadagno a $\mathrm{target} - L$ (±24 dB)
a non più di 3 dB/s in salita e 6 dB/s in discesa, solo mentre la voce è attiva (nelle pause e nei
respiri il guadagno resta fermo e il rumore non si gonfia). Prima versione: media della potenza
pesata sulla sola voce attiva, a 0,8–0,9 LU dalla misura BS.1770 per via del gating diverso (misurato).
**Anello chiuso sul limitatore (v0.4, §16.4)**: la stessa loudness scorrevole, su una finestra corta (τ 3 s),
è misurata sul segnale che entra nel limitatore true peak ($L_{in}$) e su quello che ne esce ($L_{out}$);
$D = \mathrm{clamp}(L_{in} - L_{out},\ 0,\ 4)$ dB è la loudness che il limitatore toglie, restituita al guadagno:
$g^* = \mathrm{target} - L + D$. Senza limitatore (o senza target) $D = 0$ e il guadagno è quello ad anello
aperto. Un primo tentativo con la finestra di 20 s superava il target di 0,6 LU sul canto: la finestra
ricordava la limitazione pesante dei primi secondi (guadagno ancora alto) e teneva su il guadagno. Errore
massimo misurato a −14 / −16 LUFS: da 1,06 a 0,20 LU (M11); −23 LUFS invariato.
**Limitatore true peak**: rivelatore 4× a ogni frequenza di campionamento con vertice della parabola
sui massimi locali (mai sotto la griglia che un misuratore legge) e una guardia vicino a Nyquist (filtro
a campana modulato a fs/2: l'interpolatore corto non rappresenta il contenuto oltre 0,40 fs; costa un
po' di riduzione in più solo su toni forti sopra 0,36 fs); riduzione = $\max(0, TP_{dB} - \mathrm{ceiling})$,
massimo scorrevole su 2 × 8 campioni e media a tenuta su 1,5 ms (piena riduzione su tutto l'intervallo
di interpolazione quando il picco arriva), rilascio 80 ms; latenza 28 + W + 8 campioni (108 a 48 kHz,
2,25 ms) riportata all'host; passaggio esatto (bit per bit) mentre non riduce. Lo stadio è l'ultimo
prima del bypass, che resta l'ingresso ritardato della stessa latenza.

## 17. Ascolto e chiave esterna (v0.4)
### 17.1 Delta
Uscita $= y - \delta\,g_m\,u$ con $y$ elaborato (dopo target e true peak), $u$ ingresso ritardato della
stessa latenza (il segnale di bypass), $g_m$ il guadagno di MATCH (1 se spento) e $\delta$ una rampa lineare di
20 ms verso 0 o 1. Spento: identità esatta.
### 17.2 Bypass a loudness pareggiata (MATCH)
Potenze pesate K di $y$ e di $u$ (filtri propri), medie esponenziali τ 3 s aggiornate solo durante la voce
(fase attiva, non basso livello); $g_m = \mathrm{clamp}(\sqrt{\bar P_y/\bar P_u},\ -24,\ +24\ \mathrm{dB})$ applicato
dopo 0,5 s di voce misurata (peso $1 - e^{-1/6}$), con una costante di 0,1 s; spento, $g_m$ torna a 1 e viene
fissato a 1 esatto sotto $10^{-9}$. Il bypass suona $g_m\,u$.
### 17.3 Chiave esterna
Con EXT KEY e un segnale sulla side-chain (bus opzionale mono o stereo), il rivelatore del leveler e quello dei
picchi leggono la chiave $k$ al suo livello, attraverso lo stesso passa-alto del sidechain, senza le maschere
degli eventi e senza i guadagni pre (sillabe, distanza), che appartengono alla voce: $P_{lev} = \overline{HP(k)^2}$,
picco $= \max|HP(k)|$. Il limitatore di sicurezza resta sul picco della voce (protegge l'uscita). Sillabe,
distanza, respiri, de-ess e plosive seguono la voce. Senza chiave: il percorso è quello di sempre, bit per bit.

### 17.4 Annulla, ripeti e A/B (lato plugin)
`EditHistory`: un passo = un'azione conclusa (gesto di un controllo dell'editor, oppure un'azione composta
racchiusa fra beginAction/endAction: preset, modo, APPLY RECOMMENDED, cambio A/B); per ogni parametro toccato
salva valore prima e dopo, così annulla e ripeti toccano solo quei parametri. Esclusi: bypass, delta, match;
l'automazione del DAW (nessun gesto) e l'adattamento di AUTO (contesto ignorato). A/B: due insiemi completi dei
parametri di suono; lookahead, true peak e chiave esterna sono comuni; il cambio è un passo annullabile; lo
slot inattivo è salvato nella sessione (per ID, valori in chiaro).

## 18. Loudness intelligente (v0.5)
Un solo guadagno, in fondo alla catena, porta ogni frase alla stessa loudness e l'insieme al target. Con LOUDNESS a 0 %
lo stadio non gira e il percorso è quello della 0.4.1, bit per bit. La domanda a cui risponde ogni 10 ms è una sola:
*quello che la voce chiede vale più di quello che si sentirebbe del movimento?*

### 18.1 La loudness dell'orecchio: energia per varietà dello spettro
Potenze pesate K $E_b$ in otto bande larghe tre bande critiche (bordi 20 / 300 / 630 / 1080 / 1720 / 2700 / 4400 / 7700 /
15500 Hz), finestra di Hann di circa 21 ms, ogni 10 ms:
$$l = -0{,}691 + 30\log_{10}\sum_b E_b^{1/3} = L_K + 20\log_{10} D,\qquad D = \Big(\sum_b p_b^{1/3}\Big)^{3/2},\quad p_b = E_b/\textstyle\sum E$$
$L_K$ è il livello pesato K (quello di un misuratore BS.1770), $D$ il numero di bande che suonano davvero: è il numero di
Hill di ordine 1/3, il cui logaritmo è l'entropia di Rényi dello spettro. Una banda sola: $D = 1$, $l = L_K$. La stessa
energia sparsa su più bande è più forte, come per l'orecchio (compressione dell'eccitazione con esponente vicino a 0,3 per
banda). Un guadagno di $g$ dB sposta $l$ di $g$ dB esatti: ciò che se ne ricava non dipende dalla manopola d'ingresso.
Verifica contro un modello di tipo Zwicker (implementazione propria dopo ISO 532-1, **non certificata**: 0,93 / 3,49 / 13,97
sone a 40 / 60 / 80 dB invece di 1 / 4 / 16), sulle frasi di 31 riprese vere, scarto rms dentro una ripresa: $L_K$ 1,18 dB,
$l$ 0,41 dB (a 70 dB SPL; 1,29 → 0,50 a 60 dB, 1,20 → 0,38 a 80 dB). Otto bande larghe fanno meglio delle 24 critiche
(0,68 dB): una banda larga sta al posto della diffusione dell'eccitazione. Implementazione: `Loudness/EarLoudness.h`.

### 18.2 La legge d'attrito (ripresa intera)
La traiettoria migliore del guadagno $g_t$ minimizza
$$S[g] = \sum_t w_t\,\varphi(l_t + g_t - l^*) + p_t\,|g_t - g_{t-1}|,\qquad \varphi'(e) = \min(10^{e/10}, 8) - 1$$
con $w_t$ la quota di voce (§18.3) e $p_t$ il prezzo di un dB di movimento in quel momento (§18.4). $\varphi$ è convessa: il troppo
forte pesa più del troppo piano, con un tetto. La derivata del costo ottimo in funzione del guadagno è una **forza** $F$
sull'asse dei guadagni:
$$F \leftarrow \mathrm{clip}(F, -p_t, +p_t) + w_t\big(\min(10^{(l_t + g - l^*)/10}, 8) - 1\big)$$
e basta sapere dove attraversa $-p$ e $+p$: i limiti $[\underline g, \overline g]$. Il guadagno si trova tornando indietro dallo zero
dell'ultima forza, $g_t = \mathrm{clamp}(g_{t+1};\ \text{limiti di } F_t \text{ al prezzo } p_{t+1})$: è il minimo esatto di $S$ per prezzi
qualsiasi (programmazione dinamica della variazione totale, Johnson 2013). Verificato contro la forza bruta (12 problemi su
12, e nel test `the backward pass is the exact optimum`). $F$ sta su una griglia di 0,25 dB da −36 a +36 dB con attraversamenti
interpolati. `Loudness/FrictionLaw.h`. Serve la ripresa intera: dal vivo il futuro non c'è, e vale §18.6.
**Che cosa c'è di nuovo e che cosa no.** La matematica è nota (variazione totale, programmazione dinamica, filtro di Kalman);
nella letteratura letta (RESEARCH §12) non abbiamo trovato questa applicazione a un guadagno audio, con ogni
movimento pagato per quanto si sentirebbe in quell'istante, né la loudness scritta come energia per entropia dello spettro.
Non averlo trovato non prova che non esista.

### 18.3 Quanta voce c'è
$$\pi = S(l - U;\ -22,\ -9)$$
con $U$ la loudness abituale della voce (media in sone, $N = 10^{0{,}03\,l}$, pesata con $\pi$ stessa, 40 s di memoria) e $S$ lo
smoothstep. Contano solo i tratti in cui il motore sente voce senza pop e senza respiro; un tratto con altezza chiara è
voce anche quando, dopo una frase forte, sembra un respiro. Nessun evento, segmento o classe: funzioni continue.

### 18.4 Il prezzo: quanto si sentirebbe
$$p = \kappa\,a,\qquad a = \max\Big(0{,}06,\ \frac{S(l - U;\ -31,\ -13)}{\sqrt{1 + 0{,}26\,\sigma^2/1{,}3^2}}\Big)$$
$\sigma^2$ = varianza della loudness negli ultimi 140 ms; 1,3 dB la variazione appena percepibile in un suono fermo; 0,26 la quota
di moto proprio della voce che nasconde un gradino (soglia di rivelazione di una modulazione di circa 1 dB). Sulla ripresa
letta $\kappa$ = 1,6 (secondi di errore del 100 % di potenza per dB); dal vivo la stessa $a$ dà la larghezza di un corridoio (§18.6). Un
movimento costa tutto dentro una vocale tenuta, quasi niente mentre la voce attacca o sotto un suono molto più debole.
Costanti scelte su metà di 31 riprese vere, verificate sull'altra metà. `Loudness/LoudnessModel.h`.

### 18.5 Guardia del rumore
Dove nessuno parla, il guadagno aggiunto $G$ viene ripreso quel tanto che serve perché lo sfondo $n$ (minimo su 8 s + 4 dB) esca
al massimo a $\max(n,\ V_{out} - 50)$ dB: dov'era nella registrazione, oppure 50 dB sotto la voce. Mai più di $G$: la guardia
non può rendere niente più piano di com'era registrato. Agisce per livello, non per eventi: piena fino a 3 dB sopra lo
sfondo, nulla 6 dB più su e sempre nulla da 22 dB sotto la voce in su; non prima di 0,10 s dall'ultimo suono entro 18 dB dalla
voce, piena dopo 0,25 s; 40 ms per scendere, 4 ms per risalire. Misurato su 19 riprese con sfondo udibile e 12 dB di
guadagno, da 0,2 s dopo la voce: 5,3 dei 7,0 dB richiesti, la voce perde 0,01 dB. `Loudness/NoiseGuard.h`.

### 18.6 Dal vivo: una credenza e un corridoio
Il livello di una frase appena cominciata non si legge, si indovina: dopo 0,2 s di vocali entro 3,8 dB, dopo 2 s entro 1,8, e la
frase prima dice poco (correlazione 0,24). Il motore tiene quindi una **credenza** $b$ (di quanti dB questa frase è più forte del
solito) con il suo **dubbio** $P$, in un filtro di Kalman per un livello che torna verso il solito: piano mentre si canta, in
fretta nelle pause.
$$b \leftarrow b\,e^{-r\,dt},\quad P \leftarrow \Sigma + (P - \Sigma)e^{-2r\,dt},\quad r = 0{,}4\,\pi + 3{,}5\,(1 - \pi)\ \mathrm{s^{-1}}$$
$$K = \frac{P}{P + 8/(\pi\,dt)},\quad b \leftarrow b + K\,e,\quad P \leftarrow (1 - K)P,\quad e = \frac{10^{0{,}03(l - U - b)} - 1}{0{,}03\ln 10}$$
$e$ è l'errore in sone, riportato in dB: $b$ è la loudness media della frase, non quella dei suoi buchi. $\Sigma$, quanto le frasi di
questa voce distano fra loro, si impara dalla voce stessa (parte da 3 dB; media di $b^2 + P$, 20 s): una voce che tiene il livello
viene seguita appena, una che non lo tiene sì. Nessuna ricerca di inizio o fine frase: tutto è funzione continua di $\pi$.
Il guadagno voluto è
$$g^* = r_0 + c - \mathrm{LOUDNESS}\cdot b$$
e quello vero ci va solo quanto deve: resta dentro $g^* \pm 1{,}5\,a$ dB, con $a$ la percepibilità di §18.4. Largo mentre un movimento si
sentirebbe, chiuso quando non si sente. $r_0$ (**riposo**) è 0 senza target, altrimenti target $- L + D$ ($L$ loudness BS.1770
scorrevole dello stesso segnale, $D$ quello che il limitatore toglie, 3 s): frase e consegna sono **una** decisione e **un** guadagno,
calcolato dal segnale che lo precede; niente si misura dopo di esso e solo il limitatore lo segue. $c$ (±4 dB) è meno la
variazione di potenza che il guadagno di frase ha prodotto fin lì sulla voce: così la loudness dell'insieme non si sposta.
LOUDNESS è la parte di ogni differenza che viene tolta: 50 % la dimezza (vale anche per la ripresa letta). Una frase si alza solo
quanto permette il suo sfondo. Finché non c'è mezzo secondo di voce il guadagno resta quello di partenza: 0 dB, oppure quello di
riposo dell'ultima volta con lo stesso target (salvato con la sessione); poi va al suo posto in un colpo solo, nel primo momento
in cui si sente poco. `Loudness/PhraseBelief.h`, `Loudness/SmartLoudness.h`.

**Provato e scartato.** La prima versione dal vivo usava la legge d'attrito con il solo passato (minimo garantito entro
$1 + 2\,p_{max}/p_{min}$ volte quello che conosce il futuro). Sopra un compressore rendeva le voci *meno* uniformi: su 24 riprese
la loudness di 400 ms variava del 5–11 % in più, in una le frasi si allontanavano di 2,7 dB, perché ogni frase riceveva la correzione
di quella prima. Con la credenza, a parità di materiale: metà del movimento, nessuna ripresa peggiora le frasi di più di
0,2 dB. Una stima diretta di $\Sigma$ e un filtro a due memorie (passaggi lunghi e frase) non facevano meglio.

### 18.7 Che cosa si misura
`run_m14_loudness.py` → `Analysis/Reports/M14_REPORT.md`: 12 riprese vere, primi 45 s, modo Studio.

Con target −16 LUFS e true peak:

| | dislivello fra le frasi (mediana / media) | prima frase, errore | loudness finale (mediana, errore massimo) | sfondo contro la voce |
|---|---|---|---|---|
| 0.4.1 | 4,59 / 4,71 dB | 8,7 dB | −16,07, 3,22 LU | +1,1 dB |
| LOUDNESS 100 %, dal vivo | 2,30 / 2,49 dB | 4,9 dB | −15,94, 2,29 LU | −2,7 dB |
| READ TAKE, LOUDNESS 0 % | 2,49 / 2,66 dB | 1,9 dB | −15,99, 0,17 LU | +0,8 dB |
| READ TAKE, LOUDNESS 50 % | 1,69 / 1,78 dB | 1,3 dB | −15,98, 0,20 LU | −1,7 dB |
| READ TAKE, LOUDNESS 100 % | 0,90 / 0,93 dB | 0,5 dB | −15,99, 0,17 LU | −1,5 dB |

Nelle vocali il guadagno della ripresa letta non si muove affatto (0 dB/min; 42 nella 0.4.1). Senza target, dal vivo, da 5 s in poi, cioè solo l'effetto sulle
frasi: modo Studio 2,59 → 2,37 dB (finestre di 400 ms 3,71 → 3,61), più vicine in 12 riprese su 12; un compressore più deciso 1,58 → 1,45 dB (2,62 → 2,62),
più vicine in 8, più lontane in nessuna.

Dal vivo il limite non è la legge ma l'informazione: quello che si guadagna è poco quando un compressore ha già fatto la sua
parte, e molto di più arriva dal livello giusto fin dalle prime parole. Con la ripresa letta l'informazione c'è tutta. La misura del
dislivello usa la stessa loudness $l$ che la legge pareggia: una parte del vantaggio sta nella misura. Mancano prove d'ascolto.

## 19. READ TAKE (v0.5)
### 19.1 La lettura
Mentre l'host suona, il thread audio manda ogni 10 ms una riga (livelli, tono, altezza, vocale, sfondo; loudness, potenza e
picco davanti al guadagno di consegna) sulla **linea del tempo dell'host**, attraverso una coda senza lock. Una seconda lettura
sostituisce solo dove passa. Il calcolo gira in un thread a parte e il risultato (`TakePlan`) passa al thread audio con uno
scambio di puntatore; il thread audio dichiara quale piano tiene prima di usarlo, e nessun piano viene cancellato mentre è
tenuto. Le righe si salvano compresse con la sessione. Cambiare LOUDNESS, target, DISTANCE, soglia, ratio, ginocchio o guadagni rifà
il calcolo senza un'altra lettura: la curva statica del leveler corregge ciò che era stato misurato con altri valori.

### 19.2 Distanza
Il modello è quello dal vivo (§12) con medie su passaggi interi invece che sull'ultimo secondo. I passaggi escono dalla legge
d'attrito applicata al livello delle vocali (prezzo 5,0): dove la soluzione è piatta c'è un passaggio. Il riferimento è la media dei
passaggi non chiaramente sotto di esso; il tono di ogni vocale si confronta con il suo tono abituale, su almeno 3 s di vocali
(presi anche dai passaggi vicini allo stesso livello). Un guadagno solo per passaggio, con gli stessi margini sullo sfondo.
360 casi del materiale M12: calo di distanza recuperato 72 / 78 % (le due metà), piano voluto disfatto 1 / 1 %, guadagno a vuoto
0,06 dB; dal vivo circa 70 %, 2,5 %, 0,11 dB. Nel parlato, a 1 s dal cambio, 105 % contro 24 % dal vivo. Nelle canzoni con testo un
po' meno che dal vivo (75 contro 84 %).

### 19.3 Consegna
La legge d'attrito sulla ripresa intera (§18.2, minimo esatto), moltiplicata per LOUDNESS, poi una costante sola che porta il
totale al target attraverso un modello del limitatore (riduzione immediata, rilascio 80 ms), trovata per bisezione. Senza
LOUDNESS resta la sola costante: il target è giusto dal primo campione.

### 19.4 Da dove riparte il motore
Ogni 0,5 s il piano conserva ciò che i motori avevano imparato un poco più avanti (sfondo, livello di frase, sillabe, voce): se
si preme play a metà ripresa il leveler e le sillabe non ricominciano da zero.

### 19.5 È lo stesso audio?
Il livello d'ingresso di ogni 10 ms si confronta con quello letto (una differenza costante è ammessa: la clip può essere stata
alzata). Quattro tick lontani più di 4 dB tolgono la fiducia: tornano i guadagni dal vivo, che riprendono da dov'era il piano,
con un passaggio di 30 ms. Fuori dai tratti letti, o con USE TAKE spento, vale lo stesso.

## 20. L'assistente che ascolta 15 secondi (v0.5)
Non applica regole: prova regolazioni sul motore vero, misura che cosa ha fatto ognuna e propone le migliori. Deterministico, senza
reti. `Assistant/Assistant.h`, `Assistant/VoiceCapture.h`; lato plug-in `Utilities/AssistantController.h`.

### 20.1 Ascolto
Il thread audio tiene l'ingresso così com'è mentre c'è voce, 15 s in memoria già allocata; le pause oltre 0,7 s restano fuori e niente viene
prima della prima voce. Poi la registrazione passa due volte nel motore: la prima per far assestare i rivelatori, la seconda per
leggerli. Ne escono, ogni 10 ms, loudness (§18.1), percepibilità di un movimento (§18.4), voce, sfondo; e la diagnosi: distanza fra le
frasi, sfondo, respiri, pop, sibilanti, voce lontana, T60, clipping.

### 20.2 Che cosa si misura di ogni prova
Ogni prova è un passaggio intero del motore sulla registrazione, presa in cerchio (gli ultimi 4 s prima, per arrivare assestati).
- **Uniformità** $s$: deviazione standard, in dB, della loudness di finestre di 400 ms (media in sone) con almeno metà di voce.
- **Pompaggio** $u$: gradini di guadagno percepiti di per sé, al secondo di voce. Un guadagno che scende dopo che la voce è salita, di meno di quanto è
  salita, riduce solo il contrasto e non si sente come movimento; conta il resto:
$$u = \frac{1}{T_{voce}}\sum_t a_t\,\frac{\max(0,\ |\Delta g_t| - 0{,}8\,\Delta l_t)}{3\cdot 1{,}3\ \mathrm{dB}}$$
  con $\Delta g$ la variazione su 30 ms, $\Delta l$ la più grande variazione opposta della voce negli ultimi 100 ms e $a$ la percepibilità. I respiri abbassati
  apposta non contano.
- **Sfondo** $h$: di quanto si è avvicinato alla voce, solo per la parte che arriva sopra −50 dB dalla voce.
- **Cresta** $c$: 95° percentile dei massimi di 50 ms meno la loudness. **Riduzione** $r$: media sulla voce.

### 20.3 Tre giudici, tre ricette, una quantità
$$J = s^2 + p_u\,u + p_h\,h^2 + p_r\,r + p_c\,c$$

| | $p_u$ | $p_h$ | $p_r$ | $p_c$ | ricetta: ratio, sillabe, picchi, LOUDNESS, tempi |
|---|---|---|---|---|---|
| **Natural** | 6 | 0,40 | 0,50 | 0 | 4 · 0 % · +14 dB · 70 % · ×1,4 |
| **Even** | 3 | 0,15 | 0,10 | 0 | 4,5 · 30 % · +13 dB · 100 % · ×1 |
| **Forward** | 2 | 0,10 | 0 | 0,8 | 4,5 · 35 % · +8 dB · 100 % · ×0,7 |

I pesi sono una **[SCELTA]**: nessuna prova d'ascolto li sostiene. Le ricette vengono da 40 regolazioni sparse su otto controlli, provate su 12 voci (i primi
15 s e, a parte, il resto della ripresa) e riassunte da superfici lisce. Da lì la scoperta che ha dato forma alla ricerca: ciò che una voce ha
di suo, e che si ritrova nel resto della ripresa, è **quanto** comprimere (pendenza del costo lungo la riduzione: r = 0,56–0,67 fra le due
parti); la profondità sulle sillabe no (r ≈ 0), la soglia dei picchi quasi mai. Cercare tutto insieme su 15 s sceglie rumore: una ricerca su otto
controlli non batteva una regolazione uguale per tutti. Quindi per ogni giudice si provano sei quantità (riduzione del 90° percentile
del livello, da cui la soglia), si prende il minimo $q$ della parabola che meglio passa per i costi, e si va
$$q^* = q_0 + f\,(q - q_0),\qquad f = 0{,}25\ /\ 0{,}6\ /\ 0{,}7$$
con $q_0$ la quantità che va bene alla maggior parte delle voci (2,5 / 5,2 / 6,6 dB): quindici secondi sono pochi, e un po' di prudenza paga. $f$ viene
dal costo pagato sul resto delle riprese di 27 voci: per *Even* e *Forward* la via di mezzo costa meno sia di $q$ sia di $q_0$ (9,07 contro 9,14 e 9,29;
16,57 contro 16,61 e 16,94), per *Natural* conviene restare vicini a $q_0$. Il guadagno possibile è piccolo comunque: chi conoscesse già il resto della
ripresa pagherebbe 8,5 e 15,8, perché attorno al minimo il costo è quasi piatto. Attack e release sono quelli del modo, scalati: le misure non ne dicono niente.
De-ess, pop, filtro del sidechain e distanza seguono le regole di AUTO (§9) sulla diagnosi; i respiri si abbassano di più quanto più ferma è la mano.

### 20.4 Proposte
Le tre regolazioni finite, arrotondate come le scriverebbe una persona, si misurano ancora una volta: i numeri sulle carte sono i loro. Una proposta che
non batte la voce intatta davanti al proprio giudice non si fa; una uguale a un'altra nemmeno. Il guadagno d'uscita porta ognuna alla
loudness che l'utente ha adesso, tranne con AUTO GAIN o con un target, che ci pensano da sé. Latenza, true peak, target, modo, Room, Character e
controlli di dettaglio non si toccano.

### 20.5 Esame
Sedici voci mai usate per costruirlo (altri cantanti e altre canzoni, altri parlanti, due persone che parlano normale, piano e forte): 15 s all'assistente, le
misure sui 20 s che non ha sentito (`zygote_assistant_exam`, `M14_REPORT.md`).

| | proposte fatte | uniformità $s$ | pompaggio $u$ | costo $J$ del suo giudice | AUTO, stesso giudice | quantità comune | voce intatta |
|---|---|---|---|---|---|---|---|
| voce intatta | – | 3,70 dB | 0 | – | – | – | – |
| AUTO | – | 2,31 dB | 0,51 /s | – | – | – | – |
| **Natural** | 12 di 16 | 2,64 dB | 0,32 /s | 12,46 | 14,15 | 12,20 | 14,57 |
| **Even** | 14 di 16 | 2,12 dB | 0,70 /s | 8,96 | 8,98 | 9,06 | 14,57 |
| **Forward** | 16 di 16 | 1,81 dB | 0,95 /s | 17,46 | 18,26 | 17,86 | 26,45 |

Come leggerlo: ciò che trova in 15 s regge sul resto della ripresa; *Natural* e *Forward* stanno meglio delle regole di AUTO, *Even* alla pari; adattare la quantità alla
voce guadagna poco in media (e niente per *Natural*). I giudici sono gli stessi che scelgono: l'esame dice che la scelta si trasferisce, non che suoni meglio.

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

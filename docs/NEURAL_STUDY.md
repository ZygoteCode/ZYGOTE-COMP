# ZYGOTE COMP — Dove l'intelligenza artificiale ha senso: studio

> 26 dicembre 2026 · **solo carta**: nessuna rete scritta o addestrata, plug-in invariato. I numeri di ZYGOTE COMP vengono dai
> rapporti già fatti (M10–M13), salvo dove è scritto altro. Ciò che è una stima è chiamato stima. Fonti in fondo (§12). Gli appunti
> completi delle sei ricerche restano sul computer del proprietario, fuori dal repository.

## 1. In breve

**Ha senso in pochi posti, e in uno solo cambia il plug-in: capire chi ha mosso il livello, il microfono o la voce.**

Quando una voce si abbassa, ZYGOTE deve sapere se la persona si è allontanata (va rialzata) o se ha scelto di dirlo piano (va
lasciata stare). Oggi decide con regole scritte a mano: sono lente e, sul parlato vero, sembrano sbagliare spesso (§2.1). Una rete
piccola può giudicare **dal solo timbro** quanto forte stava parlando la voce. Il resto è una sottrazione, e la fa il DSP.

| | Idea | Quanto resta da guadagnare | Training | Verdetto |
|---|---|---|---|---|
| 1 | **Microfono o voce** (§3): la rete dice quanto forte stava parlando la voce | chi parla piano apposta viene spesso rialzato; un calo di 6 dB è recuperato al 40–56 %; metà del recupero arriva dopo circa 3 s | una rete dal vivo e una da studio | **Sì: è il motivo per farlo** |
| 2 | **READ TAKE** (§3.7): la ripresa si ascolta una volta, poi il guadagno è giusto dalla prima sillaba | dopo 1 s il motore ha dato il 9 % del guadagno, dopo 3 s il 43 % | nessuno in più | **Sì**: la matematica vale anche senza rete |
| 3 | **Stanza** (§4.1): la rete che ZYGOTE REPAIR ha già | coda −3…−10 dB, contro −13…−30 dei prodotti con IA | nessuno: è già addestrata | **Sì, facoltativa**, dopo una misura |
| 4 | **Assistente che prova** (§5): ascolta 15 s e prova decine di impostazioni sul motore vero | sconosciuto: AUTO non è mai stato confrontato con il meglio possibile | nessuno | **Sì, dopo la 1** |
| 5 | **Orecchie** (§4.2): respiri, pop, vocali | piccolo sui respiri, sconosciuto sui pop veri | uscite in più della stessa rete | **Insieme alla 1** |
| 6 | **Chi parla** (§4.3): un riferimento per ogni persona | 0,5–3,5 dB di guadagno falso con due voci su un microfono | un'uscita in più | **Più avanti**: serve a pochi |
| – | Rete che comprime, che sceglie threshold e ratio, limiter, loudness, latenza, CPU… (§6) | niente di misurabile, o già risolto con la matematica | – | **No** |

**Per chi lo usa** diventano due cursori che nessun prodotto misurato ha: **Microfono** (quanto togliere dei movimenti) e **Voce**
(quanto tenere dell'interpretazione). Con le reti spente il plug-in resta quello di oggi, bit per bit.

## 2. Dove il motore sbaglia oggi

| Che cosa | ZYGOTE COMP 0.4.0 | Prodotti misurati (M13) | Una rete può aiutare? |
|---|---|---|---|
| Calo di livello di 10 dB, recuperato | parlato 84 %, canzoni 84 %, dilettanti 56 % | 52–78 % | **sì** |
| Calo di 6 dB | parlato 40 %, canzoni 56 % | – | **sì** |
| Tempo per metà del recupero, parlato | circa 3 s | – | **sì** |
| Canto più piano per scelta, da lasciare | annullato allo 0–8 % (M12), fino al 41 % con la taratura di M13 | 60–83 % | poco: già il migliore |
| **Parlato più piano per scelta** | **da rimisurare: §2.1** | – | **sì, è il caso peggiore** |
| Due persone, un microfono | 0,5–3,5 dB di guadagno falso | – | sì, più avanti |
| Stanza: coda tolta | 3–10 dB, senza avvicinarsi al suono diretto | con IA: 13–30 dB, e ci si avvicinano | **sì: la rete c'è già** |
| Respiri a 12 dB, latenza zero | −6,7…−9,0 dB, consonanti entro 0,1 dB | alla pari del migliore, che ha 200 ms | poco |
| Sillabe, dispersione | 1,62 dB | 1,49–1,58 dB | no: un decimo di dB |
| Loudness di consegna | errore fino a 0,20 LU | alla pari | no: è un anello chiuso |
| Rumore e distorsione | −141 dB | i due migliori −148 dB | no: è aritmetica |
| CPU | la più alta | più bassa | no: una rete ne aggiunge |

### 2.1 Una misura di oggi, provvisoria, che cambia le priorità

M12 dice che nel parlato lo sforzo viene annullato allo 0–5 %. **Quello sforzo però era simulato**, perché mancavano registrazioni
della stessa persona che parla piano e forte: il limite era scritto nel rapporto e nel README. Ora ci sono: AVID, 50 persone che
leggono le stesse frasi piano, normale, forte e fortissimo, con il microfono fermo. Prima prova con il motore di oggi (Distance 100 %,
Effort Guard 75 %, modo Studio, come in M12) su cinque persone. La prova su tutte e 50 è stata fermata: sul computer era in corso un
training, e questo doveva essere uno studio sulla carta.

| Parlato vero, cinque persone | Calo | Quanto il motore rialza: mediana (media) |
|---|---|---|
| normale → piano, **da lasciare** | 7,8 dB | **84 %** (52 %) |
| forte → piano, da lasciare | 15,3 dB | 23 % (30 %) |
| forte → normale, da lasciare | 7,0 dB | 1 % (17 %) |
| la voce normale abbassata di 7,8 dB, da recuperare | 7,8 dB | 96 % (85 %) |

Tre persone su cinque, quando abbassano la voce per scelta, vengono riportate su quasi come se si fossero allontanate; le altre due no.
**Cinque persone non fanno una cifra, fanno un allarme**: la misura su 50 è il primo passo del piano (§10). Causa probabile, da
verificare: la simulazione scuriva la voce come dice la media dei libri, e le persone vere non lo fanno tutte. Dal canto lo sapevamo già:
con la misura della 0.3.0, un cantante su quattro perde al massimo 0,17 dB di acuti per decibel, contro 0,49 di media.

## 3. L'idea centrale: separare il microfono dalla voce

### 3.1 La domanda giusta

Il livello che arriva al motore è la somma, in decibel, di due cose:

$$L(t)=V(t)+A(t)$$

- $V$, la **voce**: quanto forte è uscita dalla bocca. Sforzo, melodia, vocale, accento.
- $A$, il **percorso**: distanza, prossimità, angolo, stanza, manopola del preamplificatore.

Il motore misura $L$. Se conoscesse $V$ saprebbe tutto: ridarebbe solo ciò che ha tolto il percorso, $G=A_{\text{rif}}-A$, e
l'interpretazione resterebbe intatta.

**La distanza non si stima: non funziona.** Le reti che provano a dire, da un solo microfono, quanto è lontano chi parla sbagliano di
circa 1,3 m in stanze mai sentite, e su registrazioni vere la risposta non ha quasi relazione con la verità (correlazione 0,01–0,18: dire
sempre la media è meglio) (Neri 2024 e 2026). Anche il rapporto fra suono diretto e riverbero si stima con 3–4 dB di errore (ACE 2016,
Bryan 2020).

**La voce invece si stima.** Portando ogni frase allo stesso picco, così che il livello non si veda, su persone mai sentite si ritrova il
livello vero con 1,8 dB di errore medio da una frase di 3–7 parole (AVID 2024), 1,4 dB rms da 2 s con una rete molto grande (Le Tellier
2026), 3,2 dB da una sola vocale isolata (Liénard e Barras 2013). È ciò che fa l'orecchio: una voce lontana ci sembra lontana, non
debole, e ci riesce anche quando sbaglia la distanza (Zahorik e Wightman 2001). Da una sola vocale chi ascolta separa sforzo e distanza; da un
sussurro no (Eriksson e Traunmüller 2002).

**Attenzione a che cosa valgono quei numeri**: voce parlata, asciutta, microfono fermo. Nessuno ha pubblicato la stessa prova con stanze e distanze che
cambiano, né un errore in decibel per il canto. È la prima cosa da misurare (§10, passo 1).

**La fisica dà segni opposti.** Se la voce si fa più piano di 10 dB, i bassi scendono di circa 5 e la zona fra 1,5 e 3 kHz di circa 15. Se chi parla si
allontana di 10 dB, tutte le bande scendono uguali, e con un microfono direzionale i bassi scendono *di più*. Nella ricerca non ho trovato nessun lavoro
pubblicato che li separi con una rete: i controlli di livello neurali esistenti portano tutto alla stessa loudness.

**Tre testimoni.** Quando il livello scende:

1. il **timbro** dice se la voce si è ammorbidita (perde acuti);
2. i **bassi** dicono se un microfono direzionale si è allontanato (perde la prossimità);
3. la **coda a fine frase** dice chi si è mosso: se parli piano la coda della stanza scende con te, se ti allontani resta quasi dov'era (in una
   sala, circa 1 dB in meno per ogni raddoppio della distanza).

Oggi il motore ascolta bene solo il primo. Con i primi due soli, la precisione sulla distanza è
$\sigma_d^2=(\sigma_2^2+k^2\sigma_1^2)/(k+\pi)^2$, dove $\sigma_1$ e $\sigma_2$ sono quanto ballano livello e timbro da una sillaba all'altra, $k$ quanto quella
voce scurisce per decibel e $\pi$ quanto pesa la prossimità: con chi non scurisce, su un microfono omni, il denominatore va a zero e **nessuna rete può
rispondere**. Il terzo testimone non dipende da $k$: aiuta proprio
quelle persone, quando la stanza si sente.

### 3.2 Il motore lo fa già, a mano

Oggi $V$ è approssimato con tre pezzi: una retta (tanti dB per semitono di melodia), 25 celle di vocali, una soglia sull'inclinazione fra
3 e 8 kHz ([DSP_MATHEMATICS §12](DSP_MATHEMATICS.md)). In tutto fanno una funzione, $E[V\mid\text{timbro, altezza}]$, con 27 numeri
imparati e una decina scelti a mano. **La rete è la stessa funzione**, con tutto lo spettro al posto di una banda e con il contesto al
posto di una media di un secondo. Per questo si innesta senza rifare il motore.

C'è anche un gradino intermedio, senza rete. Quando una voce sale di livello, ogni banda sale su una retta: circa 0,5 dB per dB in basso, 1,5 fra 1,5
e 3 kHz; con le rette di quella persona lo spettro si prevede entro 2–3 dB (Nordenberg e Sundberg 2004). Un **modello lineare in forma chiusa** su
tutte le bande è quindi il primo concorrente della rete, e può darsi che basti (§10). Dice anche qualcosa sul motore di oggi: la banda che ascolta, 3–8 kHz, per il
parlato forse non è la migliore, perché sopra i 5 kHz circa il rapporto con lo sforzo si rovescia (Monson 2012). Il modello lineare sceglie le bande da solo.

### 3.3 La rete non vede il livello

Ogni 10 ms la rete riceve la **forma** del suono, mai la sua forza. Con $P_b$ la potenza nella banda $b$ (40 bande, 60 Hz–16 kHz):

$$s_b=10\log_{10}P_b-L,\qquad s_b-\bar s_b,\qquad L-L_{0{,}3\,\mathrm s},\qquad F_0,\ \text{periodicità}$$

cioè: il timbro di adesso; quanto è diverso dal timbro solito di questa persona ($\bar s_b$, media lenta sulle vocali); a che punto della
sillaba siamo; la nota. Risponde con quanto forte stava parlando la voce, e con il suo dubbio:

$$V(t)\sim\mathrm{Logistica}(\mu_t,\sigma_t)$$

**Proposizione 1 (la manopola non la inganna).** Se l'ingresso cambia di un guadagno costante $g$, la risposta della rete non cambia e il
percorso stimato cambia esattamente di $g$. *Dimostrazione*: ogni ingresso è una differenza di livelli, $g$ si semplifica; quindi $A=L-V$
cresce di $g$. ∎ Vale per qualunque peso, anche prima del training. La stessa costruzione è già in ZYGOTE GATE, misurata: +30 dB in
ingresso, errore 5·10⁻⁶.

**Perché nasconderglielo.** Se vedesse il livello, la soluzione più facile sarebbe un misuratore di livello: soddisfa perfettamente la regola
«se il microfono si allontana di $d$ rispondi $d$» e non ha capito niente. Tutto il difficile sta nello sforzo, e lì deve guardare.

### 3.4 L'etichetta è gratis

In una registrazione fatta a distanza fissa il percorso è costante, quindi $L=V+\text{costante}$: **il livello della registrazione
originale è già la risposta giusta**, senza che nessuno la scriva. Si rovina poi la copia che la rete ascolta, muovendo il microfono con la
fisica:

$$P_b^{\text{udito}}(t)=\Big(\frac{r_0}{r(t)}\Big)^{2}\Big(1+\frac{f_c(t)^2}{f_b^2}\Big)E_b\,P_b(t)+\kappa\,R_b(t)+N_b(t),\qquad f_c=\frac{c}{4\pi r}$$

campo diretto che cala con la distanza, prossimità del cardioide, microfono $E_b$; la stanza $R_b$, che **non** dipende dalla distanza ma
dalla voce; il rumore $N_b$, che non dipende da niente. Le stanze $R_b$ si calcolano **una volta sola, sull'audio**, con risposte misurate, e
si tengono come numeri: così riflessioni e fluttuazioni sono quelle vere. Alla rete si chiede sempre lo stesso $V$: impara a ignorare il
percorso.

Ogni registrazione porta con sé una costante $k$ che nessuno conosce; si toglie come farà il motore, con la media di ciò che si è sentito
fin lì. L'errore si misura con il **CRPS**, che per una logistica ha forma chiusa ed è in decibel:

$$\mathrm{CRPS}(\mu,\sigma;V)=\sigma\big(z-2\ln\Phi(z)-1\big),\qquad z=\frac{V-\mu-k}{\sigma},\quad \Phi(z)=\frac1{1+e^{-z}}$$

Valgono come etichette solo registrazioni mai compresse né montate: dove qualcuno ha già livellato la voce, il livello mente (§7).

### 3.5 Effort Guard diventa una probabilità

Sia $D=A_{\text{rif}}-A$ quanto il percorso ha tolto. Il motore non lo conosce, ma ne conosce la distribuzione. Il guadagno è

$$\boxed{\,G=\max\big(0,\ Q_{1-g}(D)\big)\,}\qquad g=\text{Effort Guard},\ \ Q_p=\text{quantile}$$

**Proposizione 2 (che cosa promette la manopola).** Con Effort Guard al 75 % la probabilità di rialzare la voce più di quanto il percorso le
ha tolto è al massimo il 25 %; al 95 %, il 5 %. *Dimostrazione*: $P(D<Q_{1-g})=1-g$, e dove il quantile è negativo non si rialza. ∎ È anche la scelta che costa meno quando rialzare troppo pesa
$g/(1-g)$ volte più che rialzare poco: tre volte al 75 %, diciannove al 95 %.

**Proposizione 3 (un solo training per ogni posizione).** Il CRPS è due volte l'integrale, su tutti i quantili, del costo di quel quantile:
$\mathrm{CRPS}=2\int_0^1\rho_\tau(V-Q_\tau)\,d\tau$ (Gneiting e Ranjan 2011). Chi lo rende minimo ha imparato la risposta giusta per **ogni**
posizione della manopola insieme. ∎

La promessa vale se le probabilità sono tarate: si controlla su persone mai sentite (§3.9).

### 3.6 Un filtro esatto mette insieme le prove

La gente si sposta poche volte al minuto, la voce cambia a ogni sillaba. Questo lo dice la fisica, non la rete: il percorso è uno stato che
sta fermo, scivola piano o salta. Su una griglia di mezzo decibel (da −30 a +12 dB, 85 caselle), **una prova per sillaba**:

$$p_k(a)\ \propto\ \underbrace{\mathrm{logistica}\big(L_k-a;\ \mu_k,\sigma_k\big)}_{\text{la rete}}\ \cdot\ \underbrace{\Big[(1-\lambda)\,(p_{k-1}*w)(a)+\lambda\,u(a)\Big]}_{\text{la fisica: fermo, scivola }(w),\text{ salta }(\lambda)}$$

Nessuna approssimazione: 85 caselle da aggiornare tre o quattro volte al secondo, e i quantili si leggono dalla somma progressiva. Una prova
per sillaba e non cento al secondo, perché cento istanti della stessa vocale non sono cento prove: è un errore già pagato in ZYGOTE TUNE.

### 3.7 Dal vivo e in studio, la stessa formula

- **Dal vivo**: solo in avanti. Latenza zero, perché la rete muove un guadagno e non tocca l'audio.
- **READ TAKE**: la ripresa si riproduce una volta, il plug-in la ricorda (circa 1 MB per una canzone di quattro minuti) e rifà lo stesso conto
  **avanti e indietro**. Ogni istante conosce anche ciò che viene dopo: il guadagno è giusto dalla prima sillaba e cambia nel momento in cui la
  persona si è mossa. In riproduzione la latenza resta zero. Se la traccia viene montata di nuovo, il motore se ne accorge e in quel punto
  torna dal vivo. È lo schema di READ TAKE di ZYGOTE TUNE.

In studio c'è un vantaggio in più: si può scegliere **dove** muovere il guadagno. Spostarlo costa poco nelle pause e molto dentro una vocale, quindi la
traiettoria migliore è la soluzione di un problema convesso, che si risolve in tempo lineare:

$$\min_g\ \sum_t w_t\,(g_t-G_t)^2+\sum_t\lambda_t\,|g_{t+1}-g_t|+\frac{\mu}{2}\sum_t(g_{t+1}-g_t)^2$$

$G_t$ è il guadagno voluto, $w_t$ la sua certezza (zero nelle pause), $\lambda_t$ il prezzo di un movimento, alto nelle vocali e basso nelle pause. È
la stessa matematica con cui si stabilizza un video. Non ripara un giudizio sbagliato: se una frase piano è letta come lontana, viene
rialzata tutta, molto dolcemente. Il valore resta nella rete, o nel modello lineare.

### 3.8 Quanto in fretta ci si può accorgere, al massimo

Il motore di oggi è lento perché media: aspetta che vocali e accenti si compensino. C'è un limite matematico a quanto si può fare di meglio, ed
è noto: chi cerca un salto di $\Delta$ decibel in misure che ballano di $\sigma$, e accetta un falso allarme ogni $\gamma$ sillabe, ha bisogno in
media di

$$n\approx\frac{\ln\gamma}{\Delta^2/2\sigma^2}\ \text{sillabe}$$

(Lorden 1971; errori gaussiani e indipendenti fra una sillaba e l'altra: è una stima di massima). Con un falso allarme ogni 10 000 sillabe,
circa 50 minuti di parlato, e 3,5 sillabe al secondo:

| Che cosa resta non spiegato, per sillaba ($\sigma$) | salto di 10 dB | salto di 6 dB | salto di 4 dB |
|---|---|---|---|
| 4,5 dB | 1,1 s | 3,0 s | 6,7 s |
| **3,2 dB**: il miglior dato pubblicato, vocali isolate, senza sapere chi parla | **0,5 s** | **1,5 s** | **3,4 s** |
| 2,4 dB | 0,3 s | 0,8 s | 1,9 s |

Oggi servono circa 3 s per *metà* di un calo di 10 dB, e un calo di 6 dB non si recupera mai del tutto. Il margine c'è ed è grande. Sotto i
4 dB invece nessuna rete potrà essere insieme veloce e sicura: lì deve lavorare il leveler, come oggi.

**È quindi un numero solo a dire se la rete vale**: $\sigma$, cioè quanto resta delle variazioni di livello di una voce mai sentita dopo aver
tolto ciò che il timbro spiega. Si misura **prima** di scrivere una rete, con una regressione in forma chiusa (§10, passo 1).

### 3.9 Quando la rete non sa

- **Il dubbio si traduce da solo in prudenza.** Se $\sigma$ è grande il quantile scende e il guadagno va a zero: davanti a un sussurro strano, a
  uno strumento, a una telefonata, il motore non fa niente. È la risposta giusta.
- **I limiti restano del DSP**: Max Gain, margine sul rumore di fondo, guadagno fermo nelle pause. La rete non li può scavalcare.
- **Le probabilità si controllano.** Su persone mai sentite, con Guard al 75 %, i rialzi eccessivi devono essere un quarto e non di più; se non
  torna, una retta li corregge (come in ZYGOTE DEESS).
- **Una garanzia onesta si conta in persone, non in frasi.** 59 persone mai sentite e nessun fallimento vogliono dire, con il 95 % di sicurezza,
  che il motore fallisce con meno di una persona su venti ($0{,}95^{59}=0{,}049$), se chi lo userà somiglia a chi è stato provato.
- **Classic resta.** Un selettore *Engine*: **Classic** (il motore di oggi, identico al bit, zero reti, zero CPU in più), **Neural** (dal vivo),
  **Studio** (READ TAKE). Le sessioni salvate si aprono con Classic.

### 3.10 Che cosa è noto e che cosa è nostro

| Pezzo | Stato |
|---|---|
| Stimare il livello della voce dal timbro, con il livello registrato come etichetta e una costante ignota per ogni registrazione | **noto**: Bous e Roebel 2022, canto, per cambiare il livello di una voce trasformata |
| Insegnare con spostamenti noti, senza etichette | **noto** per altezza, tempo e tonalità (SPICE 2019, PESTO 2023, STONE 2024) |
| Usare quel livello atteso per separare distanza e interpretazione, e comandarci un guadagno vocale | non trovato altrove |
| La coda della stanza come testimone fra sforzo e distanza | nota per l'orecchio (Zahorik e Wightman 2001); in un processore vocale: non trovata |
| Rete come misura dentro un filtro a stati fisici | **noto**: robotica e battito musicale 2016, eco 2022; nuovo solo l'uso su un compressore |
| Guadagno di un compressore come inferenza bayesiana | **noto**: van de Laar e de Vries 2016, apparecchi acustici |
| CRPS uguale a tutti i quantili insieme | **identità nota** (2011); *Effort Guard come quantile*: non trovato altrove |
| Garanzia statistica contata in persone | **noto** nei pezzi (controllo conforme, 2022–2024); non trovato su un guadagno audio |
| Traiettoria ottima del guadagno su tutta la ripresa (§3.7) | **matematica nota** (2009–2017), **nota nel video** (2011); con certezze e prezzi legati a ciò che si sente, per una voce: non trovato |
| Cercare le impostazioni facendo girare il processore vero (§5) | **noto**: ST-ITO 2024; non trovato un giudice fatto di danni misurati con le etichette di una rete |

«Non trovato» vuol dire che una ricerca di un giorno non l'ha trovato, non che non esista. **La novità sta nell'insieme e nell'uso, non nei mattoni**: così va
scritto anche nel README, se ci si arriva.

## 4. Le altre reti che hanno senso

### 4.1 Stanza: la rete c'è già

Il nostro soppressore toglie 3–10 dB di coda ma non si avvicina al suono diretto. La ricerca dice perché: il suo modello (Lebart 2001) vale solo
quando il microfono è **oltre** la distanza critica, e chi canta a 8 cm è sempre dentro (Habets 2007). Due strade.

**a) Matematica, da fare comunque.** Il modello generalizzato di Habets aggiunge un numero, il rapporto fra riflessioni e suono diretto, e vale
anche da vicino. Adattandolo banda per banda, in sei stanze misurate la coda tolta passa da 6,8 a 8,6 dB e il PESQ da +0,16 a +0,24 (Zhang 2021). Nessuna
rete.

**b) La rete di ZYGOTE REPAIR.** Stesso proprietario, stessa licenza, già addestrata, già in C++, con numeri veri su voci e stanze mai sentite
(24 registrazioni, differenza dall'ingresso):

| De-Reverb di REPAIR 0.2.1 | Latenza | Errore | PESQ | ESTOI |
|---|---|---|---|---|
| Live | **5,3 ms** (il nostro di oggi: 10,7) | +3,3 dB | +0,89 | +0,094 |
| Balanced | 32 ms | +4,6 dB | +1,23 | +0,116 |

Si porterebbe Live dentro *Room*, spento di serie. **Nessun training.** Il prezzo è la CPU: 1,4 miliardi di moltiplicazioni al secondo; Balanced, che ne
fa 1,6, costa dal 6 all'11 % di un core. Per un plug-in che è già il più pesante va misurato prima di decidere. L'alternativa a costo zero: chi ha una stanza
difficile mette REPAIR prima di COMP.

**Che cosa non fare**: una rete piccola che stima meglio la coda e la passa al nostro soppressore. È stato provato: l'errore sulla coda quasi si dimezza (da
5,9 a 3,3 dB) e il risultato migliora di 0,3 dB (Kodrasi e Bourlard 2018). Se la rete di REPAIR costasse troppo, la strada giusta è una rete piccola (50–100 mila
pesi) che dà **direttamente i guadagni** di una trentina di bande: a parità di rete e di dati rende quasi il doppio (PESQ +0,23 contro +0,13: Wang 2021). Quella
però andrebbe addestrata.

**Attenzione al canto**: nove programmi di pulizia della voce vanno peggio sul canto che sul parlato in 22 confronti su 27; aggiungere canto al training corregge gran parte del
problema (SingVERSE 2025). La rete di REPAIR il canto l'ha sentito, ma una nota tenuta può sempre sembrare una coda: serve una prova apposta.

**Che cosa aspettarsi all'orecchio**: su 600 registrazioni vere una rete di soli guadagni passa da 3,05 a 3,37–3,39 di voto; sul canto da 2,96 a 3,16 (Valin
2022). Si sente, non è un miracolo.

**A latenza zero no.** Un filtro a guadagni senza ritardo scuote le armoniche: in GATE, con guadagni *perfetti*, l'errore resta solo 8–10 dB sotto la voce; con
1,3 ms di ritardo sta 20 dB sotto.

### 4.2 Orecchie: respiri, pop, vocali

La rete del §3 deve già sapere dove sono le vocali. Con uscite in più dice anche: respiro, pop, sibilante, attacco. Oggi ognuno è un prodotto di soglie scritte
a mano.

- **Respiri**: margine piccolo. A latenza zero −6,7…−9,0 dB, con 40 ms di anticipo −7,9…−10,2: anche un orecchio perfetto varrebbe 1–2 dB. Fa eccezione il
  respiro che fischia (−3,7 invece di −6,7 dB).
- **Pop**: margine sconosciuto. Non ci sono pop veri etichettati, quindi nessuno sa quanti ne perdiamo.
- **Vocali**: qui sta il valore. Ogni motore di COMP lavora sui nuclei delle sillabe: trovarli meglio migliora tutto.

Costa poco: REPAIR riconosce i respiri con 6 305 pesi.

### 4.3 Chi parla

Con due persone su un microfono il motore ha un riferimento solo, e il guadagno passa dall'una all'altra (0,5–3,5 dB). Abbiamo già provato a distinguerle dall'altezza: non
basta. Una rete le distingue, ma non subito: con mezzo secondo di voce sbaglia il 9–19 % delle volte, con un secondo il 4–7 %, con due il 2–3 %, e sono reti da 6–10 milioni di
pesi, almeno quaranta volte la nostra (FineSpeaker 2026). In più chi grida sembra un altro: gli errori triplicano (López-Espejo 2023), proprio nel caso che ci interessa.

Quindi non nella prima versione. Quando servirà: due-quattro riferimenti, decisione a frase e non a sillaba, e finché non si sa chi parla vale il guadagno più basso. Serve a podcast
e interviste con un microfono solo.

## 5. L'assistente: provare, non indovinare

### 5.1 Come fanno gli altri

| Prodotto | Ascolta | Che cosa fa, da manuali e recensioni |
|---|---|---|
| iZotope Nectar e Neutron | la traccia, o un ciclo da 20 s | soglia del compressore secondo il livello misurato, intensità scelta dall'utente; il bersaglio dichiarato è il timbro, non la dinamica |
| sonible smart:comp | circa 10 s (versione 2) | la versione 3 non dà una risposta ma una mappa di impostazioni adatte a quel suono |
| Antares Vocal Compressor | 5 s | una proposta da accettare |
| Techivation | circa 4 s, la parte più forte | un valore, o 12 proposte da mescolare a orecchio |

Nessuno pubblica una prova contro regole semplici. **La scienza dice perché**:

- sul parlato vero un metodo imparato sbaglia la loudness quanto una regola da due righe (2,4 e 2,4; livello efficace 5,2 contro 5,8: DeepAFx-ST 2022);
- le impostazioni dei professionisti differiscono poco proprio nel compressore, molto di più in riverbero e brillantezza (365 voci: in media 3,5:1 e −22 dB,
  DiffVox 2025);
- quando ascoltano le persone, una rete che predice i valori è arrivata ultima due volte: una volta peggio di nessun effetto (16,2 contro 39,1 su 100, 16 ascoltatori:
  LLM2Fx-Tools 2025), una volta senza differenza significativa (Yu 2025);
- non esiste *la* risposta giusta: sulla stessa voce i missaggi di una raccolta aperta differiscono di 14–22 dB di soglia (conto fatto a mano su 25 missaggi).

Una rete che indovina threshold e ratio aggiungerebbe quindi una moda, non qualità. **No.** E un assistente serio non dà una risposta: ne dà tre.

### 5.2 Come faremmo noi

ZYGOTE è deterministico e corre molto più veloce del tempo reale: con le impostazioni di serie 15 s di voce costano circa 0,6 s di un core (2 980 cicli per
campione stereo, conto su 3,6 GHz). Quindi può fare ciò che gli altri non fanno: **provare davvero**.

1. **LISTEN.** Gli ultimi 30 s di voce sono sempre in memoria: si preme e parte subito, senza dover ricantare.
2. **Diagnosi in chiaro**, con i numeri: «ti sei allontanato 4 volte, fino a −9 dB», «respiri 14 dB sotto la voce», «3 pop al minuto», «stanza 0,5 s».
3. **Ricerca.** Si parte dalla proposta di AUTO e si provano 16–64 impostazioni lì intorno, sul motore vero, in sottofondo: da 10 a 40 s di un core. Di più serve a poco: in una
   prova d'ascolto con 28 persone il voto passa da 3,30 con una proposta sola a 3,47 con la migliore di 16 e a 3,57 con la migliore di 512 (2612.07092, dicembre 2026).
   Vince quella che dà l'uniformità chiesta con meno danni:

$$\theta^\star=\arg\min_\theta\ \sum_k w_k\,\varphi_k(\theta)\qquad\text{con uniformità}(\theta)=\text{quella chiesta}$$

   I danni $\varphi_k$ sono quelli di M13: respiri e pause alzati, guadagno che balla dentro le sillabe, consonanti cambiate, interpretazione schiacciata. Per
   misurarli su una voce qualsiasi servono le etichette: le mettono le orecchie del §4.2. **La rete ascolta, il motore prova, la misura decide.**
4. **Controprova.** Si cerca su metà del brano e si accetta solo ciò che migliora anche l'altra metà. Se niente è chiaramente meglio, l'assistente lo dice e non
   tocca nulla.
5. **Tre proposte** a pari loudness: *Natural*, *Even*, *Forward*. A/B e MATCH ci sono già.
6. Stessa registrazione, stessa risposta, sempre.

**I pesi $w_k$ sono gusto**, e il gusto non si trova in un archivio: si parte dai nostri, poi si imparano da 100–150 confronti alla cieca del proprietario (sei
numeri, modello di Bradley e Terry). È l'unico punto del progetto in cui l'orecchio entra nella formula.

**La trappola nota**: chi cerca il massimo di un giudice trova i difetti del giudice. Per questo il giudice è fatto di misure fisiche e non di una rete: quelle
pubblicate sentono male proprio la compressione (correlazione con la soglia 0,68, contro 0,93–0,96 per riverbero, distorsione ed EQ: ST-ITO 2024).

**La prima domanda, prima di costruirlo**: quanto è lontano AUTO dalla migliore di 64 impostazioni? Se è vicino, l'assistente non serve, e si scrive così.

## 6. Dove non metterla

| Idea | Perché no |
|---|---|
| Rete che comprime da sola, o che imita un LA-2A o un 1176 | non colma nessuna misura in cui siamo dietro, toglie senso ai comandi, costa CPU; e copiare prodotti altrui è fuori dalle regole del progetto |
| Rete che sceglie threshold e ratio | §5.1 |
| Predire la sillaba per avere il lookahead gratis | il tetto è misurato: il guadagno dentro la sillaba balla di 0,3–0,6 dB a latenza zero e di 0,1 con 20 ms di anticipo. Mezzo decibel non vale una rete (in DEESS sì: lì contavano i primi 10 ms) |
| Limiter, true peak, loudness | la formula è esatta; errore massimo 0,20 LU |
| Latenza | è già zero |
| THD+N (−141 contro −148 dB) e CPU | una rete aggiunge calcolo. Servono aritmetica e un'analisi a passo più lento |
| De-esser neurale dentro COMP | c'è ZYGOTE DEESS |
| Assistente a parole («rendila più calda») | i lavori pubblicati fanno EQ e riverbero, nessuno la compressione (Text2FX, LLM2Fx) |
| Rete per l'altezza della voce | YIN basta: l'altezza serve solo a correggere il livello atteso |
| Rete che continua a imparare sul computer dell'utente | la stessa sessione suonerebbe diversa domani |

Più avanti, forse: la loudness percepita (Moore e Glasberg) calcolata da una rete minuscola, per livellare come sente l'orecchio e non con il filtro K. Esiste già
con meno di 0,5 phon di errore (Schlittenlacher 2020), ma prima bisogna dimostrare che sulla voce la differenza si sente.

## 7. Dati

**Per partire non serve scaricare niente.** Quasi tutto è già su questo computer, raccolto da ZYGOTE GATE e REPAIR, senza licenze non commerciali:

| Raccolta | Quanto | Licenza | Livello (§3.4) | Orecchie, chi parla |
|---|---|---|---|---|
| **AVID**: le stesse frasi piano, normale, forte, fortissimo; microfono fermo a 5 cm | 9,1 h, 50 persone | CC BY 4.0 | **sì, la più preziosa** | sì |
| VCTK (sottoinsieme) e TSP: frasi da studio | 6,8 h, circa 120 persone | CC BY 4.0; tipo BSD | sì | sì |
| VocalSet: scale, arpeggi, note lunghe, brani, forte e piano | 6,3 h, 20 cantanti | CC BY 4.0 | sì | sì |
| LibriVox: 17 lingue, italiano compreso | 33,6 h, 510 lettori | pubblico dominio | **no**: MP3 già livellati dai volontari, il livello mente | sì |
| Respiri isolati | 665 | CC0 | – | sì |
| Stanze misurate, otto raccolte | 370 | CC BY 4.0, MIT | sì (come $R_b$) | sì |
| PTDB-TUG, vocadito | 20 parlanti; 40 canzoni | ODbL; CC BY 4.0 | **mai in training: solo esame** | solo esame |

Circa 22 ore di voci con un livello di cui fidarsi, in circa 200 persone. **È poco, ed è il rischio più grande** (§9).

**Aggiunte piccole e libere, da chiedere al proprietario solo se il passo 1 va bene** (in tutto circa 6,5 GB, tutte CC BY 4.0 salvo dove indicato):

| Raccolta | GB | A che cosa serve |
|---|---|---|
| VocalSet-Breath | 0,0005 | 215 respiri e 407 suoni che ci somigliano, segnati a mano su VocalSet, che abbiamo già: il primo esame dei respiri con etichette su voci vere |
| BERSt | 0,86 | 98 attori: la stessa frase detta e gridata, col telefono a quattro distanze |
| 3D-Speaker, parte di prova | 1,1 | 240 persone vere da 10 cm a 4 m, più apparecchi insieme; mandarino; licenza da chiarire: solo esame |
| Extreme Metal Vocals | 1,0 | 27 cantanti su un SM58, da 1 a 10 cm |
| BreathBase | 1,55 | 5 070 respiri di 20 persone |
| Bocca e 25 microfoni misurati fuori asse | 0,47 + 1,5 | la prova 15 del §9 |

**Che cosa manca, e nessuno pubblica gratis:**

- *La stessa voce che canta a più distanze misurate, da vicino.* Fra 5 e 50 cm non c'è niente di libero; il resto parte da mezzo metro o fa parlare un altoparlante.
- *Pop veri.* La raccolta giusta esiste (POCO: 66 persone a 5, 10 e 20 cm, con e senza filtro), ma i suoi termini non permettono di usarla.
- **La prova migliore sarebbe la voce del proprietario**: cinque minuti a 5 / 10 / 20 / 40 / 80 cm, normale e piano, con il suo microfono. È il caso d'uso vero, e nessun archivio ce l'ha.

## 8. Ricetta di training

### 8.1 La rete

| | Dal vivo | Studio |
|---|---|---|
| Forma | convoluzioni nel tempo, causali, dilatate; memoria circa 1,3 s | la stessa, centrata |
| Pesi | circa 100 000 | circa 200 000 |
| Passo | 10 ms | 10 ms |
| Costo nel plug-in | circa 10 milioni di moltiplicazioni al secondo, **meno di un centesimo** della rete Live di REPAIR | in sottofondo, una volta |
| Latenza aggiunta all'audio | 0 | 0 |

- **Nessuna ricorrenza.** La memoria lunga (chi è questa voce, dov'era il microfono) sta nelle medie e nel filtro del §3.6, che sono matematica esatta e non derivano. Una rete
  ricorrente dopo 90 s di suono continuo può peggiorare (Fast-ULCNet: da 16,0 a 13,6 dB), e una seduta dura ore. Nel pilota si prova comunque una variante con uno strato ricorrente leggero.
- **Piccola.** Su compiti vicini passare da 54 mila a 321 mila pesi vale mezzo punto (BC-ResNet: da 98,2 a 98,7 %). Meglio tante corse brevi di una rete piccola che una di una grande.
- **Bande larghe, non spettro fine.** Con lo spettro fine la stima del livello è migliore in casa (R² 0,91) e crolla in un'altra raccolta (0,47); con le bande mel passa da 0,82 a 0,71 (Le
  Tellier 2025). Si sceglie ciò che viaggia.
- Il motore C++ di DEESS per questa famiglia di reti c'è già, provato contro PyTorch.

### 8.2 Perché sarebbe veloce

- **Niente audio durante il training.** Tutte le voci, come 48 numeri ogni 10 ms a 16 bit, sono meno di 1 GB, circa 3 con tre stanze ciascuna: stanno nella memoria della scheda.
- **La fisica si fa sui numeri.** In potenza spostarsi è una moltiplicazione, il microfono è una moltiplicazione, stanza e rumore sono una somma (formula del §3.4). Ogni scena è nuova e
  costa millisecondi. L'errore che si trascura, il termine incrociato fra suoni sommati, ha media zero e vale 1–2 dB per banda e istante quando i due sono alla pari: si aggiunge a caso, con la
  sua ampiezza vera, e si controlla sull'audio (§9, prova 5).
- **Una passata, tutte le risposte**: livello, dubbio, respiri, pop, vocali, chi parla. Pesi fissi fra i compiti: i metodi per bilanciarli non battono la somma semplice (Kurin 2022).
- **Tasso che arriva a zero alla fine del tempo dato**: con un ventesimo dei passi si resta a 6 punti dal massimo, con un tasso costante a 16 (Budgeted Training 2020).
- **Medie dei pesi** tenute in più versioni e scelte alla fine; **due corse dalla stessa partenza** e la loro media, se è migliore (in TUNE lo era).

### 8.3 Quanto durerebbe

Conto a tavolino, da confermare con una prova generale di un minuto **prima** di chiedere l'ordine:

- un passo = 64 scene da 40 s; con 100 000 pesi sono circa 150 miliardi di operazioni, andata e ritorno;
- sulla stessa RTX 2060 i nostri training hanno reso fino a 4,4 mila miliardi di operazioni al secondo con programmi scritti apposta (GATE); con quelli comuni molto meno, e qui si conta su
  500 miliardi. Quindi **fra 0,1 e 0,3 s a passo**;
- 10 minuti = 2 000–6 000 passi = almeno 1 400 ore di scene, sessanta volte le ore di voce vera. Di più non servirebbe: il limite saranno le persone, non i minuti (in TUNE rifare il training non
  ha dato quasi niente).

| Parte | Minuti, stima |
|---|---|
| rete dal vivo | 8–10 |
| rete Studio | 8–10 |
| seconda corsa dalla stessa partenza, e media | 4–6 |
| caricamento, controlli, esportazione, esame | 4–5 |
| **In tutto** | **circa 25–30** |

Per confronto, sulla stessa scheda: DEESS 22 min 36 s, TUNE 31,6 minuti.

## 9. Gli errori già pagati, e quelli che si vedono già adesso

Gli altri plug-in ZYGOTE hanno già incontrato quasi tutti questi errori, spesso **durante o dopo** il training. Qui ognuno ha una prova da superare **prima**.

| # | Errore | Dove è successo | Prova prima di partire | Si parte se |
|---|---|---|---|---|
| 1 | **Il rumore fa la spia**: abbassando una registrazione per finta scende anche il suo fruscio, e la rete legge il fruscio invece del timbro | nuovo, visto adesso | regressione che riceve solo il rumore delle pause | non indovina niente (R² < 0,05) |
| 2 | La simulazione è più gentile del vero | COMP: sforzo finto 0–5 %, vero §2.1; GATE: sussurri calcolati | voci d'esame solo vere; simulato e vero a confronto, banda per banda | scarto mediano < 1,5 dB |
| 3 | L'etichetta mente: voci già compresse o montate, o cantanti che si muovono | qui: LibriVox; VocalSet da controllare | fuori dal compito «livello» ogni raccolta livellata; distanza ferma verificata a campione | elenco chiuso, scritto |
| 4 | Le stesse persone da due parti | GATE: 544 registrazioni; TUNE: 27 melodie | divisione per persona **e per raccolta** | zero in comune |
| 5 | Scorciatoie dei conti in bande; impronta del simulatore | nuovo | 200 scene calcolate in audio e in bande; anche le scene ferme passano dal simulatore | scarto medio < 0,5 dB sulle vocali |
| 6 | Il metro è rotto | GATE: una voce spenta prendeva voti perfetti | rete finta che sa la verità; rete finta muta; rete finta in ritardo di 50 ms | la prima vince, le altre perdono |
| 7 | Il tetto è più basso di quel che si crede | GATE: filtro a fase minima | il filtro del §3.6 con il $V$ vero | batte la 0.4.0 in ogni gruppo |
| 8 | Scene corte, poi peggiora dopo 6 s | REPAIR: da +2,0 a −1,4 dB | scene di 40 s; nell'esame un'ora di fila | nessuna deriva |
| 9 | Cento istanti contati come cento prove | TUNE | una prova per sillaba | probabilità tarate su voci mai sentite |
| 10 | Pause, tagli, silenzio digitale, 44,1 kHz | DEESS, GATE, REPAIR | tabella delle condizioni | nessun salto oltre 1 dB |
| 11 | La rete scelta dal voto sbagliato | DEESS: la media premiava la più rozza | si sceglie sul gruppo peggiore, non sulla media | regola scritta prima |
| 12 | Pesi buoni rimessi al lavoro a passo pieno | REPAIR: validazione da 0,225 a 0,252 | un decimo del passo | – |
| 13 | C++ diverso dal laboratorio | TUNE: due guasti nascosti da sei canzoni fisse | 300 registrazioni, semi diversi ogni volta | uguali entro 0,01 dB |
| 14 | I numeri dicono sì, l'orecchio no | VOICE | ascolto della rete **pilota**, prima del training vero | il proprietario dice sì |
| 15 | Fuori asse: girare la testa scurisce la voce come parlare piano | nuovo | bocca e microfoni misurati fuori asse nella simulazione | gruppo d'esame proprio |
| 16 | La risposta trapela da qualche altra parte | VOICE | movimenti del microfono scambiati fra registrazioni | la rete non impara niente |

**Quattro rischi che nessun controllo toglie:**

- **Il timbro non dice tutto.** C'è chi abbassa la voce senza scurirla. In una stanza asciutta, con un microfono omni, per il suono è *identico* ad allontanarsi: nessuna rete lo può
  distinguere. Il motore allora fa poco (§3.9), e non è un difetto.
- **Poche persone.** Le stime pubblicate perdono molto da una raccolta all'altra (§8.1). Se succede anche a noi, la rete resta fuori.
- **Un guadagno sbagliato e veloce è peggio di uno giusto e lento.** Si guadagna velocità solo dove la probabilità è tarata.
- **Nel canto oggi siamo già bravi.** Uno sforzo vero viene annullato allo 0–8 %: lì una rete che sbaglia di 3 dB su 10 farebbe peggio (30 %). Per questo servono il dubbio e
  la prudenza del §3.5, e la regola che nessun gruppo di voci può peggiorare.

## 10. Esame, soglie, piano

### 10.1 Che cosa deve battere

Stesse prove di M12, più AVID vero. Voci mai usate; niente medie che nascondono: conta anche il quarto peggiore delle persone. Le soglie sono proposte.

| Misura | Oggi | Il pilota va avanti se | La rete vera entra se |
|---|---|---|---|
| Parlato piano per scelta, rialzato (AVID) | 84 %, provvisorio | ≤ 35 % | ≤ 25 % |
| Canto piano per scelta | 0–8 % | ≤ 10 % | non peggio di oggi |
| Calo di 10 dB recuperato, parlato e canzoni | 84 % | ≥ 84 % | ≥ 88 % |
| Calo di 6 dB | 40 e 56 % | ≥ 60 % | ≥ 70 % |
| Metà del recupero, parlato | circa 3 s | ≤ 2 s | ≤ 1,5 s |
| Guadagno falso a riposo | 0,00–0,30 dB | ≤ 0,4 dB | ≤ 0,3 dB |
| Raccolta mai vista, lasciandone fuori una per volta | – | non sotto il motore di oggi | non sotto il motore di oggi |
| Classic | identico al bit | identico al bit | identico al bit |

**Regola scritta prima: se la rete non batte il modello lineare in forma chiusa, la rete non si fa** e si usa il modello lineare. In TUNE quasi tutto il guadagno veniva dalla matematica esatta: può
succedere anche qui, e sarebbe la notizia migliore: niente training, e la promessa «nessuna rete neurale» resterebbe vera.

### 10.2 Passi

| Passo | Che cosa | Risorse | Che cosa decide |
|---|---|---|---|
| 0 | questo documento | fatto | se la direzione piace |
| 1 | **Quattro misure senza reti**: il motore di oggi su tutte le 50 persone di AVID; quanto livello spiega il timbro, anche da una raccolta all'altra; il tetto del filtro con la verità; la rete di REPAIR nella prova della stanza di M13 | processore, circa 20 minuti (stima); niente scheda video | **se si va avanti** |
| 2 | Filtro esatto e modello lineare in laboratorio, contro il motore di oggi | processore, pochi minuti per prova | se basta la matematica |
| 3 | Le sedici prove del §9 | in gran parte processore | se si può accendere la scheda |
| 4 | Rete pilota: poche corse di 3–5 minuti, poi ascolto | scheda video libera | se la rete batte il modello lineare |
| 5 | **Training ufficiale, solo su ordine del proprietario**, con i minuti esatti detti prima | scheda video | – |
| 6 | Motore C++, confronto con il laboratorio, esame, ascolto, preset, manuale, release | – | – |

Nessun passo parte da solo, e nessuno parte mentre un altro training è in corso.

### 10.3 Che cosa cambia nel progetto

La regola 2 dell'[architettura](ARCHITECTURE.md) e il README dicono oggi: **nessuna rete neurale**. Se si va avanti diventa: *Classic è deterministico e senza reti, resta di serie e non cambia; le reti sono
facoltative, girano sul computer dell'utente, danno sempre lo stesso risultato e non toccano l'audio, muovono solo guadagni* (la stanza di REPAIR fa eccezione, ed è spenta di serie). È una promessa
pubblica: la cambia il proprietario.

Per dare lo stesso risultato su ogni processore servono due regole già usate negli altri plug-in: solo somme, prodotti e funzioni razionali (tangente ed esponenziale del sistema cambiano da un processore
all'altro), e tabelle scritte nel programma invece che calcolate all'avvio.

## 11. Decisioni che spettano al proprietario

1. **La direzione**: *Microfono e Voce* come prossima versione? Il passo 1 dice in 20 minuti di processore, a training di VOICE finito, se l'idea regge.
2. **La promessa «nessuna rete neurale»**: si cambia come nel §10.3?
3. **La stanza**: rete di REPAIR dentro COMP, o resta un consiglio («metti REPAIR prima»)?
4. **Cinque minuti della propria voce** a distanze note: è la prova più vicina all'uso vero.

## 12. Fonti

Lette sulla pagina o sul testo, quasi sempre con un lettore automatico, salvo **(r)** = solo riassunto o risultato di ricerca. Prima di citare un numero altrove va ricontrollato sull'originale.

| Tema | Fonte |
|---|---|
| Livello della voce dal timbro | AVID: Alku, Kodali, Laaksonen, Kadiri 2024, https://doi.org/10.1016/j.specom.2024.103039 · Kodali et al., JASA 2025 (r), https://doi.org/10.1121/10.0036123 · Le Tellier et al. 2025, https://www.isca-archive.org/interspeech_2025/letellier25_interspeech.html · Le Tellier et al. 2026, https://arxiv.org/abs/2610.13608 · Liénard, Barras 2013, https://www.isca-archive.org/interspeech_2013/lienard13_interspeech.pdf · Bous, Roebel 2022, https://arxiv.org/abs/2204.04006 |
| Come cambia lo spettro con lo sforzo (r) | Nordenberg, Sundberg 2004, https://doi.org/10.1080/14015430410004689 · Sundberg, Nordenberg 2006, https://doi.org/10.1121/1.2208451 · Monson, Lotto, Story 2012, https://doi.org/10.1121/1.4742724 |
| L'orecchio separa sforzo e distanza (r) | Zahorik, Wightman 2001, https://www.nature.com/articles/nn0101_78 , letto nella rassegna di Berthomieu et al. 2021, https://doi.org/10.3389/fpsyg.2021.583690 · Eriksson, Traunmüller 2002, https://doi.org/10.3758/bf03194562 |
| La distanza da un microfono solo | Neri et al. 2024, https://arxiv.org/abs/2403.17514 · 2026, https://arxiv.org/abs/2605.07694 e https://arxiv.org/abs/2609.29203 · ACE challenge 2016, https://arxiv.org/abs/1606.03365 · Bryan 2020, https://arxiv.org/abs/1909.03642 |
| CRPS e quantili | Gneiting, Ranjan 2011, da Berrisch, Ziel, https://arxiv.org/abs/2102.00968 (r) · forma chiusa della logistica, https://scoringrules.readthedocs.io/en/latest/generated/scoringrules.crps_logistic.html (r) |
| Quanto in fretta si riconosce un cambiamento | Lorden 1971, da Veeravalli, Banerjee, https://arxiv.org/abs/1210.5552 (r) |
| Imparare da spostamenti noti | SPICE 2019, https://arxiv.org/abs/1910.11664 · PESTO 2023, https://arxiv.org/abs/2309.02265 · STONE 2024, https://arxiv.org/abs/2407.07408 |
| Reti dentro filtri a stati | Haarnoja et al. 2016, https://arxiv.org/abs/1605.07148 · Böck et al. 2016, https://archives.ismir.net/ismir2016/paper/000186.pdf · eco, Yang et al. 2022 (r), https://arxiv.org/abs/2207.11388 · compressore come inferenza, van de Laar, de Vries 2016 (r), https://arxiv.org/abs/1602.01345 |
| Garanzie statistiche | Angelopoulos et al. 2022, https://arxiv.org/abs/2208.02814 e https://arxiv.org/abs/2110.01052 · gruppi di persone, Lee et al., https://arxiv.org/abs/2306.06342 |
| Stanza | Habets 2007 (r), https://doi.org/10.6100/IR627677 · Zhang, Feng, Shen 2021, https://www.mdpi.com/2076-3417/11/17/8054 · Wang, Zhu, Kodrasi 2021, https://arxiv.org/abs/2011.07547 · canto, https://arxiv.org/abs/2509.20969 · Kodrasi, Bourlard 2018, https://publications.idiap.ch/attachments/papers/2018/Kodrasi_INTERSPEECH2018_2018.pdf · Valin et al. 2022, https://arxiv.org/abs/2206.07917 · somma di potenze, Leutnant, Haeb-Umbach 2009, https://www.isca-archive.org/interspeech_2009/leutnant09_interspeech.pdf |
| Chi parla | FineSpeaker 2026, https://arxiv.org/abs/2611.15288 · López-Espejo et al. 2023, https://arxiv.org/abs/2305.02147 |
| Assistenti in commercio | iZotope, https://s3.amazonaws.com/izotopedownloads/docs/nectar300/en/vocal-assistant/index.html · sonible, https://www.sonible.com/smartcomp3/ e https://www.soundonsound.com/reviews/sonible-smartcomp-2 · Antares, https://www.mixonline.com/technology/antares-auto-tune-vocal-compressor-a-mix-real-world-review · Techivation, https://techivation.com/ai-compressor/ |
| Impostazioni automatiche | DeepAFx-ST 2022, https://arxiv.org/abs/2207.08759 · LLM2Fx-Tools 2025, https://arxiv.org/abs/2512.01559 · provare e scegliere, dicembre 2026, https://arxiv.org/abs/2612.07092 · ST-ITO 2024, https://arxiv.org/abs/2410.21233 · Yu et al. 2025, https://arxiv.org/abs/2505.11315 · DiffVox 2025, https://arxiv.org/abs/2504.14735 · Text2FX, https://arxiv.org/abs/2409.18847 · LLM2Fx, https://arxiv.org/abs/2505.20770 |
| Loudness percepita con una rete (r) | Schlittenlacher, Turner, Moore 2020, https://doi.org/10.1177/2331216520943074 |
| Training | BC-ResNet 2021, https://arxiv.org/abs/2106.04140 · Budgeted Training 2020, https://arxiv.org/abs/1905.04753 · Kurin et al. 2022, https://arxiv.org/abs/2201.04122 · Fast-ULCNet 2026, https://arxiv.org/abs/2601.14925 |
| Dati | AVID, https://zenodo.org/records/10524873 · 3D-Speaker, https://3dspeaker.github.io · VocalSet-Breath, https://huggingface.co/datasets/Ewakaa/Vocalset-Breath · BERSt, https://huggingface.co/datasets/chocobearz/BERSt · Extreme Metal Vocals, https://zenodo.org/records/17813678 · BreathBase, https://zenodo.org/records/3841039 · bocca fuori asse, https://zenodo.org/records/7834210 · microfoni fuori asse, https://zenodo.org/records/4633508 · le altre raccolte: registro di [ZYGOTE GATE](https://github.com/ZygoteCode/ZYGOTE-GATE/blob/main/docs/NEURAL_DATA.md) |
| Misure degli altri plug-in ZYGOTE | [REPAIR](https://github.com/ZygoteCode/ZYGOTE-REPAIR/blob/main/docs/machine_learning/training_strategy.md) · [GATE](https://github.com/ZygoteCode/ZYGOTE-GATE/blob/main/docs/NEURAL_DESIGN.md) · [DEESS](https://github.com/ZygoteCode/ZYGOTE-DEESS/blob/main/docs/mathematics/neural_formulation.md) · [TUNE](https://github.com/ZygoteCode/ZYGOTE-TUNE/blob/main/docs/NEURAL_DESIGN.md) |

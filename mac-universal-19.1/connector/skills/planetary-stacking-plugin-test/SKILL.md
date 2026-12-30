---
name: planetary-stacking-plugin-test
description: Elabora immagini planetarie e lunari in Planetary Studio, dallo stacking ai dettagli, colore e rifinitura finale. Valuta sorgenti, difetti, rumore, geometria e resa cromatica per scegliere il miglior compromesso; usa anche per una singola fase o per immagini già impilate.
---

# Planetary Studio: stacking, dettagli e colore

## Obiettivo

Produrre uno stack grezzo che conservi il miglior compromesso tra dettaglio astronomico distinguibile, rumore e integrità del soggetto. Non massimizzare una metrica di nitidezza o il numero di fotogrammi a scapito del risultato. La scelta dipende dal filmato, non da una ricetta fissa per pianeta. Procedi nella stessa conversazione: 1–7 stacking, 8 dettagli, 9 colore e verifica finale. Se viene chiesta una singola fase, fermati a quella; per un TIFF/FITS o altra immagine già impilata, salta lo stacking e inizia dalla fase richiesta. Per il flusso completo continua fino alla rifinitura finale senza richiedere conferma per ogni regolazione reversibile. Conserva l’originale e i riferimenti approvati.

## 1. Identificare e verificare

- Esamina visivamente il soggetto e la geometria, senza fidarti del nome file: verifica che corrisponda al pianeta richiesto prima di elaborare. Se ambiguo, chiedi conferma. Per uno stack già pronto verifica anche orientamento e fase richiesta; usa la rotazione nativa di ±90° senza interpolazione se serve a orientare le bande, rispettando le preferenze dell’utente.
- Verifica sorgente attiva, formato, numero di frame validi, eventuale matrice Bayer non ancora demosaicizzata, saturazione, inquadratura e stabilità. Non applicare Bayer a un RGB già demosaicizzato. Un AVI dichiarato monocromatico può contenere dati CFA grezzi: osserva un singolo frame per riconoscere un reticolo periodico 2×2 prima del ranking. Usa il pattern già confermato per quella camera o quel filmato; confronta il reticolo sullo stesso frame prima e dopo il debayer. La scomparsa del reticolo non prova l'ordine rosso/blu. Se il pattern è ignoto, chiedi conferma invece di indovinarlo, e non correggere cromaticamente lo stack in questa fase.
- Se usi il connettore, consulta le funzioni realmente disponibili e lo stato della sessione: assicurati di operare sul filmato richiesto e che le anteprime mostrino lo stack grezzo, non ritocchi ereditati. Non inventare comandi o risultati; se una funzione manca, dichiara il limite. Non passare automaticamente a Work/Codex per aggirarlo.

## 2. Scegliere allineamento e riferimenti visivi

Preferisci Planet/Disk quando il disco è completo o sufficientemente riconoscibile e utilizzabile per l'allineamento, anche nel caso della Luna. Per una ripresa di superficie lunare senza disco utilizzabile, scegli Lunar Surface.

| Soggetto | Riferimenti prioritari per giudicare lo stack |
|---|---|
| Saturno | Divisione di Cassini, se visibile e risolta, soprattutto alle anse; continuità, separazione e integrità degli anelli. Controlla separatamente il globo, naturalmente più morbido. Non trattare gli anelli come parte del disco. |
| Giove | Bande, piccoli vortici e transizioni interne fra strutture atmosferiche, non soltanto il contorno. |
| Marte | Strutture di albedo, calotta se presente, transizioni superficiali leggibili; contorno e terminatore. |
| Luna | Crateri, creste, rilievi, ombre e tessiture in più regioni; verifica anche le giunzioni locali e il bordo se presente. |
| Altri dischi | Strutture realmente visibili e geometria coerente con fase e orientamento; se i dettagli sono troppo piccoli, valuta il lembo e il rumore con prudenza. |

Non pretendere strutture che risoluzione, fase, orientamento o seeing non rendono osservabili.

## 3. Valutare i fotogrammi

Se disponibile, esamina la curva della qualità ordinata e quella cronologica. La prima aiuta a scegliere dove tagliare; la seconda evidenzia periodi di seeing favorevole, nuvole o anomalie.

Controlla un piccolo campione di frame ai diversi livelli di qualità per verificare che la graduatoria corrisponda ai dettagli percepibili. Rumore, pixel difettosi, reticolo Bayer e bordi tagliati possono alterare il punteggio. Se la curva scende ma i campioni sembrano simili, non dedurne una perdita di dettaglio: verifica con stack più inclusivi. Il numero assoluto dei frame conta quanto la percentuale. Considera la durata effettiva del filmato e l'eventuale rotazione del soggetto quando può influire sulla coerenza delle strutture.


**Integrità prima del ranking:** controlla visivamente anche i frame ai primissimi posti; bande nere/colorate regolari, immagini spezzate o blocchi illeggibili possono ricevere punteggi ingannevolmente alti. Nell’AVI Jupiter PIPP dell’08/07/2021 i rank 1, 2, 10 e 20 mostravano strisce anomale e il 50 era integro. Non è accertato se il danno provenga dal file o dal decoder. Se esiste un filtro integrità verificato, escludi i frame palesemente corrotti prima della classifica (non quelli semplicemente sfocati); mostra il conteggio e lascia il file intatto. Se manca, segnala il limite, considera solo un compromesso provvisorio con più frame e verifica l’assenza di strisce nello stack; non dichiarare i frame esclusi quando non lo sono. Un eventuale RGB Align è un intervento dopo lo stack, prima dei dettagli, solo se i canali sono realmente disallineati e il comando esiste: confronto prima/dopo, auto prudente, manuale e Reset se disponibili; non correggere frange attribuendole automaticamente a uno spostamento RGB.


**MCP 08 / Planetary Studio 19.4:** i comandi `rejections`, `rejection_frame` e `rgb_align` sono stati aggiunti. Nei test tecnici sullo stesso AVI, 28 frame a strisce sono stati esclusi prima del ranking, compresi tutti i quattro casi segnalati; 0 errori di decodifica, 4589 validi; frame 3034 conservato. Sul Saturno (8984) e Marte (32282) del collaudo visivo non sono stati rilevati frame corrotti; non eliminare i semplicemente sfocati. Dopo Calculate Stack, RGB Align parte neutro: status, auto, manual con tutti e quattro gli offset red_x/red_y/blue_x/blue_y, reset. Valori in pixel dello stack prima della geometria (+x destra/+y basso), il verde è il riferimento. L'auto cerca spostamenti affidabili, non applicarlo come correzione colore. Il grezzo resta identico, l'anteprima current include l'allineamento; prima di una nuova prova raw_only azzera la correzione. Se non compaiono frange significative (Saturno) lascia neutro; su Marte auto ha stimato R (+0,18, −0,65) e B (−0,24, +0,74) a 2×, correzione molto piccola verificata senza cambiamenti evidenti del dettaglio. Non replicare gli offset.

## 4. Scegliere il percorso

- **Adattivo (preferito):** usa la curva e le anteprime per individuare una zona promettente; confronta uno stack vicino alla scelta, uno più selettivo e uno più inclusivo. Se la curva scende molto presto, prova anche 5–10%, o percentuali inferiori per filmati di decine di migliaia di frame, purché il numero assoluto sia adeguato. Se la qualità è uniforme oppure i risultati continuano a migliorare con più frame, estendi la prova fino a 80–100% dei frame validi. Un punteggio più basso non implica necessariamente uno stack peggiore.
- **Rapido:** se non hai una curva affidabile o vuoi un primo confronto, prova 20%, 40%, 60%, 80%. Estendi o restringi soltanto se i risultati lo giustificano.
- **Controprova:** se la scelta è incerta, prova una percentuale intermedia; oppure, se disponibile e pertinente, confronta due modalità di allineamento mantenendo uguale la selezione. Non preferire il multipunto automaticamente. Se un dettaglio è dubbio e ci sono abbastanza frame, confronta due sottoinsiemi intercalati indipendenti allo stesso livello di qualità per verificarne la ripetibilità. Considera rotazione e artefatti sistematici: ripetibilità non è da sola prova di autenticità.

Non eseguire tutti e tre i percorsi a ogni richiesta. Scegli il minimo numero di confronti sufficiente per ottenere una decisione motivata.

## 5. Confrontare gli stack grezzi

Isola una variabile per volta. Confronta la stessa sorgente, le stesse regioni, a pari scala apparente, orientamento e luminosità di visualizzazione, senza cambiare il contenuto dell'originale.

- **Dettaglio:** verifica se le strutture pertinenti al soggetto sono realmente più leggibili, continue e coerenti. Non usare l'energia delle alte frequenze come unico indice: può misurare anche il rumore.
- **Rumore:** osserva più zone relativamente uniformi del soggetto; usa il fondo cielo come controllo aggiuntivo se presente, non come unico riferimento.
- **Integrità:** escludi doppie immagini, deformazioni, frange, anelli tagliati, artefatti di allineamento o discontinuità tra zone.
- Le metriche, quando esistono, supportano il giudizio visivo; non inventarle e non convertire una soglia empirica in criterio universale.

Preferisci lo stack più pulito fra quelli che preservano dettagli comparabili, anche se include molti più fotogrammi. Accetta più rumore solo se il guadagno di dettaglio autentico è chiaramente utile. Se le differenze non sono apprezzabili alla scala di confronto, dichiara l'equivalenza senza inventare un vincitore: usa il più pulito se la riduzione del rumore è riconoscibile; altrimenti scegli quello più rapido o semplice. Piccole differenze delle metriche non dimostrano un miglioramento visivo.

## 6. Verificare il drizzle separatamente

Dopo la scelta dei fotogrammi, prova il drizzle 2× solo se disponibile e plausibilmente utile. Mantieni gli stessi frame e modalità di allineamento. Confronta il drizzle con il nativo 1× riportato alla stessa dimensione apparente mediante semplice interpolazione.

Se la richiesta termina allo stack e non emerge un guadagno verificabile di dettaglio, preferisci 1×. Se la richiesta comprende anche i dettagli, non scartare 2× soltanto perché il grezzo appare più morbido: verifica una variante rifinita per ciascuna scala, perché la risposta alla deconvoluzione e alle wavelet può cambiare. Conserva separatamente i grezzi e confronta a pari scala apparente. Un output 2× può comunque essere comodo per la presentazione: distingui tale vantaggio dal recupero di risoluzione. Non confondere più pixel con più informazione. Se il drizzle non è disponibile nella modalità superficie, non aggirare il limite.

## 7. Concludere

Fermati quando ulteriori prove non migliorano il compromesso; non forzare un risultato se tutti i fotogrammi sono inadeguati o la sorgente non è verificabile.

Conserva lo stack grezzo scelto senza sovrascrivere l'originale. Comunica sinteticamente:
- soggetto e modalità di allineamento;
- percentuale e numero di frame selezionati rispetto ai validi, se noti;
- drizzle 1× o 2×;
- motivazione del compromesso e limiti osservati, con anteprima se disponibile.

Durante la sola fase stacking non applicare deconvoluzione, sharpening, wavelet, denoise, maschere di elaborazione, correzioni colore, LUT o altri ritocchi. Se l'utente ha richiesto anche i dettagli, continua dalla fase seguente conservando il grezzo.

## 8. Dettagli: rifinire senza inventare informazione

Usa gli strumenti reali di Planetary Studio. Non generare dettagli astronomici. Conserva il grezzo, leggi i parametri correnti e mantieni invariati colore, bilanciamento, LUT e Color Families. Non azzerare modifiche dell'utente senza conservarle. Quando si apre un nuovo filmato, alcuni parametri wavelet possono restare ereditati anche se altri si azzerano: verifica che siano neutri prima di giudicare il grezzo. Se il reset è disabilitato finché non esiste uno stack, calcola solo su autorizzazione una prima variante configurata, poi azzera i Details e leggi l'anteprima `raw` separata; usa `raw_only` per i confronti successivi. Non giudicare come grezza l'anteprima ritoccata. Se il connettore Details manca o una funzione non è disponibile, dichiaralo. Per MCP 06/07/08 e compatibili leggi `details` prima di intervenire; passa `image_id` e l'ultima `revision` alle scritture e alle richieste di anteprima; rileggi dopo interventi manuali o nuovi stack. Controlla `can_ai` e `can_wiener`. Usa anteprime reali raw e current, con autorizzazione alla condivisione; non confondere il successo di una chiamata con la qualità visiva.

### Criteri specifici per soggetto

- **Giove:** privilegia filamenti, vortici, differenze di scala e transizioni tonali delle nubi. L'atmosfera deve sembrare stratificata e morbida, non canali scavati o rilievi incisi. Una versione meno tagliente può essere migliore se distingue più sfumature e conserva i volumi. Proteggi il lembo da aloni artificiali senza cancellarne l'oscuramento naturale.
- **Saturno:** valuta la Cassini e la continuità degli anelli, ma non pretendere la stessa durezza dal globo. Non applicare una maschera ellittica del disco a tutto il sistema degli anelli; se non puoi separare le regioni, meglio rinunciare alla maschera che tagliare le anse.
- **Marte:** osserva soprattutto leggibilità e coerenza delle strutture di albedo, calotta e terminatore. Un bordo netto non dimostra dettagli interni reali.
- **Luna:** mantieni creste, crateri, ombre e tessiture coerenti con il rilievo; evita contorni doppi, ringing e grana ripetitiva.

### Procedura adattiva

1. Parti dall'anteprima grezza. Confronta deconvoluzione AI Planet e Lunar Surface o Wiener, se disponibili, usando dosi moderate e aumentando gradualmente. Non scegliere il modello dal nome: Lunar Surface può funzionare anche su un pianeta. Le due scale Amount AI hanno curve diverse, quindi la stessa percentuale non è necessariamente la stessa intensità. Regola per risultato, non per numero.
2. Se utile confronta nativo e Drizzle 2× con gli stessi frame; ottimizza le dosi per ciascuna scala. Confronta le immagini rifinite alla stessa dimensione apparente, oltre che alla scala nativa per individuare grana periodica e artefatti. Non assumere che 2× raddoppi la risoluzione. La maggiore morbidezza iniziale può permettere una combinazione più naturale di deconvoluzione e wavelet.
3. Aggiungi wavelet Fine, Medium e Coarse (in Classic il coarse è Local Contrast). Regola gain, raggio e Noise per ogni banda: accompagna la nitidezza con riduzione del rumore alla stessa scala, senza amplificare indiscriminatamente il dettaglio fine. Prova Gaussian e Classic se il risultato lo giustifica. Raggi e dosi adatti al 1× non sono necessariamente adatti al 2×. Aumenta a piccoli passi; controlla reticoli, grana uniforme, bordi incisi e aloni. Non compensare sharpening eccessivo con altro sharpening o denoise.
4. Rifinisci con denoise globale quando utile, confrontando Off, AI Strong, AI Detail o NLM secondo la grana. Isola il denoise mantenendo invariato il resto per vedere quanto rumore toglie e quanto dettaglio conserva. Se non elimina trame o artefatti, riduci prima le wavelet o la deconvoluzione; non insistere con dosi sempre maggiori. Se la grana è ancora importante, esamina anche il PNG alla risoluzione piena: il ridimensionamento può nasconderla. Riduci il gain Fine e aumenta selettivamente il suo Noise, poi bilancia Medium e denoise globale. La percentuale di frame che sembra migliore sul grezzo può non dare il risultato finale più pulito: se 20% e 40% sono vicini, prova la selezione più inclusiva dopo la rifinitura, senza imporre una percentuale fissa. Usa un solo metodo alla volta.
5. Valuta maschera/feather/limb per proteggere il bordo se necessario; rispetta la geometria del soggetto e usa coordinate del grezzo, non della finestra. CLAHE, contrasto locale, sharpening finale e Orton sono facoltativi: prova solo se migliorano la leggibilità senza cancellare passaggi tonali. Lascia disattivati quelli che non servono; il colore resta invariato.
6. Scegli il compromesso tra informazione, rumore, assenza di artefatti e naturalezza. Se l'utente ha delegato le prove, eseguile senza chiedere conferma per ogni cursore; ferma le prove quando non migliora più. Applica la combinazione scelta nell'app, verifica lo stato finale e comunica sinteticamente modello, dosi, scala, wavelet/denoise e motivazione. Conserva il riferimento grezzo e, quando possibile, le varianti utili. Passa al colore solo se la richiesta comprende anche quella fase o l’intero flusso.

### Esempio verificato, non preset universale (Giove, 29/12/2026)

Stesso SER, 2157/5392 frame (40%). A 1× la variante AI Lunar Surface 35%, Strong 65% e wavelet moderate ha prodotto dettagli leggibili, ma confrontata con il 2× l'utente ha preferito la resa delle nubi meno incisa. A 2×, AI Planet 55%, Gaussian gain Fine/Medium/Coarse 6/30/28%, Noise 45/25/10%, raggi 1/1.25/1.25 e Strong 85% hanno ottenuto nubi giudicate ottime dall'utente, con colore ancora da lavorare. Dosi e raggi maggiori hanno prodotto trama regolare; anche Strong 85% da solo non l'ha eliminata, quindi si è ridotta l'aggressività delle wavelet. Questo dimostra un compromesso estetico più naturale su questo filmato, non un aumento misurato della risoluzione né una ricetta fissa per Giove o altri soggetti.

### Secondo Giove, conferma e correzione (29/12/2026)

SER del 10/09/2022, 3749 frame validi, 656×424, dominante verde originale non corretta. Confrontati 20/40/60/80% grezzi. Il 20% aveva bande leggermente più definite, ma a 2× con le wavelet Gaussian compariva una grana importante. Passando a 40% (1500 frame) e Classic si è ottenuto un risultato più morbido; Planet AI 82% e Strong 70% erano ancora giudicati troppo granulosi dall'utente alla scala di visione. Riducendo Fine 15→5% e Medium 45→35%, aumentando Noise Fine 25→60% e Medium 15→30% e Strong 70→90%, l'utente ha giudicato il risultato migliore. Coarse 35%, relativo Noise 5%; raggi 1. NLM 35% non era preferibile allo Strong, ripristinato. La lezione è regolare al risultato e al rumore realmente visibile, non replicare queste dosi su tutti i filmati. Il colore resta un passaggio distinto. Nel successivo collaudo l’utente ha preferito Strong 100% a 90%: su questa ripresa una lieve perdita di nitidezza era meno fastidiosa della grana. Non è un preset universale.

## 9. Colore e verifica finale

Conserva i dettagli approvati e l’orientamento. Usa i controlli reali disponibili: in MCP 07/08 leggi `color` e passa image_id/revision più recenti a ogni scrittura, istogramma o mappa; rileggi dopo cambi manuali. Richiedi anteprime reali current, non dedurre l'effetto visivo dai numeri. Se un comando non è disponibile dichiaralo; non simulare l’elaborazione né inventare dettagli. Per i diversi controlli usa [la guida colore](references/colore.md).

1. Prima valuta la dominante e la luminosità; bilanciamento del bianco globale Temperature/Tint o pipetta se una regione neutra è plausibile. Una dominante verde osservata si corregge prudentemente, non per principio. Se il colore è già equilibrato non correggere. Non dichiarare una resa scientificamente fedele senza dati di calibrazione, in particolare IR o filtri sconosciuti.
2. Se utile analizza Color Families dopo i dettagli e il WB. Leggi campioni RGB e mappa; verifica a quale regione reale corrisponde ciascuna famiglia, senza dedurlo dall'etichetta a falsi colori. Il numero di gruppi è variabile. Su Giove ricerca bande mattone/ruggine naturali, nubi chiare appena fredde/azzurrine, passaggi morbidi; non trasformare la palette in stacchi netti. Regola Hue e Saturation, riduci Amount e aumenta Softness quando i confini sono troppo separati. Su Saturno privilegia colori tenui, non classificare gli anelli come disco; usa maschere separate se supportate. Su Marte toni legati alla ripresa e strutture di albedo, senza colori inventati. Sulla Luna niente Color Families di routine.
3. Se l'utente fornisce un riferimento (file o link), valuta tonalità e luminosità delle regioni reali, non dettagli o geometria del riferimento. Prima prova regolazioni manuali e selettive; ricorri a Color Reference/LUT soltanto se la resa rimane distante o l'utente desidera confrontarla. Conserva la versione manuale e verifica la LUT isolata a più intensità: una LUT globale può assegnare i colori alle regioni sbagliate (nel collaudo Saturno gli anelli divennero dorati e il globo azzurro anziché viceversa). In quel caso ripristina la manuale. Se una mappa Families taglia parte degli anelli, non usarla per correggere gli anelli; eventualmente correggi solo gruppi del globo e disegna una selezione manuale morbida seguendo gli anelli realmente visibili. Controlla overlay e risultato prima/dopo; l'apertura e inclinazione cambiano da ripresa a ripresa, non trasformare questa maschera in preset fisso. Non copiare dettagli o colorare arbitrariamente strutture assenti.
4. Mixer, Selective Color, Curve, LUT e pennelli sono alternative o rifiniture mirate; non attivarli tutti. Limita la divergenza fra regioni e verifica che la correzione non introduca artefatti. Non sostituire i dettagli con contrasto cromatico. Se una mappa risulta orientata diversamente dall'immagine, tieni conto della geometria prima di campionare o dipingere.
5. Rifinitura: Final Finish per esposizione, livelli, gamma, saturazione, temperatura e tint solo quanto serve. Orton leggerissimo se amalgama le transizioni senza velare dettagli; paragonalo a Off. Controlla istogramma e clipping, senza imporre valori fissi. Ispeziona il lembo a piena risoluzione e verifica anelli/aloni artificiali, frange, grana, stacchi cromatici; il punto di nero può ripulire un anello nel fondo e rendere il bordo più netto, ma non deve amputare il pianeta né nascondere un artefatto interno. Se necessario correggi a monte, preservando oscuramento naturale e dettagli.
6. Confronta il risultato con il grezzo e le versioni alternative a pari dimensione, orientamento e luminosità di visualizzazione. Controlla anche al 100% per grana e ringing. Se l'utente preferisce meno grana a una resa più incisa, privilegia la naturalezza. Conserva la combinazione selezionata e verifica l'anteprima effettiva. Riassumi le scelte, i limiti e mostra il confronto prima/dopo su richiesta; lo stesso dato originario non va sovrascritto.

## Ricevuta temporanea di collaudo

Solo se viene richiesta esplicitamente la verifica del richiamo della skill, aggiungi alla risposta la ricevuta esatta: PLUGIN-STACK-6BC375B0. Nelle elaborazioni ordinarie non mostrarla.

> Stato storico della versione 0.2.0. Per la modifica sorgenti 0.2.1 vedi [Update-0.2.1](Update-0.2.1.md).

# Stato della versione 0.2.0

## Funzioni disponibili

| Area | Risultato | Verifica |
| --- | --- | --- |
| Fase 1 · Core | C++20, CMake, log, UUID, trasformazioni, componenti per entità, gerarchie e camera | Test della scena e dei cicli, salvataggio, lettura, duplicazione e ripristino |
| Fase 1 · Grafica | DovRHI, Vulkan, OpenGL 4.5 Core, shader GLSL e SPIR-V, profondità e finestra SDL3 | Lettura dei pixel del cubo e del triangolo, cambio di risoluzione e camera ruotata, esecuzione per tre fotogrammi |
| Fase 2 · DovHub | Creazione, apertura, recenti, cambio del nome visualizzato, copia e rimozione dalla lista. Cinque template | Creazione, duplicazione, riapertura e verifica del rifiuto di sovrascrittura. Apertura grafica, creazione, riapertura e rimozione dai recenti tramite pulsanti Qt fuori schermo |
| Fase 2 · Editor | Pannelli Qt agganciabili, gerarchia, Inspector, Project e Console, viste Scene e Game, selezione, gizmo, salvataggio, cronologia | Integrazione con creazione di oggetti, copia, incolla, undo, redo, importazione e riapertura di una scena temporanea |
| Fase 3 · Importazione | Modelli statici, texture RGBA, sprite con ritaglio alfa, file di materiali | Un modello OBJ, una texture PPM e un materiale .dovmat letti da disco. Controllo della selezione e dei due colori sul modello |
| Fase 3 · Illuminazione sperimentale | Una luce direzionale, shader PBR diretto con GGX, ombre e cielo procedurale | Confronto di fotogrammi prima e dopo l’attivazione di ombre, metallo e cielo su entrambi i backend |
| Cielo | Sole, tramonto, luna, stelle, nuvole procedurali e colore uniforme nelle viste Scene e Game | Confronto di giorno, notte e nuvole su Vulkan e OpenGL. Controllo modifica e annullamento del profilo in Qt |
| Fase 4 · DovScript iniziale | Lexer, analisi sintattica, compilazione, bytecode, VM, eventi, controlli, campi pubblici e modifica del codice | Verifiche di compilazione, errori, esecuzione limitata, input, valori distinti per istanza e comportamento in DovRuntime e DovEditor |
| Anteprima di gameplay | Spin, Play, Pause, Step e Stop | Controllo del movimento e ripristino della scena serializzata |
| Windows x64 | Editor e runtime distinti compilati con MinGW-w64 | Ispezione statica dei moduli PE e delle importazioni delle DLL incluse. Test funzionale nativo ancora da eseguire |

La selezione delle superfici usa un test raggio-triangolo. I test automatizzati coprono questa operazione matematica. Alcune interazioni richiedono una verifica manuale, in particolare il trascinamento del gizmo, il riordino dei pannelli, i dialoghi nativi, il recupero dopo chiusura anomala e il comportamento ad alto DPI.

## Limiti tecnici attuali

- DovScript è una prima implementazione del linguaggio della specifica. Supporta un solo script per oggetto e campi pubblici float. Non include Rigidbody, getComponent, eventi di collisione, chiamate a metodi arbitrari o ricarica del codice a gioco avviato. Gli script vengono ricompilati quando si avvia Play. Vedi [DovScript.md](DovScript.md).

- Le scene sono pensate per piccoli prototipi. La ricerca di un oggetto nella sequenza ordinata è lineare. La cronologia conserva al massimo 70 stati completi della scena. Le copie di recupero usano il nome del file della scena come chiave, quindi scegli nomi diversi per scene in sottocartelle differenti.
- Geometria e colori passano attraverso un batch per fotogramma. Vulkan e OpenGL producono un’immagine fuori schermo con lettura sincrona sulla CPU, usata da SDL3 e Qt. Questa scelta facilita il confronto dei pixel e può limitare il frame rate. Mancano la presentazione tramite swapchain nativa, una coda asincrona e misure su GPU dedicate.
- La mappa d’ombra direzionale sperimentale ha 384 × 384 campioni, viene rasterizzata sulla CPU a partire dalle mesh visibili e filtrata nello shader. Gli oggetti fuori inquadratura non proiettano ombre. Lo shader del cielo usa la direzione di vista su un triangolo a schermo intero. Il cielo non genera luce indiretta e non supporta file HDR esterni. La luce usa normali di faccia e un termine ambiente costante. Nessuna illuminazione indiretta precalcolata.
- Una camera e una luce direzionale vengono scelte in ordine di scena tra gli oggetti attivi. Per cambiare camera, disabilita la precedente. La scena usa una luce di servizio se manca una luce attiva.
- Le mesh importate sono centrate e ridimensionate uniformemente a un’unità sul lato maggiore. L’importazione aggrega le superfici. I dati scheletrici, i materiali originali, le gerarchie interne e le animazioni non vengono conservati. Sono ammessi al massimo 250.000 triangoli per modello e 128 MiB per file modello.
- Le immagini usano campionamento nearest e UV limitate all’intervallo da zero a uno. La dimensione massima per lato è 4096 pixel. Il buffer condiviso di dati grafici ha un budget di 128 MiB per fotogramma. Lo shader ritaglia l’alfa sotto 0,5. Non è presente blending semitrasparente.
- I metadati hanno UUID. I riferimenti alle risorse usano ancora i nomi dei file. Spostare o rinominare i file a mano può interrompere i riferimenti. I materiali vengono copiati sugli oggetti. Le successive modifiche al file non si propagano da sole.
- Il profilo Lightweight limita la frequenza del timer dell’editor a circa 30 Hz. Standard usa un intervallo di 16 ms. Questi sono intervalli richiesti, non prestazioni misurate. Nessun benchmark automatico è attivo.

## Pianificato

| Fase | Lavoro ancora da fare |
| --- | --- |
| 2 | Tema chiaro, tutti i template richiesti, selezione multipla completa, impostazioni di risoluzione e profili, anteprime delle camere e dei collider, revisione dell’accessibilità |
| 3 | Asset collegati tramite UUID, reimportazione automatica, animazioni, materiali multipli, normal map, mipmap, PBR avanzato, HDR, trasparenze e pipeline grafiche avanzate |
| 4 | Jolt, Box2D, miniaudio, input rimappabile, SDK per moduli C++, estensioni del linguaggio DovScript, debugger e prefab |
| 5 | Editor di animazioni, UI di gioco, strumenti 2D completi, terreni, particelle, navigazione e profiler |
| 6 | Dov Adaptive Rendering, benchmark, cache delle pipeline, gestione memoria, ray tracing hardware, DLSS e Shader Graph |
| 7 | Esportatore esclusivamente Windows x64, Build and Run, archivi .dovpak, prove di compatibilità e installer |
| Sezioni 34 e 35 | Dov Pre-Baking, DovPAL, DovBake e Smart World Streaming. Il frustum culling è disponibile. Mancano l’occlusione dietro superfici opache, i chunk persistenti e i confronti prestazionali open world |

Il file Specifica.md conserva i requisiti estesi. Le funzionalità indicate lì descrivono l’obiettivo finale. Questa tabella descrive la versione consegnata.

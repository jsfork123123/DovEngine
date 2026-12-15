# DovEditor · menu, asset e componenti

## Creare oggetti e aggiungere componenti

Apri **+** nella Hierarchy oppure **GameObject → Create Object**. La ricerca accetta nome, categoria e descrizione. Il catalogo mostra anche i comandi usati di recente. I progetti creati in DovHub partono da una scena vuota 3D o 2D o da una scena dimostrativa senza controller di gioco. Le scene e gli script già salvati continuano a usare le stesse API.

Nell’Inspector, **Add Component** propone solo i componenti compatibili con lo stato dell’oggetto. **Script Behaviour → New Behaviour** crea un file con i callback di base vuoti. I callback degli input UI e delle collisioni si possono aggiungere quando servono.

## Gestire le risorse

Nel pannello **Assets → Project**, usa la barra del percorso e le frecce per navigare. I risultati si possono filtrare per tipo e ordinare per nome, dimensione, tipo o data. La ricerca agisce sulla cartella visibile. La vista Grid permette di cambiare la dimensione delle miniature. Il menu contestuale apre anteprime di modelli, materiali, texture e WAV. **Import** aggiunge risorse al progetto. **Use in scene** usa la risorsa selezionata sulla scena o sull’oggetto.

I nomi dei file sono indipendenti dagli identificatori `asset:<uuid>`, registrati nei file `.meta` accanto agli asset. Conserva questi file nel controllo versione. Sposta o rinomina un asset dall’Explorer per mantenere l’identificatore e registrare il percorso precedente delle scene legacy. Un file duplicato riceve un nuovo identificatore. Un file spostato fuori dall’editor conserva il suo identificatore se sposti anche il relativo `.meta`. La compatibilità dei riferimenti legacy usa i percorsi precedenti registrati dall’editor. Evita di riutilizzare subito quei nomi per risorse diverse finché le vecchie scene li referenziano per percorso.

Il riepilogo segnala riferimenti mancanti nella scena aperta. **Scene dependencies** elenca gli oggetti della scena che usano il file selezionato. Il pannello monitora i file mostrati e quelli referenziati dalla scena. **Reimport from disk** invalida le cache e convalida i file dei formati supportati. Le operazioni di spostamento mantengono le categorie `Models`, `Textures`, `Scripts` e `Audio`. Le scene si salvano con **File → Save scene as**. La gestione di rinomina e cestino riguarda i singoli file. Per modelli con risorse esterne, conserva il layout dei file richiesti dal formato, oppure usa un GLB autonomo.

## Componenti aggiunti in questa fase

| Componente | Proprietà e comportamento | DovScript |
| --- | --- | --- |
| Constant Force | Forza continua in coordinate mondo. Richiede Motion e agisce sui corpi dinamici o Character di DovPhysics e sul Motion legacy. | `constantForce.force` |
| Ambient Light | Aggiunge un contributo uniforme con colore e intensità regolabili. | `ambientLight.color`, `ambientLight.intensity` |
| Fog Volume | Sfuma la densità della nebbia con la distanza della camera dal centro. Il raggio è espresso in unità mondo. | `fogVolume.radius`, `fogVolume.density` |
| LOD Group | Usa Cube, Quad, Sphere o nessuna geometria oltre la distanza impostata. Richiede Mesh Renderer. | `lodGroup.distance` |

I quattro componenti usano la stessa scena serializzata nell’editor ed esportata al runtime. Undo e Redo ripristinano l’istantanea. Stop ripristina lo stato precedente al Play Mode.

## Stato dell’aggiornamento

Quattro nuove aggiunte effettive. I renderer, le luci, gli strumenti audio e il Canvas già presenti sono stati riordinati e non contribuiscono al conteggio. Le altre 31 aggiunte richieste, l’analisi delle dipendenze su più scene, le operazioni ricorsive sulle cartelle e l’estensione della riorganizzazione a tutto l’editor restano aperte. Le verifiche grafiche automatizzate usano il rendering software. L’avvio nativo su Windows e la verifica su GPU fisica sono attività separate.

## Architettura e inventario

DovEditor usa Qt per i cataloghi e i pannelli. La struttura della scena rimane il contratto condiviso tra editor, DovScript, DovPhysics e runtime. I componenti possiedono proprietà nel file della scena e vengono applicati dai sottosistemi durante l’esecuzione. La risoluzione degli asset appartiene al Core, così editor, runtime ed esportatore leggono lo stesso identificatore. DovStudio risolve i riferimenti agli script nel progetto selezionato.

| Area | Funzioni già disponibili prima della fase |
| --- | --- |
| Rendering | Mesh Renderer, primitive, Sprite come mesh piana, materiali e Post Processing Volume |
| DovPhysics | Rigid Body, Motion, Collision, hitbox Box, Sphere, Cylinder, Pyramid e hitbox composte |
| Luci e ambiente | Directional Light, Point Light, Spot Light, parametri globali dell’ambiente |
| Audio | Audio Source e Audio Listener |
| Interfaccia di gioco | Canvas di scena con pannelli, immagini, testi, pulsanti e barre di avanzamento |
| Utilità | Camera, componenti DovScript e Spin |

I tipi già presenti, inclusi quelli rappresentati come forme di un componente o come widget del Canvas, non sono nuove aggiunte. Il LOD di questa fase offre due distanze di rappresentazione, con una forma predefinita per la distanza maggiore. Il progetto mantiene Vulkan e OpenGL 4.5, con le differenze di funzionalità già esistenti fra i due backend.

# DovEngine 2.3.0 · Vulkan development build

[DovPhysics 2.3 and the Physics Lab template](docs/DovPhysics-2.3.md)
[Game UI canvas, menus and responsive layout](docs/GameUI.md)

[Audio Listener, Audio Source and Audio Lab](docs/DovAudio.md)


[Portable games, project packages and DovScript helper methods](docs/DovScript.md)

[First Person Shooter and reusable gameplay tools](docs/FirstPerson.md)

[Rendering changes and tests](docs/Graphics.md)

# DovEngine 0.2.5 · Black & Red UI

**0.2.5 (in verifica):** nuovo tema nero e rosso per DovHub, editor e DovScript. Vedi [UI update](docs/UI-0.2.5.md).

**0.2.4 (build e test non grafici superati):** normali interpolate per primitive curve e normali originali dei modelli importati. Vedi [note grafiche](docs/Update-0.2.4.md).

**0.2.3 (build e test non grafici superati):** componente Collision opzionale, DovPhysics e movimento DovScript bloccato dagli ostacoli. Vedi [guida alle collisioni](docs/Update-0.2.3.md).

**0.2.2:** Vulkan è il backend predefinito; OpenGL è deprecato. Vedi [roadmap](docs/Update-0.2.5.md). La build Windows del codice di questa versione ha superato la compilazione e i test non grafici (run 49141431681).

**Modifiche della 0.2.1:** ombre indipendenti dal culling della camera, più script per oggetto e nuove API DovScript. Vedi [note di aggiornamento e verifica](docs/Update-0.2.1.md). Gli screenshot, i pacchetti Windows e i risultati storici citati nel resto di questo README si riferiscono alla 0.2.0.

DovEngine è un motore desktop indipendente in C++20. La versione 0.2.0 aggiunge il primo compilatore DovScript con una macchina virtuale, un editor di codice, il controllo del cielo e una scena di volo interattiva.

![Il progetto Sky Pilot in DovEditor](docs/SkyEditor.png)

## Inizia da qui

Estrai tutto il pacchetto Windows x64 in una nuova cartella scrivibile. Lascia le DLL e la cartella `platforms` accanto agli eseguibili. Se vuoi provare subito il volo, apri **Play-SkyPilot.cmd**. Per modificare la copia inclusa usa **Edit-SkyPilot.cmd**.

1. Per creare il tuo progetto apri **DovEditor.exe**, inserisci un nome, scegli una cartella, seleziona **Sky Pilot** e premi **Create project**. Puoi anche scegliere **Browse…** e aprire `examples/SkyPilot/SkyPilot.dovproject`.
2. Premi **Play**. Usa **A/D** per virare, **W/S** per salire e scendere e **Shift** per accelerare. Le frecce funzionano come WASD. Premi **Spazio** per passare dal tramonto alla notte e poi al giorno. Se hai cliccato un altro pannello, fai clic nella vista Game prima di usare la tastiera.
3. Premi **Stop**, seleziona **Glider** e cambia **speed** da 4 a 7. Premi Invio e prova di nuovo. Il campo **bank** determina l’inclinazione durante la virata.
4. Usa **Pause** e **Step** per avanzare di 1/60 di secondo. **Stop** ripristina la scena com’era all’ingresso in Play. Le modifiche fatte prima del Play restano disponibili.
5. Premi **Ctrl+S** per salvare. Per riaprire il progetto, avvia di nuovo DovEditor e selezionalo nei recenti.

Il pacchetto Windows è stato compilato con MinGW-w64. I test grafici e dell’editor sono stati eseguiti su Linux con Mesa software e finestre fuori schermo. L'avvio nativo su Windows e la compatibilità con una GPU fisica restano da verificare. Per compilare i sorgenti leggi [Compilazione](docs/Compilazione.md).

## Script e cielo

Seleziona un oggetto e premi **Script**. Crea un file oppure scegli uno script esistente. Per un file nuovo, **Save and attach** salva il codice e collega il componente. Premi **Ctrl+S** anche nella finestra principale per salvare la scena. I file sono sotto `Assets/Scripts`. Il codice aggiornato viene letto al Play successivo. Puoi collegare più script allo stesso oggetto ripetendo il comando Script.

Nel modello Sky Pilot, **Glider → Edit** apre `Pilot.dovscript`. Gli anelli e le isole condividono `Drift.dovscript`. La luce della scena usa `Sunlight.dovscript` per attenuarsi di notte. Sono esempi modificabili. Gli anelli servono da riferimento visivo durante il volo. Il modello non include collisioni o punti.

Il menu **Sky** offre **Daylight**, **Sunset**, **Night** e **Solid**. Per regolare ora e nuvole seleziona la camera attiva e modifica **Hour** e **Cloud cover**. L’editor e il gioco condividono il cielo. Nelle altre scene la luce direzionale resta indipendente dal cielo, a meno che uno script non la controlli.

Prima di salvare un vecchio progetto crea una copia. Le scene precedenti sono leggibili. La versione 0.1.0 può perdere i nuovi componenti e parametri se salva una scena aggiornata.

[Guida a DovScript con esempi di codice](docs/DovScript.md)

## Comandi dell’editor

| Azione | Comando |
| --- | --- |
| Creare un oggetto | Menu GameObject oppure + nella gerarchia |
| Selezionare | Clic sulla superficie o sul nome |
| Spostare, ruotare, scalare | 1, 2, 3 e trascinamento degli assi |
| Usare assi locali | Local, con scala sempre locale |
| Agganciare a intervalli | Snap oppure Ctrl durante il trascinamento |
| Guardarsi attorno | Trascina col tasto destro |
| Spostare la vista | WASD, Q ed E con il focus nella vista, Shift accelera |
| Orbitare, spostare lateralmente, zoomare | Alt + tasto sinistro, tasto centrale, rotellina |
| Inquadrare | F, Focus o doppio clic nella gerarchia |
| Cambiare genitore | Trascina un elemento su un altro. Il rilascio sul vuoto lo porta alla radice. Le coordinate locali restano invariate |
| Rinominare, duplicare, eliminare | F2, Ctrl+D, Canc |
| Copiare e incollare | Ctrl+C e Ctrl+V includono i figli |
| Annullare e ripetere | Ctrl+Z e Ctrl+Y su Windows |
| Ritrovare pannelli chiusi | Window → Reset layout |

L’Inspector modifica l’oggetto corrente. Per eliminare più elementi usa Ctrl o Shift nella gerarchia. Il pulsante Add component cerca tra i componenti ancora disponibili. In modalità modifica, una copia di recupero delle modifiche viene scritta ogni 30 secondi in Cache. Per conservare una seconda scena scegli File → Save scene as… sotto Assets/Scenes. Il doppio clic su una scena nel pannello Project la rende la scena iniziale.

## Importare un modello e una texture

Usa **Ctrl+I** oppure trascina un file nella vista. Prova prima `tests/fixtures/peak.obj`, poi `tests/fixtures/stripes.ppm` tenendo selezionato il modello. Vedrai un triangolo con una metà rossa e una verde. L’importatore copia i file nel progetto e genera i metadati. I file sorgente rimangono al loro posto.

- **Modelli**. Assimp legge la geometria statica e il primo canale UV. La selezione file include OBJ, STL, PLY, GLB, glTF, FBX, DAE e 3DS. Il formato provato automaticamente è OBJ. Usa file autonomi. I riferimenti a buffer esterni di glTF e le texture collegate non vengono risolti automaticamente.
- **Immagini**. PNG, JPG, JPEG, BMP, TGA e PPM passano per stb_image. L’immagine viene assegnata alla mesh selezionata. Con una selezione vuota viene creato uno Sprite. Il progetto Empty 2D usa una camera ortografica.
- **Materiali**. Seleziona una mesh, regola albedo, rugosità e metallicità, poi premi **+ Material** nel pannello Project. Per copiare le proprietà su un’altra mesh, selezionala e fai doppio clic sul file .dovmat. Refresh rilegge l’elenco e svuota la cache delle risorse importate.

## Runtime separato

DovRuntime apre la demo del cubo e del triangolo se avviato senza parametri. Puoi trascinare un file .dovscene sull’eseguibile o avviare questa riga da PowerShell nella cartella estratta.

```powershell
.\DovRuntime.exe ".\examples\SkyPilot\Assets\Scenes\Main.dovscene"
```

Se la scena ha script abilitati, i comandi sono gestiti dagli script. Nelle scene senza script attivi, WASD, Q, E e il tasto destro controllano la camera, Spazio sospende la rotazione e R ripristina la camera. Esc chiude la finestra. Vulkan è il backend predefinito e supportato. Le vecchie impostazioni Auto selezionano Vulkan senza fallback. OpenGL 4.5 è deprecato e rimane accessibile esplicitamente tramite `--gl` o nei vecchi progetti OpenGL. Il runtime è un lettore di scene. La produzione di un gioco autonomo con pacchetto .dovpak rimane prevista nella Fase 7.

## Documentazione

- [Stato delle fasi, funzioni sperimentali e limiti](docs/Stato.md)
- [Compilazione e test](docs/Compilazione.md)
- [Architettura e API C++](docs/API.md)
- [Dipendenze e licenze](docs/Dipendenze.md)
- [Specifica originale fornita per il progetto](docs/Specifica.md)

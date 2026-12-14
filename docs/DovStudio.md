# DovStudio · Prima milestone

Apri `DovStudio.exe` e scegli un file `.dovproject`. Da DovEditor puoi anche fare doppio clic su uno script nel pannello Project. Anche Edit nell’Inspector e la creazione di uno script aprono DovStudio direttamente sul progetto corrente. Il pulsante Script apre DovStudio sul progetto se non hai selezionato un oggetto.

- Apri i file dal pannello Project Scripts. Ogni file ha una scheda con cursore, cronologia di modifica e diagnostica indipendenti. Aprire lo stesso file seleziona la scheda esistente.
- Trascina le schede per riordinarle. Usa Ctrl+Tab per cambiarle e Ctrl+W per chiudere quella attiva.
- Ctrl+S salva la scheda attiva. Ctrl+Maiusc+S salva tutte le schede modificate. Se un file è cambiato sul disco, DovStudio blocca il salvataggio per proteggere entrambe le versioni.
- Ctrl+F cerca nel file corrente. Ctrl+Spazio apre i suggerimenti. Il pannello Problems mostra il primo errore di compilazione dello script attivo. Attiva il messaggio per raggiungere la riga.
- Le modifiche salvate saranno lette da DovEditor al prossimo avvio della simulazione.

Ogni progetto aperto ha un processo DovStudio. Le successive aperture di script dello stesso progetto arrivano tramite socket locale. Il progetto e lo script si possono anche passare come argomenti.

```text
DovStudio.exe "C:\Games\MyGame\MyGame.dovproject" Player.dovscript
```

Questa milestone usa il compilatore e l'editor di testo già presenti. L'analisi mostra un errore per scheda alla volta ed è eseguita dopo una breve pausa di scrittura. La vista affiancata e il completamento semantico sono milestone successive.

## Debug Check

Salva la scena in DovEditor, poi usa **Debug → Run Debug Check** o premi **F6** in DovStudio. Il controllo esegue il codice della scena salvata in un processo separato per 120 fotogrammi simulati a 60 Hz. Le modifiche non salvate nelle schede aperte vengono passate come copie. Il controllo non scrive i file del progetto.

Il report indica gli errori con file, evento, oggetto e numero di riga quando disponibile. Con doppio clic vai alla riga. Mostra anche quante callback sono state eseguite e il tempo del passo più lento della simulazione CPU in quella prova. Gli script scollegati dalla scena possono essere compilati, ma non vengono eseguiti. La prova non invia input, non usa Vulkan e non misura gli FPS del gioco. Breakpoint, step e ispezione delle variabili restano da implementare.

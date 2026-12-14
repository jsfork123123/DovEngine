# DovStudio · Prima milestone

Apri `DovStudio.exe` e scegli un file `.dovproject`. Da DovEditor puoi anche fare doppio clic su uno script nel pannello Project. L'editor rapido rimane disponibile dall'Inspector e dal pulsante Script.

- Apri i file dal pannello Project Scripts. Ogni file ha una scheda con cursore, cronologia di modifica e diagnostica indipendenti. Aprire lo stesso file seleziona la scheda esistente.
- Trascina le schede per riordinarle. Usa Ctrl+Tab per cambiarle e Ctrl+W per chiudere quella attiva.
- Ctrl+S salva la scheda attiva. Ctrl+Maiusc+S salva tutte le schede modificate. Se un file è cambiato sul disco, DovStudio blocca il salvataggio per proteggere entrambe le versioni.
- Ctrl+F cerca nel file corrente. Ctrl+Spazio apre i suggerimenti. Il pannello Problems mostra il primo errore di compilazione dello script attivo. Attiva il messaggio per raggiungere la riga.
- Le modifiche salvate saranno lette da DovEditor al prossimo avvio della simulazione.

Ogni progetto aperto ha un processo DovStudio. Le successive aperture di script dello stesso progetto arrivano tramite socket locale. Il progetto e lo script si possono anche passare come argomenti.

```text
DovStudio.exe "C:\Games\MyGame\MyGame.dovproject" Player.dovscript
```

Questa milestone usa il compilatore e l'editor di testo già presenti. L'analisi mostra un errore per scheda alla volta ed è eseguita dopo una breve pausa di scrittura. Il debugger, la vista affiancata e il completamento semantico sono milestone successive.

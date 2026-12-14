# Game UI

In DovEditor, ferma Play e apri **Window → Game UI**. Aggiungi un Panel, Text, Image, Button o Progress bar. Trascina un elemento nell’anteprima oppure modifica offset e dimensioni. Usa Up e Down per cambiare l’ordine di disegno. Gli elementi più in basso nella lista sono disegnati sopra.

## Risoluzioni

Il canvas ha una risoluzione di riferimento, inizialmente 1280 × 720. Gli elementi scalano uniformemente in base alla dimensione che entra nella finestra. L’ancora fissa l’elemento a un bordo, un angolo o al centro e interpreta l’offset in pixel di riferimento. Per il formato verticale puoi impostare una risoluzione di riferimento separata. Prova le anteprime 16:9, 4:3, 21:9 e 9:16. L’anteprima è un aiuto di layout. La resa con il font del gioco è visibile nella scheda Game.

L’elemento Image usa le texture del progetto in Assets/Textures e conserva le proporzioni. Le immagini del canvas vengono campionate a un massimo di 1024 pixel per lato. I testi in gioco usano il font bitmap integrato in maiuscolo, con lettere latine di base, numeri e un set limitato di simboli. L’HUD DovScript esistente continua a funzionare.

## Menu e input

Assegna lo stesso Group agli elementi di un menu. Con **Modal group** il gruppo indicato riceve input prioritario mentre è visibile, libera il mouse e intercetta i clic. Usa Tab e Maiusc+Tab per cambiare pulsante e Invio per attivarlo. Lo script decide se il gioco si mette in pausa o continua mentre il menu è aperto.

Un pulsante produce un clic quando premi e rilasci sopra lo stesso controllo. È disponibile durante l’aggiornamento successivo. Gli ID sono univoci nel canvas. Mantienili allineati ai riferimenti negli script.

```dovscript
class Menu extends Behaviour:
    override void update(float dt):
        if UI.clicked("start"):
            UI.show("menu", false)
        float ready = State.get("ready", 0)
        UI.progress("loading", ready)
        UI.text("status", "READY {}", ready * 100)
```

- `UI.clicked("id")` restituisce un booleano per il fotogramma.
- `UI.show("group", true)` o false mostra o nasconde il gruppo.
- `UI.progress("id", value)` usa un valore da 0 a 1.
- `UI.text("id", "READY")` imposta un testo. Se aggiungi il terzo argomento numerico, il primo `{}` viene sostituito.
- Le modifiche fatte dagli script durante Play sono temporanee. La disposizione creata nell’editor viene salvata nel file scena e inclusa nell’export.

Crea il template **Game UI Lab** per provare il menu, il pulsante Controls, la barra e la riapertura del menu. Il caricamento della demo usa un timer dimostrativo. Per un caricamento reale, fornisci alla barra il progresso del tuo gioco.

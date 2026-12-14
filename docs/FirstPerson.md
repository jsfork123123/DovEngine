# First Person Shooter · Dry Dock

Nel DovHub crea un progetto con il template **First Person Shooter**. Premi Play e clicca nella vista Game. Trova i dieci droni tra i container e il reattore del porto. In alto a destra trovi direzione e distanza orizzontale del più vicino.

| Comando | Azione |
| --- | --- |
| WASD, Shift, Spazio | Movimento, corsa e salto |
| Mouse o frecce | Visuale |
| Tasto sinistro, destro | Impulsi di energia e zoom con dispersione ridotta |
| R | Ricarica manuale. A zero celle parte automaticamente |
| B | Apri o chiudi il negozio. Durante gli acquisti i droni si fermano |
| 1, 2, 3 nel negozio | Recupera fino a 45 HP, aumenta la capacità di 6 celle oppure potenzia gli impulsi |
| Invio dopo la sconfitta | Riavvia il pilota sul posto con tre secondi di protezione. Costa fino a 25 crediti |
| Esc | Libera il mouse nell’editor o chiude il runtime |

Ogni drone vale 25 crediti. I prezzi iniziali sono 20, 30 e 60. I crediti esistono solo nella partita. Dopo una vittoria usa Stop e poi Play per rigiocare.

## Riutilizzo in un altro progetto

Apri **GameObject → Gameplay**. **Install gameplay scripts** copia i sei comportamenti in Assets/Scripts e conserva i file omonimi già esistenti. **First person player** installa anche il pilota, la camera attiva e l’emettitore all’origine. **AI drone** crea un avversario a Z = −8. Le due azioni installano gli script automaticamente. Sposta gli oggetti nell’editor prima di avviare Play. Usa un pilota per scena e aggiungi Collision agli ostacoli.

DovPilot controlla movimento, visuale e vita. DovShop gestisce crediti e acquisti. DovPulse gestisce le celle e il raycast. DovEmitter anima il modello. DovDisplay mostra l’interfaccia. DovDrone pattuglia, insegue, si sposta lateralmente e attacca quando vede il pilota. Modifica i parametri pubblici nell’Inspector o i file DovScript per cambiare le regole.

Il controller è pensato per pavimenti piani. Il salto torna alla quota di partenza. I droni usano sterzate locali e possono fermarsi davanti a ostacoli complessi. Le funzioni di base sono descritte nella [guida DovScript](DovScript.md).

# DovAudio

Crea un progetto **Audio Lab** dal DovHub e premi **Play**. La sfera arancione gira attorno al centro della scena ed emette un tono. Con le cuffie puoi percepire lo spostamento tra i canali e la variazione di volume con la distanza.

## Aggiungere audio a una scena

1. Importa un file WAV tramite **Import Asset** oppure trascinalo nell'editor. Il file viene copiato in `Assets/Audio`.
2. Aggiungi **Audio Listener** alla camera o a un oggetto che rappresenta il punto di ascolto. Il motore usa il primo listener attivo in ordine di scena. Se manca, usa la camera attiva.
3. Aggiungi **Audio Source** all'oggetto che produce il suono. Seleziona un WAV nell'Inspector e regola **Volume**, **Loop** e **Play on start**.
4. Usa **Spatial** per i suoni posizionali. Il volume rimane costante entro **Near distance** e cala fino a zero a **Far distance**. Lascia Spatial disattivato per musica e suoni dell'interfaccia. Le sorgenti spaziali sono miscelate in mono prima di distribuire il segnale tra sinistra e destra.

Play, Pause e Stop nell'editor controllano anche l'uscita audio. I giochi esportati leggono gli stessi WAV da `GameData/Assets/Audio`.

## DovScript

```dovscript
class SoundEffect extends Behaviour:
    override void update(float dt):
        if Input.getKeyDown("Space"):
            audio.volume = 0.6
            Audio.play()
        if Input.getKeyDown("Backspace"):
            Audio.stop()
```

Collega lo script allo stesso oggetto di Audio Source. `Audio.play()` avvia il clip dall'inizio. `Audio.stop()` interrompe i nuovi campioni. Possono restare fino a circa 50 ms di campioni già accodati dal mixer, oltre alla latenza del dispositivo.

La versione attuale supporta WAV decodificabili via SDL3. La decodifica avviene al primo uso. Il limite è 32 MiB per clip decodificata e 128 MiB di clip per sessione. Il mixer è stereo, con attenuazione per distanza e panning. Occlusione, riverbero, streaming da file e Doppler restano da implementare. Se l'uscita audio non si apre, il gioco prosegue e registra il problema nel log.

# DovPhysics 2.3

Per provare l'aggiornamento crea un progetto **Physics Lab** da DovHub. In Play vedrai uno spingitore cinematico, una cassa dinamica, una pila e un muro. Il personaggio azzurro parte sopra una piattaforma mobile. Usa WASD o le frecce per muoverlo, e Spazio per saltare. La rampa, il gradino e il volume viola servono per provare terreno e trigger. Il nuovo preset **First Person Shooter** usa il controller fisico per il giocatore.

## Impostazioni

- **Rigid Body → Static** rende il corpo immobile per la simulazione. Un semplice Collision senza Motion funziona anche come ostacolo statico.
- **Dynamic** usa massa, gravità, forze e impulsi di Motion. La risposta avviene lungo la normale del contatto. Restitution da 0 a 1 regola i rimbalzi. Friction nel componente Collision regola l'attrito.
- **Kinematic** segue Velocity in Motion e può spingere corpi dinamici. Per un movimento controllato da DovScript imposta `motion.velocity` in fixedUpdate.
- **Character** usa un movimento controllato per rampe, gradini e piattaforme traslanti. Imposta Step height e Max slope nell'Inspector. Leggi `body.grounded` per autorizzare il salto.
- **Continuous translation** esegue una scansione delle forme lungo lo spostamento contro ostacoli statici. Aumenta anche i sottopassi per le velocità elevate. **Allow sleep** riduce il lavoro sui corpi dinamici appoggiati e fermi.
- **Trigger** rileva sovrapposizioni senza bloccare il movimento e viene ignorato dai raycast. Ogni collider ha un layer fisico da 0 a 15 e una maschera di 16 bit. Una coppia interagisce quando le due maschere accettano il layer dell'altro.
- **Angular velocity** e **Torque** usano gli assi mondo, in rad/s e N·m. Sono disponibili anche come `body.angularVelocity` e `body.torque`. Gli script possono leggere `body.isCharacter` anche senza componente.

I progetti precedenti senza Rigid Body conservano il movimento legacy. Nel 2.3, trasformazioni, tipi di corpo, parametri e filtri vengono salvati nella scena. Lo stato di riposo e l'appoggio vengono ricalcolati dopo il caricamento.

## Eventi

I callback sono senza parametri. `physics.other` contiene l'identificatore dell'altro oggetto durante il callback e vale zero quando il riferimento non è disponibile. Se ti serve, passa l'identificatore a `Scene.position` dopo aver verificato che sia maggiore di zero.

```dovscript
class Sensor extends Behaviour:
    override void onTriggerEnter():
        Debug.log(physics.other)

    override void onTriggerStay():
        pass

    override void onTriggerExit():
        Debug.log("Left sensor")
```

Per i contatti solidi usa `onCollisionEnter`, `onCollisionStay` e `onCollisionExit`. Gli eventi sono emessi per coppia durante il passo fisico.

## Limiti

Il solver usa forme convesse composte e un punto di contatto rappresentativo per coppia. L'inerzia usa un'approssimazione basata sull'ingombro del corpo. La scansione continua completa riguarda la traslazione contro ostacoli statici. Gli urti tra corpi mobili usano sottopassi fino a 16 per tick e possono ancora attraversarsi a velocità estreme. Il controller segue la traslazione delle piattaforme, mentre il trasporto da piattaforme che ruotano resta da implementare.

# DovEngine 0.2.1 — Shadow & Script update

**Stato: modifica dei sorgenti, non compilata e non collaudata.** L'archivio non include nuovi eseguibili. Il codice parte dalla 0.2.0 consegnata dall'utente. Conservare una copia dei progetti e dei sorgenti originali.

## 1. Culling e ombre

La precedente funzione compose() scartava una mesh fuori dalla camera prima di aggiungerne i triangoli al frame. La funzione shadowMap() utilizzava soltanto quei triangoli, quindi gli oggetti fuori inquadratura smettevano di proiettare ombre. Il passaggio di colore mantiene il culling originale; i triangoli degli oggetti attivi che possono proiettare ombre sono raccolti indipendentemente da esso. Il passaggio d'ombra usa la lista separata, con il rettangolo d'ombra adattato ai ricevitori visibili e scarta i triangoli esterni in spazio luce. La codifica del buffer per Vulkan/OpenGL resta invariata.

Limiti: la risoluzione software rimane 384×384; l'inquadratura dei ricevitori può ancora influire sulla qualità e causare variazioni di campionamento. Il passaggio aggiuntivo richiede CPU e memoria per le mesh attive anche fuori camera. Non è un sistema CSM né un sistema di occlusion culling.

## 2. Script multipli

Seleziona un oggetto, usa Script oppure Add component → DovScript e scegli un file. Ripeti per ogni script. Ogni componente ha Edit, stato abilitato, valori pubblici, Reset values e rimozione indipendenti. L'editor non aggiunge due volte lo stesso file allo stesso oggetto. Durante Play non si possono aggiungere/rimuovere componenti script; si possono abilitare/disabilitare quelli esistenti. Gli script vengono eseguiti nell'ordine degli oggetti e poi nell'ordine di collegamento, per ciascuna fase del lifecycle. Lo stato VM e il limite istruzioni sono per istanza.

Le vecchie scene con `script` singolo restano leggibili. Un solo allegato si salva ancora come `script`; più allegati usano l'array `scripts`. Le vecchie versioni non conoscono l'array e potrebbero perdere tali componenti al salvataggio.

## 3. Nuove API DovScript

Le seguenti API ampliano le componenti già presenti nel motore. Non implementano sistemi esterni mancanti (fisica, audio, collisioni, animazioni, ecc.).

| API | Tipo e comportamento |
|---|---|
| `Input.getAxis("Mouse X")`, `Input.getAxis("Mouse Y")`, `Input.mouseX`, `Input.mouseY` | Float: movimento del mouse in pixel per fotogramma, disponibile in update/lateUpdate, zero nel fixedUpdate. Positivo verso destra/basso. Non moltiplicare nuovamente per deltaTime. |
| `Input.getAxis("WASDHorizontal")`, `Input.getAxis("WASDVertical")` | Assi WASD senza frecce. Gli assi precedenti non cambiano. |
| `Input.getKeyUp("Space")` | Vero nel fotogramma del rilascio, secondo lo stato campionato. |
| `Input.getKey`/`getKeyDown`/`getKeyUp` | Anche cifre 0–9, Ctrl, Alt, Tab, Backspace, MouseLeft, MouseRight, MouseMiddle. Escape resta riservato al runtime. Le scorciatoie dell'editor possono avere priorità. |
| `transform.forward`, `transform.right`, `transform.up` | Vector3 locali nel sistema di coordinate del genitore, sola lettura. Forward è −Z in assenza di rotazione. |
| `renderer.roughness`, `renderer.metallic` | Float 0–1, richiedono Mesh Renderer. |
| `light.color`, `light.shadows` | Vector3 RGB 0–1 e bool, richiedono Directional Light. |
| `camera.fov`, `camera.nearPlane`, `camera.farPlane`, `camera.orthoSize`, `camera.orthographic`, `camera.skybox`, `camera.background` | Parametri della Camera presente sull'oggetto. Gli intervalli di proiezione sono verificati. |
| `spin.degrees` | Vector3, velocità angolare in gradi/s del componente Spin. |
| `gameObject.active`, `gameObject.layer` | Bool di attivazione locale e layer intero 0–31 (il valore numerico viene convertito). |
| `gameObject.hasRenderer`, `gameObject.hasCamera`, `gameObject.hasLight`, `gameObject.hasSpin` | Bool, sola lettura. |
| `Math.floor(x)`, `Math.ceil(x)`, `Math.tan(x)`, `Math.atan2(y,x)`, `Math.pow(x,y)`, `Math.lerp(a,b,t)` | Funzioni numeriche. `lerp` non limita automaticamente t. |
| `Vector3.length(v)`, `Vector3.normalize(v)`, `Vector3.dot(a,b)`, `Vector3.cross(a,b)` | Operazioni vettoriali. La normalizzazione del vettore nullo restituisce zero. |

Il mouse funziona tramite eventi Qt nella vista Game con focus ed eventi SDL nel runtime. Il cursore non viene bloccato o nascosto; al bordo della finestra il movimento può fermarsi. Non si aggiungono funzioni utente, array, un sistema fisico o gestione di oggetti arbitrari.

### Esempio: due script per una camera

Copia `docs/examples/MouseLook.dovscript` e `docs/examples/Walk.dovscript` nella cartella `Assets/Scripts` di un progetto di prova. Collega prima MouseLook e poi Walk alla camera. In Play fai clic nella Game View e prova il mouse, WASD e Shift. L'esempio non include gravità o collisioni.

## Verifica

Sono stati estesi `tests/Render.cpp` (caster fuori camera), `tests/Scripting.cpp` (script multipli, serializzazione, disabilitazione, isolamento dei guasti, input e componenti) e `src/Editor/Main.cpp` (secondo allegato nell'editor). I test non sono stati eseguiti: CMake non trova GLM; i tentativi di recuperare le dipendenze nell'ambiente hanno fallito. I rapporti `Test.txt`, `Windows-PE.txt` e gli screenshot originali documentano soltanto la 0.2.0.

Su Windows, con i prerequisiti descritti in Compilazione.md e le variabili VCPKG_ROOT e VULKAN_SDK configurate:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel 4
ctest --preset windows-x64
```

Controllo manuale: crea un piano illuminato, una mesh che proietta un'ombra e una camera. Inquadra l'ombra senza inquadrare la mesh; l'ombra dovrebbe rimanere. Ripeti per Vulkan e OpenGL. Collega due script diversi allo stesso oggetto, salva e riapri, verifica entrambi gli Inspector, disattivane uno e premi Play/Stop. Verifica inoltre la build e il funzionamento degli esempi storici.

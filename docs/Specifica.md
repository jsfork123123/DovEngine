# DOVENGINE — Specifica tecnica completa

## 1. Obiettivo del progetto

Sviluppa un game engine desktop completo chiamato **DovEngine**, progettato per creare videogiochi 2D e 3D attraverso un editor grafico moderno, intuitivo, professionale e ispirato alle funzionalità fondamentali di Unity.

DovEngine deve essere un motore indipendente, sviluppato prevalentemente in C++20, senza utilizzare Unity, Unreal Engine, Godot o altri game engine come base.

È consentito utilizzare librerie esterne per la fisica, l'audio, l'interfaccia grafica, l'importazione degli asset e altre funzionalità specifiche.

Il motore deve privilegiare:

- Prestazioni elevate.
- Basso consumo di RAM e VRAM.
- Facilità di utilizzo.
- Stabilità.
- Modularità.
- Compatibilità hardware.
- Scalabilità grafica.
- Tempi di caricamento ridotti.
- Libertà di sviluppo.
- Semplicità di esportazione.

Non creare una semplice interfaccia dimostrativa. Crea un vero game engine funzionante, con rendering in tempo reale, gestione delle scene, scripting, fisica, audio e compilazione di videogiochi eseguibili.

## 2. Tecnologie principali

Utilizza le seguenti tecnologie:

- C++20 come linguaggio principale.
- CMake come sistema di compilazione.
- Vulkan come API grafica primaria.
- OpenGL 4.5 come API grafica alternativa.
- Qt 6 per l'interfaccia grafica dell'editor.
- SDL3 per finestre, input e gestione della piattaforma runtime.
- Assimp per l'importazione dei modelli 3D.
- Jolt Physics per la fisica 3D.
- Box2D per la fisica 2D.
- miniaudio per la riproduzione audio.
- GLM per le operazioni matematiche.
- stb_image per il caricamento delle immagini.
- GLSL per la programmazione degli shader.
- shaderc per la compilazione degli shader Vulkan in SPIR-V.
- JSON per i metadati e le configurazioni.

Gestisci le dipendenze attraverso CMake e un sistema riproducibile, come vcpkg, dove possibile.

Non rendere obbligatorie tecnologie proprietarie per avviare il motore.

## 3. Architettura del motore

Dividi DovEngine in moduli indipendenti:

- DovCore: funzionalità fondamentali.
- DovRenderer: rendering e gestione delle GPU.
- DovPhysics: simulazione fisica.
- DovAudio: sistema audio.
- DovScript: linguaggio di scripting.
- DovEditor: interfaccia grafica.
- DovRuntime: esecuzione dei videogiochi.
- DovAssets: gestione degli asset.
- DovScene: gestione delle scene.
- DovProfiler: analisi delle prestazioni.
- DovDebugger: debugging.
- DovBuild: esportazione dei videogiochi.
- DovAdaptive: ottimizzazione automatica.
- DovHub: gestione dei progetti.

Utilizza un'architettura Entity Component System (ECS), affiancata da una gerarchia di oggetti intuitiva nell'editor.

Separa completamente l'editor dal runtime, affinché i videogiochi esportati non contengano l'interfaccia di sviluppo.

Implementa un'astrazione delle API grafiche chiamata DovRHI, che permetta di utilizzare Vulkan e OpenGL attraverso interfacce comuni.

## 4. DovHub — Gestione dei progetti

All'avvio dell'applicazione mostra una finestra chiamata DovHub.

DovHub deve permettere di:

- Creare nuovi progetti.
- Aprire progetti esistenti.
- Visualizzare i progetti recenti.
- Selezionare la posizione del progetto.
- Rinominare i progetti.
- Duplicare i progetti.
- Rimuovere progetti dalla lista senza cancellarne automaticamente i file.
- Selezionare l'API grafica preferita.
- Configurare il profilo grafico iniziale.
- Visualizzare la versione del motore.

Includi diversi template:

1. Empty 3D Project.
2. Empty 2D Project.
3. Basic 3D Environment.
4. First Person Controller.
5. Third Person Controller.
6. 2D Platformer.
7. Graphics Showcase.

Ogni progetto deve utilizzare un file con estensione `.dovproject`.

Struttura standard:

```
MyGame/
    Assets/
        Models/
        Textures/
        Materials/
        Scripts/
        Audio/
        Animations/
        Shaders/
        Prefabs/
        Scenes/
        Fonts/
    Cache/
    ProjectSettings/
    Builds/
    MyGame.dovproject
```

I progetti devono essere indipendenti tra loro e riapribili senza perdere modifiche.

## 5. Interfaccia grafica dell'editor

Crea un editor moderno, professionale, con tema scuro predefinito e tema chiaro opzionale.

L'interfaccia deve essere composta da pannelli ridimensionabili, spostabili e agganciabili.

Layout predefinito:

- Sinistra: Hierarchy.
- Centro: Scene View e Game View.
- Destra: Inspector.
- Parte inferiore: Project Browser e Console.
- Parte superiore: Toolbar e menu principale.

### Hierarchy

Visualizza tutti gli oggetti presenti nella scena.

Implementa:

- Creazione ed eliminazione degli oggetti.
- Duplicazione.
- Rinomina.
- Parenting.
- Drag and drop.
- Ricerca.
- Selezione multipla.
- Attivazione e disattivazione degli oggetti.

### Inspector

Mostra tutte le proprietà dell'oggetto selezionato.

Permetti di modificare:

- Nome.
- Posizione.
- Rotazione.
- Scala.
- Tag.
- Layer.
- Componenti.
- Materiali.
- Variabili pubbliche degli script.
- Impostazioni fisiche.

Aggiungi un pulsante Add Component con barra di ricerca.

### Scene View

Implementa un viewport 3D interattivo con:

- Camera libera.
- Navigazione WASD.
- Orbit camera.
- Zoom.
- Pan.
- Griglia.
- Selezione attraverso il mouse.
- Gizmo di posizione, rotazione e scala.
- Modalità locale e globale.
- Snapping.
- Visualizzazione wireframe.
- Modalità prospettica e ortografica.
- Anteprima di luci, collider e camere.
- Messa a fuoco dell'oggetto selezionato.

### Game View

Visualizza il gioco attraverso la camera attiva.

Includi:

- Risoluzione personalizzabile.
- Selezione aspect ratio.
- Modalità fullscreen.
- Contatore FPS.
- Statistiche di rendering.
- Simulazione di differenti impostazioni grafiche.

### Toolbar

Includi i pulsanti:

- Play.
- Pause.
- Stop.
- Step Frame.
- Move.
- Rotate.
- Scale.
- Save Scene.
- Build Game.

Le modifiche effettuate durante Play Mode non devono alterare permanentemente la scena originale, salvo applicazione esplicita da parte dell'utente.

### Funzionalità generali

Implementa Undo e Redo, copia e incolla, scorciatoie da tastiera, salvataggio automatico, recupero dopo crash e layout personalizzabili.

## 6. GameObject e componenti

Ogni elemento della scena deve essere rappresentato da un GameObject associato a una o più componenti ECS.

Componenti fondamentali:

- Transform.
- Mesh Renderer.
- Mesh Filter.
- Sprite Renderer.
- Camera.
- Directional Light.
- Point Light.
- Spot Light.
- Area Light, se supportata.
- Rigidbody.
- Rigidbody 2D.
- Box Collider.
- Sphere Collider.
- Capsule Collider.
- Mesh Collider.
- Character Controller.
- Audio Source.
- Audio Listener.
- Animator.
- Particle System.
- Script Component.
- Canvas.
- Text.
- Button.
- Image.
- Terrain.
- Navigation Agent.
- Reflection Probe.
- Light Probe.
- LOD Group.

Ogni GameObject deve possedere un identificatore UUID persistente.

Supporta gerarchie parent-child, attivazione, disattivazione, tag e layer.

Implementa anche la creazione immediata di oggetti primitivi:

- Cube.
- Sphere.
- Capsule.
- Cylinder.
- Plane.
- Quad.
- Empty Object.
- Camera.
- Light.
- Sprite.
- UI Canvas.
- Terrain.

## 7. Sistema di rendering

Implementa un renderer moderno, compatibile con videogiochi sia semplici sia graficamente avanzati.

Vulkan deve essere il backend principale, mentre OpenGL deve fornire un'alternativa per hardware compatibile che non supporta tutte le funzionalità Vulkan.

Supporta:

- Forward Rendering.
- Deferred Rendering.
- Physically Based Rendering (PBR).
- HDR.
- Shadow Mapping.
- Cascaded Shadow Maps.
- Ambient Occlusion.
- Screen Space Reflections.
- Bloom.
- Fog.
- Volumetric Fog.
- Depth of Field.
- Motion Blur.
- Color Grading.
- Tone Mapping.
- FXAA.
- MSAA.
- TAA.
- Skybox.
- Image Based Lighting.
- Reflection Probes.
- Light Probes.
- Frustum Culling.
- Occlusion Culling.
- GPU Instancing.
- Static e Dynamic Batching.
- Level of Detail.
- Texture Streaming.
- Render Texture.

Aggiungi profili di rendering:

- Lightweight: per giochi 2D, low-poly e hardware modesto.
- Standard: per videogiochi 3D tradizionali.
- High Fidelity: per giochi graficamente avanzati.
- Custom: completamente configurabile.

Non attivare automaticamente effetti incompatibili con l'hardware.

## 8. Dov Adaptive Rendering — Tecnologia proprietaria

Sviluppa un sistema intelligente di ottimizzazione chiamato Dov Adaptive Rendering, abbreviato DAR.

Il suo obiettivo è adattare automaticamente il motore alle capacità reali del computer sul quale viene eseguito il gioco.

### Dov Pre-Benchmark

Al primo avvio del gioco, esegui un breve benchmark automatico e configurabile prima di caricare la scena principale.

Rileva:

- Modello della CPU.
- Numero di core e thread.
- Modello della GPU.
- VRAM disponibile.
- RAM disponibile.
- API grafiche supportate.
- Estensioni Vulkan disponibili.
- Supporto hardware al ray tracing.
- Disponibilità delle tecnologie di upscaling.
- Prestazioni del rendering.
- Velocità di compilazione degli shader.
- Velocità di caricamento degli asset.

Esegui diversi test grafici controllati:

- Rendering di geometrie.
- Elaborazione delle texture.
- Illuminazione.
- Ombre.
- Compute shader.
- Post-processing.
- Ray tracing, esclusivamente quando supportato.

Calcola punteggi separati per CPU, GPU, memoria e funzionalità grafiche.

Genera automaticamente un profilo:

- Ultra Low.
- Low.
- Medium.
- High.
- Ultra.
- Custom.

Salva i risultati localmente per evitare di ripetere inutilmente il benchmark.

Ripeti il test se vengono rilevati cambiamenti hardware, aggiornamenti significativi dei driver oppure su richiesta dell'utente.

### Adaptive Shader Loading

Utilizza i risultati del benchmark per determinare:

- Quali varianti degli shader caricare.
- Quali pipeline grafiche preparare anticipatamente.
- Quali effetti grafici abilitare.
- La complessità delle ombre.
- La risoluzione delle texture.
- Il numero di luci dinamiche.
- La distanza di rendering.
- La complessità dei materiali.
- La qualità dei riflessi.

Non compilare inutilmente tutte le possibili combinazioni di shader.

Prepara prioritariamente le pipeline necessarie alla scena iniziale e carica progressivamente quelle delle scene successive.

Implementa una pipeline cache persistente, associata a GPU, driver, versione degli shader e configurazione del motore.

Gestisci il caricamento asincrono e utilizza shader di fallback temporanei quando appropriato, riducendo gli scatti durante il gameplay.

### Real-Time Adaptive Quality

Durante l'esecuzione, analizza:

- FPS.
- Frame time.
- GPU frame time.
- CPU frame time.
- Utilizzo della memoria.
- Utilizzo della VRAM.
- Stabilità delle prestazioni.

Se il gioco non raggiunge il frame rate desiderato, modifica gradualmente le impostazioni grafiche compatibili.

Seleziona un target configurabile, ad esempio 30, 60, 120 o 144 FPS.

Evita cambiamenti continui della qualità attraverso soglie, medie temporali e intervalli minimi tra le regolazioni.

Non modificare la fisica, la logica di gioco o elementi necessari al gameplay.

Permetti al giocatore e allo sviluppatore di disabilitare completamente l'ottimizzazione automatica.

## 9. Dov Memory Manager

Implementa un sistema di gestione intelligente della memoria.

Funzionalità:

- Monitoraggio della RAM e della VRAM.
- Caricamento asincrono degli asset.
- Scaricamento degli asset non utilizzati.
- Texture streaming con mipmap.
- Memory pooling.
- Allocatori specializzati.
- Caricamento progressivo dei modelli.
- Budget di memoria configurabili.
- Rilevamento delle memory leak.
- Gestione sicura della durata delle risorse GPU.

Evita di caricare tutti gli asset del gioco contemporaneamente.

Implementa un sistema di priorità basato sulla scena attiva, sulla visibilità, sulla distanza dalla camera e sulle dipendenze degli asset.

## 10. Ray tracing

Implementa il supporto opzionale al ray tracing hardware attraverso le estensioni Vulkan appropriate.

Includi progressivamente:

- Ray Traced Reflections.
- Ray Traced Shadows.
- Ray Traced Ambient Occlusion.
- Ray Traced Global Illumination.
- Denoising.
- Rendering ibrido rasterizzazione/ray tracing.

Rileva automaticamente se la GPU supporta le funzionalità necessarie.

Su GPU incompatibili utilizza tecniche rasterizzate equivalenti quando disponibili.

Il ray tracing non deve essere obbligatorio per avviare il motore o un gioco.

Aggiungi impostazioni di qualità configurabili nell'editor.

## 11. NVIDIA DLSS e upscaling

Predisponi l'integrazione opzionale di NVIDIA DLSS attraverso gli SDK ufficiali e le relative condizioni di licenza.

Supporta, quando compatibile:

- DLSS Super Resolution.
- DLSS Frame Generation.
- DLAA.
- Ray Reconstruction come funzionalità avanzata futura.

Aggiungi preset:

- Quality.
- Balanced.
- Performance.
- Ultra Performance.

Implementa un'interfaccia astratta DovUpscaler per consentire anche l'integrazione futura di AMD FSR e Intel XeSS.

Il renderer deve fornire i dati necessari alle tecnologie integrate, inclusi motion vectors, depth buffer, jitter ed exposure quando richiesti.

In assenza di hardware o SDK compatibile, utilizza un metodo di upscaling alternativo o la risoluzione nativa.

Il motore deve poter essere compilato anche senza gli SDK proprietari.

## 12. Material Editor

Crea un editor dei materiali simile a quello di Unity.

L'utente deve poter creare un materiale direttamente dal Project Browser attraverso:

Create > Material

Ogni materiale deve essere salvato come file `.dovmat`.

Proprietà:

- Albedo Color.
- Albedo Texture.
- Metallic.
- Roughness.
- Smoothness, come rappresentazione alternativa della roughness.
- Normal Map.
- Height Map.
- Ambient Occlusion.
- Emission Color.
- Emission Intensity.
- Opacity.
- Alpha Clipping.
- Transparency.
- Texture Tiling.
- Texture Offset.
- UV Channel.
- Double Sided.
- Render Queue.

Supporta colori RGB e RGBA attraverso un color picker.

Aggiungi una preview tridimensionale del materiale applicato a una sfera, un cubo o un piano.

Permetti di assegnare i materiali agli oggetti attraverso drag and drop.

Includi shader predefiniti:

- Standard PBR.
- Unlit.
- Transparent.
- Sprite.
- Terrain.
- Water.
- Skybox.
- Emissive.
- Toon.
- UI.

Permetti la creazione di shader personalizzati.

In una fase avanzata implementa un sistema visuale a nodi chiamato DovShaderGraph.

## 13. Importazione degli asset

Implementa un sistema professionale di importazione degli asset.

### Modelli 3D

Supporta, attraverso importatori appropriati:

- FBX.
- OBJ.
- STL.
- GLTF.
- GLB.
- DAE.
- PLY.
- 3DS.

Importa, dove supportato dal formato:

- Geometria.
- Normali.
- UV.
- Tangenti.
- Materiali.
- Texture.
- Scheletri.
- Bone weights.
- Animazioni.
- Gerarchia dei nodi.
- Submesh.

### Texture e sprite

Supporta:

- PNG.
- JPG.
- JPEG.
- BMP.
- TGA.
- DDS.
- HDR.
- EXR.
- KTX2.

Permetti di modificare:

- Compressione.
- Risoluzione.
- Filter Mode.
- Wrap Mode.
- Mipmaps.
- Anisotropic Filtering.
- Color Space.
- Sprite Pivot.
- Pixels Per Unit.

### Audio e font

Supporta:

- WAV.
- MP3.
- OGG.
- FLAC.
- TTF.
- OTF.

Utilizza decoder aggiuntivi quando necessari.

Implementa importazione tramite drag and drop, rilevamento automatico delle modifiche ai file, reimportazione e file di metadati con UUID persistenti.

Mantieni i riferimenti agli asset anche quando vengono spostati o rinominati.

## 14. Sistema delle camere

Implementa un componente Camera completo.

Proprietà:

- Field of View.
- Near Clipping Plane.
- Far Clipping Plane.
- Perspective.
- Orthographic.
- Orthographic Size.
- Clear Color.
- Skybox.
- Background Color.
- Rendering Layers.
- Priority.
- Viewport Rect.
- Render Target.
- Post Processing.
- Exposure.

Supporta più camere nella stessa scena, cambi di camera durante il gameplay e rendering verso texture.

Includi strumenti per:

- First Person Camera.
- Third Person Camera.
- Camera Follow.
- Cinematic Camera.
- Orbit Camera.
- Camera Shake.
- Camera Smoothing.

Separa la camera dell'editor dalla camera effettiva del videogioco.

## 15. DovScript — Linguaggio proprietario

Progetta un linguaggio di programmazione proprietario chiamato DovScript.

DovScript deve combinare la leggibilità e la semplicità di Python con la struttura, le classi e la tipizzazione di Java.

Deve includere:

- Variabili.
- Tipizzazione statica opzionale con inferenza.
- Classi.
- Ereditarietà.
- Funzioni.
- Oggetti.
- Costruttori.
- Array.
- Liste.
- Dizionari.
- Enumerazioni.
- Interfacce.
- Moduli.
- Eccezioni.
- Cicli.
- Condizioni.
- Coroutine.
- Operatori matematici.
- Commenti.
- Funzioni lambda.
- Garbage collection o gestione automatica della memoria.

Utilizza indentazione significativa, simile a Python, con una sintassi coerente e formalmente documentata.

Esempio di script:

```python
import dov.engine
import dov.input

class PlayerController extends Behaviour:

    public float speed = 5.0
    public float rotationSpeed = 120.0

    private Rigidbody body

    override void start():
        body = getComponent(Rigidbody)

    override void update(float deltaTime):
        float horizontal = Input.getAxis("Horizontal")
        float vertical = Input.getAxis("Vertical")

        Vector3 movement = Vector3(
            horizontal,
            0,
            vertical
        )

        transform.position += movement * speed * deltaTime

    override void onDestroy():
        Debug.log("Player destroyed")
```

Implementa eventi di lifecycle:

- awake()
- start()
- update()
- fixedUpdate()
- lateUpdate()
- onEnable()
- onDisable()
- onDestroy()
- onCollisionEnter()
- onCollisionStay()
- onCollisionExit()
- onTriggerEnter()
- onTriggerExit()

Crea una vera implementazione del linguaggio composta da:

1. Lexer.
2. Parser.
3. Abstract Syntax Tree.
4. Analisi semantica.
5. Sistema dei tipi.
6. Compilatore bytecode.
7. Virtual Machine.
8. Gestione della memoria.
9. Binding verso le API del motore.
10. Debugger.

I file DovScript devono utilizzare l'estensione `.dovscript`.

Integra nell'editor:

- Syntax highlighting.
- Autocompletamento.
- Error highlighting.
- Go to Definition.
- Ricerca delle funzioni.
- Breakpoint.
- Formattazione automatica.
- Compilazione degli script.
- Hot Reload, quando lo stato può essere preservato in sicurezza.

Le variabili pubbliche o contrassegnate come esportabili devono essere modificabili attraverso l'Inspector.

DovScript deve essere un linguaggio realmente funzionante, non una semplice estensione rinominata di Python.

## 16. Scripting C++

Oltre a DovScript, consenti agli sviluppatori di programmare direttamente in C++.

Crea un SDK pubblico per accedere alle funzionalità del motore.

Esempio:

```cpp
#include <DovEngine/DovEngine.hpp>

class RotatingObject : public Dov::Behaviour
{
public:
    float speed = 45.0f;

    void Update(float deltaTime) override
    {
        transform.Rotate(
            Dov::Vector3(0, speed * deltaTime, 0)
        );
    }
};

DOV_REGISTER_COMPONENT(RotatingObject);
```

Supporta:

- Creazione automatica dei file sorgente.
- Compilazione attraverso CMake.
- Collegamento con Visual Studio e VS Code.
- Moduli DLL.
- Registrazione delle componenti.
- Esposizione delle proprietà nell'Inspector.
- Debugging nativo.
- Reload dei moduli quando possibile.

Utilizza confini ABI stabili per i moduli dinamici, evitando di esporre tipi STL attraverso interfacce binarie incompatibili.

## 17. Sistema fisico

Implementa fisica 2D e 3D.

Funzionalità:

- Gravity.
- Rigidbody.
- Collision Detection.
- Trigger.
- Collision Layers.
- Raycast.
- Shape Cast.
- Continuous Collision Detection.
- Friction.
- Restitution.
- Mass.
- Drag.
- Constraints.
- Joints.
- Character Controller.

Permetti di creare Physics Materials.

Rendi modificabili dall'Inspector tutte le proprietà fisiche.

Utilizza un timestep fisso, indipendente dal frame rate grafico.

Aggiungi un Physics Debugger per visualizzare collider, contatti e volumi fisici.

## 18. Sistema di animazione

Implementa:

- Skeletal Animation.
- Keyframe Animation.
- Animation Clips.
- Animation Timeline.
- Animation Controller.
- State Machine.
- Animation Transitions.
- Blend Trees 1D e 2D.
- Animation Layers.
- Animation Events.
- Root Motion.
- Animation Retargeting come funzionalità avanzata.

Crea un Animator Editor visuale a nodi.

Permetti l'importazione delle animazioni dai modelli FBX e GLTF compatibili.

Gli script devono poter controllare parametri Float, Integer, Boolean e Trigger.

## 19. Sistema 2D

DovEngine deve supportare nativamente lo sviluppo di videogiochi 2D.

Includi:

- Sprite Renderer.
- Sprite Editor.
- Sprite Atlas.
- Sprite Sheets.
- Sprite Animation.
- Tilemap Editor.
- Tile Palette.
- Sorting Layers.
- Order in Layer.
- 2D Lighting.
- 2D Shadows.
- 2D Physics.
- Orthographic Camera.
- Pixel Perfect Camera.
- Parallax.

Il renderer 2D deve poter funzionare senza caricare inutilmente tutte le funzionalità avanzate del renderer 3D.

## 20. Sistema UI

Implementa un editor grafico per la creazione delle interfacce dei videogiochi.

Componenti:

- Canvas.
- Panel.
- Button.
- Text.
- Image.
- Slider.
- Progress Bar.
- Toggle.
- Checkbox.
- Dropdown.
- Input Field.
- Scroll View.
- Grid Layout.
- Vertical Layout.
- Horizontal Layout.

Supporta:

- Anchor.
- Pivot.
- Scaling.
- Font personalizzati.
- Eventi.
- Drag and drop.
- Navigazione tramite tastiera e controller.
- Adattamento a differenti risoluzioni.
- UI nello spazio 3D e sullo schermo.

## 21. Sistema audio

Implementa:

- Audio Source.
- Audio Listener.
- Audio Mixer.
- Audio Groups.
- Audio 2D.
- Audio spaziale 3D.
- Volume.
- Pitch.
- Loop.
- Stereo Panning.
- Distance Attenuation.
- Doppler Effect.
- Reverb.
- Audio Streaming.

Aggiungi un Audio Mixer Editor per gestire musica, effetti sonori, dialoghi e volume generale.

## 22. Terrain Editor

Crea un sistema per generare e modificare ambienti naturali.

Includi:

- Creazione di terreni.
- Sculpting.
- Raise e Lower.
- Smooth.
- Flatten.
- Texture Painting.
- Heightmap Import.
- Erba.
- Vegetazione.
- Alberi.
- Terrain LOD.
- Terrain Collider.
- Suddivisione in chunk.

Il sistema deve supportare il caricamento progressivo dei terreni estesi.

## 23. Particle System

Implementa un sistema di particelle configurabile.

Proprietà:

- Emission Rate.
- Lifetime.
- Start Color.
- End Color.
- Start Size.
- Velocity.
- Gravity.
- Rotation.
- Shape.
- Texture.
- Noise.
- Collision.
- Bursts.
- Trails.

Permetti l'anteprima delle particelle direttamente nella Scene View.

Prevedi simulazioni CPU e, quando supportate, GPU.

## 24. Prefab e gestione delle scene

Implementa un sistema Prefab che permetta di salvare GameObject, gerarchie e componenti come asset riutilizzabili.

Utilizza l'estensione `.dovprefab`.

Supporta:

- Prefab Instances.
- Prefab Overrides.
- Nested Prefabs.
- Apply Changes.
- Revert Changes.
- Unpack Prefab.

Le scene devono utilizzare l'estensione `.dovscene`.

Implementa:

- Creazione e salvataggio delle scene.
- Caricamento sincrono e asincrono.
- Scene additive.
- Transizioni.
- Scene persistenti.
- Oggetti persistenti tra scene.
- Elenco delle scene da includere nella build.

## 25. Input System

Crea un sistema di input configurabile.

Supporta:

- Tastiera.
- Mouse.
- Controller Xbox.
- Controller compatibili.
- Input analogici.
- Input digitali.
- Rimappatura dei comandi.
- Action Maps.
- Dead Zone.
- Sensibilità.
- Mouse locking.

Permetti agli sviluppatori di creare azioni personalizzate come Move, Jump, Interact e Pause senza dipendere direttamente da un singolo tasto fisico.

## 26. Intelligenza artificiale e navigazione

Implementa le funzionalità fondamentali per gli NPC:

- Navigation Mesh.
- Pathfinding A*.
- Navigation Agent.
- Navigation Obstacles.
- Waypoints.
- State Machines.
- Behavior Trees come funzionalità avanzata.

Aggiungi un Navigation Editor per generare e visualizzare le aree percorribili.

## 27. Debugger e Console

Crea un debugger integrato per DovScript e un sistema di integrazione con i debugger nativi C++.

Supporta:

- Breakpoint.
- Step Into.
- Step Over.
- Step Out.
- Continue.
- Watch Variables.
- Call Stack.
- Ispezione delle variabili locali.
- Ispezione delle proprietà dei GameObject.
- Runtime Errors.
- Exception Tracking.
- Collegamento agli errori nel codice sorgente.

La Console deve mostrare:

- Info.
- Warnings.
- Errors.
- Debug Messages.

Aggiungi filtri, ricerca, cancellazione dei messaggi e apertura del relativo file sorgente.

Gli errori negli script non devono causare inutilmente la chiusura dell'intero editor.

## 28. DovProfiler

Implementa uno strumento professionale di analisi delle prestazioni.

Mostra in tempo reale:

- FPS.
- CPU frame time.
- GPU frame time.
- RAM utilizzata.
- VRAM utilizzata.
- Draw Calls.
- Triangoli renderizzati.
- Oggetti visibili.
- Tempo della fisica.
- Tempo degli script.
- Tempo di caricamento degli asset.
- Compilazione delle pipeline.

Aggiungi grafici temporali, registrazione delle sessioni e analisi dei singoli frame.

Implementa anche un Frame Debugger per esaminare le operazioni di rendering di un frame.

## 29. Project Settings

Crea una finestra centralizzata contenente:

- Graphics.
- Quality.
- Physics.
- Audio.
- Input.
- Time.
- Tags and Layers.
- Player Settings.
- Window Settings.
- Scripting.
- Rendering Pipeline.
- Adaptive Rendering.
- Build Settings.

Tutte le configurazioni devono essere salvate nella cartella del progetto.

## 30. Esportazione Windows

DovEngine deve esportare esclusivamente videogiochi per Windows x64.

Crea una finestra Build Settings che permetta di configurare:

- Nome del gioco.
- Nome dello sviluppatore.
- Versione.
- Icona dell'eseguibile.
- Risoluzione iniziale.
- Fullscreen.
- Windowed Mode.
- Borderless Mode.
- API grafica predefinita.
- Scene incluse.
- Compressione degli asset.
- Development Build.
- Release Build.

L'esportazione deve produrre una struttura simile a:

```
MyGame/
    MyGame.exe
    DovRuntime.dll
    GameData.dovpak
    Config/
    Dependencies/
```

Implementa Build e Build and Run.

Il videogioco esportato deve poter funzionare senza installare DovEngine, purché il computer soddisfi i requisiti hardware e software necessari.

Non implementare esportazione Android, iOS, Linux, macOS, WebGL o console.

## 31. Affidabilità e qualità del codice

Il progetto deve includere:

- RAII.
- Smart pointers.
- Gestione sicura delle risorse.
- Multithreading.
- Job System.
- Logging.
- Error handling.
- Unit test.
- Integration test.
- Validazione Vulkan durante lo sviluppo.
- Crash reports locali.
- Documentazione delle API.
- Controlli di compatibilità hardware.
- Verifica delle licenze delle dipendenze.

Evita memory leak, dipendenze circolari, race condition e classi monolitiche.

Non inserire telemetria obbligatoria.

Non richiedere connessioni Internet per creare, aprire o compilare un progetto dopo l'installazione delle dipendenze necessarie.

## 32. Roadmap di sviluppo obbligatoria

Non tentare di implementare tutte le funzionalità contemporaneamente.

### Fase 1 — Core Engine

- Struttura CMake.
- Finestra.
- Vulkan.
- OpenGL.
- Rendering di un triangolo.
- Rendering di un cubo.
- Camera.
- Transform.
- ECS.
- Logging.

### Fase 2 — Editor

- DovHub.
- Gestione dei progetti.
- Hierarchy.
- Inspector.
- Scene View.
- Game View.
- Project Browser.
- Gizmo.
- Salvataggio delle scene.

### Fase 3 — Rendering e asset

- Importazione dei modelli.
- Texture.
- Materiali.
- Albedo Color.
- Illuminazione.
- Ombre.
- PBR.
- Skybox.

### Fase 4 — Gameplay

- Fisica.
- Input.
- Audio.
- Scripting C++.
- DovScript.
- Play Mode.
- Debugger.
- Prefab.

### Fase 5 — Strumenti avanzati

- Animazioni.
- UI.
- Sistema 2D.
- Terrain.
- Particle System.
- Navigation.
- Profiler.

### Fase 6 — Tecnologie proprietarie

- Dov Pre-Benchmark.
- Adaptive Shader Loading.
- Dov Memory Manager.
- Real-Time Adaptive Quality.
- Ray Tracing.
- DLSS.
- Shader Graph.

### Fase 7 — Distribuzione

- Esportazione Windows.
- Asset packaging.
- Ottimizzazione.
- Test di compatibilità.
- Documentazione.
- Installer dell'editor.

Ogni fase deve produrre una versione compilabile e verificabile del motore.

## 33. Requisiti finali per l'AI sviluppatrice

Genera codice sorgente reale, organizzato e funzionante.

Non utilizzare pseudocodice come sostituto delle implementazioni fondamentali.

Non creare pulsanti che non eseguono alcuna operazione.

Non dichiarare una funzionalità completata se non è stata implementata e verificata.

Se una tecnologia avanzata non è ancora implementabile, contrassegnala chiaramente come Planned o Experimental.

Fornisci:

- Tutti i file sorgente.
- Header C++.
- File CMake.
- Shader.
- Dipendenze.
- Risorse dell'interfaccia.
- Documentazione.
- Istruzioni di compilazione.
- Progetti di esempio.
- Test automatici.
- Elenco delle funzionalità completate.
- Elenco delle funzionalità mancanti.

Inizia dalla Fase 1 e procedi incrementalmente, verificando la compilazione e il funzionamento di ogni modulo prima di aggiungere il successivo.

Il risultato finale deve essere un game engine indipendente chiamato DovEngine, intuitivo come Unity, estensibile attraverso C++ e DovScript e caratterizzato da un sistema intelligente di ottimizzazione grafica.

Il motto ufficiale del progetto è:

**DovEngine — Build without limits.**




## 34. Dov Pre-Baking — Sistema di ricostruzione degli asset

Implementa una tecnologia proprietaria chiamata Dov Pre-Baking (DPB), progettata per ridurre le dimensioni dei videogiochi distribuiti e ottimizzare la gestione degli asset.

### 34.1 — Dov Asset Compiler

Crea un compilatore di asset in grado di analizzare:

- Texture.
- Sprite.
- Sprite sheet.
- Materiali.
- Texture procedurali.
- Modelli 3D.
- Asset duplicati.
- Mappe di illuminazione.
- Normal map.
- Heightmap.

Durante l'esportazione del gioco, determina automaticamente il metodo di rappresentazione più efficiente per ciascun asset.

Supporta:

- Compressione lossless.
- Rappresentazione binaria compatta.
- Palette compression lossless.
- Run-length encoding.
- Delta encoding.
- Zstandard.
- Deduplicazione tramite content hashing.
- Compressione condivisa tra asset simili.
- Generazione procedurale deterministica.

Non convertire indiscriminatamente ogni immagine in array C++ o codice sorgente, poiché questo potrebbe aumentare le dimensioni del gioco.

Seleziona sempre il metodo che produce il miglior risultato in termini di dimensioni, qualità e tempo di ricostruzione.

### 34.2 — Dov Procedural Asset Language

Crea un linguaggio interno chiamato DovPAL, Dov Procedural Asset Language.

DovPAL deve rappresentare attraverso istruzioni compatte gli asset che possono essere ricostruiti proceduralmente.

Supporta:

- Colori.
- Gradienti.
- Forme geometriche.
- Pattern ripetuti.
- Noise.
- Texture di mattoni.
- Texture del terreno.
- Texture di legno.
- Texture metalliche.
- Sprite geometrici.
- Maschere.
- Operazioni matematiche.
- Combinazione di livelli.
- Trasformazioni.
- Generazione di mipmap.

Esempio indicativo:

```
texture BrickWall:
    resolution = 1024, 1024
    seed = 12745
    base_color = #984D38

    pattern bricks:
        rows = 16
        columns = 8
        offset = 0.5

    mortar:
        color = #777777
        width = 0.025

    noise:
        type = perlin
        intensity = 0.12

    generate_normal_map()
    generate_mipmaps()
```

Il linguaggio deve essere compilato in bytecode compatto durante l'esportazione.

La generazione deve essere deterministica e riproducibile.

Non sostituire automaticamente una texture artistica originale con una versione procedurale approssimativa senza autorizzazione dello sviluppatore.

### 34.3 — DovBake Package

Introduci un formato proprietario con estensione `.dovbake`.

Il pacchetto deve contenere:

- Ricette procedurali.
- Asset compressi.
- Metadati.
- Dipendenze.
- Identificatori UUID.
- Hash di integrità.
- Versione del formato.
- Informazioni necessarie alla ricostruzione.

Gli asset duplicati devono essere memorizzati una sola volta.

### 34.4 — First Launch Baking

Al primo avvio del videogioco:

1. Analizza l'hardware.
2. Esegui Dov Pre-Benchmark.
3. Identifica gli asset necessari.
4. Decomprimi gli asset lossless.
5. Ricostruisci gli asset procedurali.
6. Genera mipmap e risorse derivate.
7. Prepara gli shader e le pipeline prioritarie.
8. Salva i risultati nella cache locale.
9. Avvia il gioco.

Mostra una schermata di caricamento contenente:

- Percentuale di completamento.
- Asset elaborati.
- Operazione corrente.
- Utilizzo della memoria.
- Spazio occupato dalla cache.

Utilizza multithreading e compute shader quando appropriato e supportato dall'hardware.

Prepara prioritariamente gli asset della scena iniziale, consentendo la ricostruzione progressiva delle risorse secondarie.

### 34.5 — Persistent Asset Cache

Salva gli asset ricostruiti in una cache persistente.

La cache deve supportare:

- Validazione tramite hash.
- Ricostruzione selettiva.
- Aggiornamenti incrementali.
- Ripristino dopo interruzioni.
- Eliminazione degli asset obsoleti.
- Limiti di spazio configurabili.
- Rilevamento dei dati corrotti.

Non ripetere l'intero processo a ogni avvio.

Permetti al giocatore di eliminare o rigenerare la cache.

### 34.6 — Compression Profiles

Aggiungi diversi profili di esportazione:

- Original: conserva gli asset originali.
- Lossless: compressione senza perdita di qualità.
- Procedural: utilizza ricette procedurali autorizzate.
- Hybrid: combina automaticamente i metodi compatibili.
- Maximum Compression: consente anche compressioni lossy, esclusivamente con autorizzazione dello sviluppatore.

In modalità Lossless, verifica che gli asset ricostruiti siano identici ai dati originali attraverso hash e confronti appropriati.

Non promettere percentuali di compressione universali.

### 34.7 — DovBake Analyzer

Crea una finestra nell'editor che mostri:

- Dimensione originale del progetto.
- Dimensione del pacchetto esportato.
- Dimensione dopo la ricostruzione.
- Percentuale di compressione effettiva.
- Asset duplicati eliminati.
- Asset procedurali.
- Tempo misurato o stimato di ricostruzione.
- Spazio necessario per la cache.

Permetti di configurare individualmente il metodo di compressione di ogni asset.

## 35. Dov Smart World Streaming

Implementa una tecnologia proprietaria chiamata Dov Smart World Streaming (DSWS), progettata per supportare videogiochi open world e ambienti estesi senza caricare l'intero mondo contemporaneamente.

### 35.1 — Dynamic Chunk System

Suddividi automaticamente il mondo in chunk tridimensionali o bidimensionali.

La dimensione predefinita dei chunk orizzontali deve essere di 100 × 100 metri.

Permetti dimensioni personalizzabili:

- 25 metri.
- 50 metri.
- 100 metri.
- 200 metri.
- 500 metri.
- Custom.

Ogni chunk deve poter contenere:

- Modelli.
- Terreno.
- Materiali.
- Texture.
- Collider.
- NPC.
- Vegetazione.
- Luci.
- Audio.
- Script.
- Oggetti interattivi.

Ogni chunk deve possedere un identificatore persistente e un elenco delle proprie dipendenze.

### 35.2 — Chunk States

Implementa i seguenti stati:

- Unloaded: chunk non presente in memoria.
- Prefetching: caricamento anticipato in corso.
- Resident: chunk presente in RAM.
- GPU Ready: risorse grafiche disponibili sulla GPU.
- Active: chunk attivo nella simulazione.
- Visible: chunk candidato al rendering.
- Dormant: chunk mantenuto in memoria con simulazione ridotta.
- Unloading: rilascio controllato delle risorse.

Separa la visibilità grafica dallo stato della simulazione e dalla presenza in memoria.

### 35.3 — Basic Occlusion

Implementa una modalità di ottimizzazione chiamata Basic Occlusion.

Questa modalità deve utilizzare:

- Camera Frustum Culling.
- Distance Culling.
- Bounding Boxes.
- Bounding Spheres.
- Spatial Partitioning.
- Occlusion Culling tramite tecniche compatibili con il backend grafico.

Gli oggetti fuori dal campo visivo della camera non devono generare draw call inutili.

Gli oggetti nascosti da edifici, muri o altri elementi opachi devono essere esclusi dal rendering quando il sistema può determinarlo in modo affidabile.

Gli oggetti dietro la camera devono rimanere disponibili in memoria se appartengono a chunk residenti.

Quando il giocatore ruota la camera, gli oggetti devono tornare visibili senza richiedere la ricompilazione dell'intera scena.

La fisica, gli script e l'audio devono seguire regole indipendenti dalla visibilità.

### 35.4 — Predictive Chunk Loading

Analizza:

- Posizione del giocatore.
- Direzione del movimento.
- Velocità.
- Direzione della camera.
- Distanza dai chunk circostanti.
- Budget RAM e VRAM.
- Prestazioni del dispositivo di archiviazione.

Precarica i chunk verso cui il giocatore si sta dirigendo.

Aumenta la distanza di precaricamento quando il giocatore si muove velocemente, ad esempio durante la guida di un veicolo.

Non utilizzare esclusivamente la direzione della camera per determinare quali chunk mantenere in memoria.

### 35.5 — Multi-Radius Streaming

Implementa diversi raggi indipendenti:

- Rendering Radius.
- Physics Radius.
- Simulation Radius.
- Memory Radius.
- Prefetch Radius.

Esempio di configurazione iniziale:

- Rendering Radius: 200 metri.
- Physics Radius: 100 metri.
- Simulation Radius: 200 metri.
- Memory Radius: 300 metri.
- Prefetch Radius: 400 metri.

Questi valori devono essere configurabili e adattabili all'hardware.

Scarica i chunk soltanto quando non sono più necessari e hanno superato le soglie di mantenimento.

Utilizza isteresi per evitare caricamenti e scaricamenti continui vicino ai confini dei chunk.

### 35.6 — Seamless World Streaming

Il caricamento dei chunk deve avvenire in background senza bloccare inutilmente il thread principale.

Implementa:

- Asynchronous Asset Loading.
- Job System.
- GPU Upload Queue.
- Resource Reference Counting.
- Streaming Budget.
- Priorità di caricamento.
- LOD Streaming.
- Texture Mipmap Streaming.
- Limiti di memoria.
- Gestione sicura della rimozione delle risorse GPU.

Riduci stuttering, pop-in e schermate di caricamento.

Non eliminare risorse ancora utilizzate da altri chunk.

### 35.7 — Persistent World State

Quando un chunk viene scaricato, conserva le modifiche apportate dal giocatore.

Supporta la persistenza di:

- Posizione degli oggetti.
- Oggetti raccolti.
- Porte aperte o chiuse.
- Modifiche ambientali.
- Variabili degli script.
- Stato degli NPC quando necessario.

Quando il chunk viene ricaricato, ripristina lo stato precedente.

### 35.8 — Dov World Editor

Integra nell'editor una finestra dedicata alla gestione degli open world.

Permetti di:

- Visualizzare la griglia dei chunk.
- Modificare le dimensioni dei chunk.
- Caricare manualmente una regione.
- Bloccare determinati chunk in memoria.
- Visualizzare i chunk attivi.
- Visualizzare le zone precaricate.
- Modificare le distanze di streaming.
- Configurare il comportamento degli NPC lontani.
- Analizzare RAM e VRAM per chunk.
- Visualizzare gli oggetti esclusi dal rendering.

Utilizza colori differenti nella Scene View per identificare gli stati dei chunk.

### 35.9 — Integrazione con Dov Adaptive Rendering

Integra DSWS con Dov Pre-Benchmark, Dov Memory Manager e Dov Adaptive Rendering.

Il motore deve poter modificare automaticamente:

- Distanza di rendering.
- Distanza di precaricamento.
- Quantità di chunk residenti.
- Qualità dei LOD.
- Budget di caricamento per frame.
- Risoluzione delle texture.
- Qualità delle ombre lontane.

Mantieni invariata la logica fondamentale del videogioco.

### 35.10 — Test obbligatori

Crea un progetto dimostrativo open world con più chunk contenenti edifici, vegetazione e oggetti interattivi.

Verifica:

- Rotazione rapida della camera.
- Attraversamento dei confini dei chunk.
- Movimento ad alta velocità.
- Teletrasporto tra regioni.
- Persistenza degli oggetti.
- Rilascio della memoria.
- Riduzione delle draw call.
- Stabilità del frame time.
- Compatibilità Vulkan e OpenGL.

Confronta le prestazioni con il sistema attivato e disattivato, utilizzando misurazioni reali.

Non dichiarare miglioramenti prestazionali non verificati.


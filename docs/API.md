# API del nucleo

## Moduli

| Target CMake | Responsabilità |
| --- | --- |
| DovCore | UUID, logging, trasformazioni, camera, lettura e scrittura con file temporaneo |
| DovScene | Registro ordinato delle entità, componenti, gerarchia e formato JSON delle scene |
| DovScript | Analisi del codice, compilazione, runtime degli script e collegamento ai componenti |
| DovAssets | Importazione tramite Assimp e stb_image, cache, materiali e metadati |
| DovRenderer | Geometria, culling, picking, ombre e implementazioni DovRHI |
| DovHub | Operazioni sui progetti, creazione delle cartelle e template |
| DovViewport, DovUI, DovWorkspace, DovEditor | Finestra DovHub, interazione 3D e strumenti Qt 6 |
| DovRuntime | Lettura della scena, input, finestra SDL3 e presentazione del fotogramma |

I moduli dell’editor sono esclusi da DovRuntime. Le intestazioni pubbliche si trovano sotto include/DovEngine. L’interfaccia attuale è un’API C++ interna al progetto. Il futuro SDK di estensione binario non è incluso.

## Una scena minima

Questo esempio usa il target DovScene. Il sistema di coordinate è destrorso, Y punta verso l’alto e la camera guarda verso −Z. Gli angoli esposti sono in gradi.

```cpp
#include <DovEngine/Scene.hpp>

int main() {
    Dov::Scene scene;
    const auto camera = scene.create("Camera", "Camera");
    scene.at(camera).transform.position = {0, 0, 5};
    const auto cube = scene.create("Pannello", "Cube");
    scene.meshes.at(cube).albedo = {0.1f, 0.7f, 0.8f};
    scene.meshes.at(cube).roughness = 0.45f;
    scene.spins[cube].degrees = {0, 90, 0};
    scene.tick(1.0f / 60.0f);
    Dov::write("Prova.dovscene", scene.serialize());
}
```

Conserva gli ID restituiti da create. Le aggiunte o eliminazioni possono invalidare i riferimenti agli elementi del vettore objects. Usa at per ottenere nuovamente l’oggetto. reparent controlla i cicli e mantiene la trasformazione locale. world calcola la matrice composta degli antenati. erase elimina il sottoalbero e duplicate ne genera uno con nuovi ID.

## Dal progetto ai pixel

1. Apri un progetto con `Dov::Project::open(path)`, chiama `Dov::Assets::use(project.root() / "Assets")` e poi `project.load()`.
2. Inizializza il video SDL3. Crea una sola istanza di `Dov::renderer(project.api)` per il thread grafico. Vulkan è il backend supportato e predefinito. Auto è un alias storico di Vulkan senza fallback; OpenGL è disponibile solo come scelta esplicita deprecata.
3. Controlla che `scene.camera()` abbia un valore. Passa a `Dov::compose` la scena, la camera, la matrice world della camera e il rapporto larghezza/altezza. L’ultimo parametro facoltativo abilita la griglia dell’editor.
4. Chiama `render(frame, width, height)` sul backend. Il riferimento restituito punta a un’immagine RGBA8 interna, con origine in alto a sinistra. Copia i pixel se ti servono oltre il render successivo. Distruggi il backend prima di SDL_Quit.

Per eseguire un test di selezione passa a `Dov::pick` la scena, la matrice vista-proiezione e le coordinate normalizzate del mouse con origine al centro e Y positiva in alto. Il risultato è l’ID della superficie più vicina o un valore assente.

## Formati

I file .dovproject salvano nome visualizzato, API, profilo e percorso della scena. I file .dovscene contengono l’elenco ordinato degli oggetti e i relativi componenti. I file .dovmat contengono albedo, riferimento alla texture, rugosità e metallicità. I file .meta associano UUID e tipo agli asset importati. Il formato corrente usa JSON con versione 1 per progetti, scene e materiali. Non modificare la versione per forzare l’apertura di dati incompatibili.

## Shader

La compilazione invoca glslc per entrambi gli shader in shaders. Il passo cmake/Embed.cmake genera Shaders.hpp nella directory di build con il GLSL per OpenGL e le parole SPIR-V per Vulkan. Il vertice contiene posizione, albedo, UV, intervallo texture, normale e parametri del materiale. La matrice della camera usa una push constant in Vulkan e una uniform in OpenGL. Il buffer di sola lettura nello shader contiene i parametri della luce e della camera, i pixel delle texture visibili e, quando abilitata, la mappa d’ombra. Il passaggio Vulkan converte Y e la profondità nel sistema di coordinate del backend.


## Simulazione DovScript

Collega il target DovScript al programma e includi `<DovEngine/Script.hpp>`. Per un oggetto già creato, usa il suo ID e una directory di script contenente Move.dovscript.

```cpp
scene.scripts[cube].push_back({"Move.dovscript", {{"speed", 6.0f}}});
scene.scripts[cube].push_back({"Look.dovscript"});
Dov::Script::World world;
world.start(scene, project.root() / "Assets/Scripts");
world.advance(scene, 1.0f / 60.0f, {"W", "D"}, glm::vec2(0, 0));
world.stop(scene);
```

Chiama advance una volta per fotogramma, passando i secondi trascorsi e i nomi maiuscoli dei tasti premuti. Include già la chiamata a scene.tick. La VM conserva il bytecode in memoria e crea valori indipendenti per ogni componente script. L’argomento facoltativo glm::vec2 contiene il delta del mouse per fotogramma. Il componente salvato contiene il nome del file, le impostazioni pubbliche modificate e lo stato di attivazione. I sorgenti restano esterni nella cartella Scripts.

La camera salva skybox, hour e clouds. Le vecchie scene senza il campo skybox ricevono il cielo nelle viste prospettiche. La vista ortografica senza tale campo usa lo sfondo uniforme. Quando il cielo è attivo, un triangolo a schermo intero interpola i raggi di vista nello shader e riempie i pixel di sfondo.

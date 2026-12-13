# Compilare e verificare DovEngine

> I risultati e gli eseguibili citati in questo documento sono della 0.2.0. La modifica sorgenti 0.2.1 non è ancora compilata. Leggi [Update-0.2.1](Update-0.2.1.md).

## Per eseguire il pacchetto già compilato

Usa Windows x64, un driver grafico che esponga Vulkan (OpenGL 4.5 solo per i progetti legacy) e una cartella scrivibile. Estrai l’archivio per intero. Le DLL Qt, SDL3, Assimp, le librerie di supporto e il plugin Qt per Windows sono inclusi nella distribuzione portatile. Gli shader sono incorporati negli eseguibili. L’avvio di DovEditor non richiede Visual Studio, vcpkg, il Vulkan SDK o una connessione Internet.

L’archivio contiene una build di sviluppo non firmata. Se la finestra non compare, controlla che la cartella platforms contenga qwindows.dll e che nessuna DLL sia stata spostata. Per isolare un errore grafico, prova i due backend da PowerShell.

```powershell
.\DovRuntime.exe --vk --frames 10
.\DovRuntime.exe --gl --frames 10
.\DovEditor.exe ".\examples\CoreDemo\CoreDemo.dovproject" --gl
```

I primi due comandi terminano dopo dieci fotogrammi. Il terzo apre una finestra interattiva. Se manca Vulkan, l’opzione Auto segnala l'errore senza ripiegare su OpenGL. Il comando --gl è deprecato e rimane disponibile per compatibilità.

## Sorgenti e Visual Studio

Il preset è predisposto per Visual Studio 2022 con gli strumenti Desktop C++, CMake 3.24 o successivo, vcpkg con bootstrap già eseguito e Vulkan SDK con glslc. Questo percorso MSVC è da verificare su Windows. Gli eseguibili distribuiti sono stati invece prodotti in cross-compilazione con MinGW-w64.

Imposta VCPKG_ROOT e VULKAN_SDK sulle cartelle locali di installazione, poi apri PowerShell nella cartella che contiene CMakeLists.txt.

```powershell
Test-Path "$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake"
Test-Path "$env:VULKAN_SDK\Bin\glslc.exe"
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel 4
ctest --preset windows-x64
.\out\windows-x64\bin\Release\DovEditor.exe
```

I primi due controlli devono stampare True. Il manifesto vcpkg include SDL3, glm, nlohmann-json, Assimp e Qt Base con Widgets. La prima configurazione potrebbe richiedere il download e la compilazione di Qt. Il manifesto non blocca un commit di vcpkg. Per ripetere una compilazione conserva anche il checkout vcpkg, la toolchain e la cache delle dipendenze impiegati.

Se hai già una distribuzione Qt 6 per lo stesso compilatore e le altre dipendenze configurate, puoi passare un prefisso CMake senza il preset vcpkg. Se glslc non è nel PATH, specifica `-DGLSLC=percorso`. Per librerie Assimp con nomi diversi puoi fornire `ASSIMP_INCLUDE_DIR` e `ASSIMP_LIBRARY`. Se il plugin Qt non viene copiato automaticamente, esegui il programma windeployqt della stessa installazione Qt sul file DovEditor.exe. Controlla che la DLL Assimp e le sue dipendenze siano nella cartella bin o nel PATH.

## Verifica su una macchina di sviluppo Linux

Questo percorso serve a compilare ed eseguire i test del motore. Non genera una distribuzione di gioco Linux. Servono un compilatore C++20, CMake, Ninja, SDL3, Qt Widgets 6.4 o superiore, GLM, Assimp, nlohmann-json, intestazioni Vulkan, glslc, un loader Vulkan e un driver grafico Vulkan (OpenGL solo per test legacy). Il codice di volk e stb_image è incluso. Le librerie esterne devono esporre i propri file di sviluppo, inclusi i file di configurazione CMake. È possibile indicare il prefisso tramite CMAKE_PREFIX_PATH.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/bin/DovEditor examples/BeaconIsland/BeaconIsland.dovproject
```

Per eseguire solo i test fuori schermo, con Mesa configurato e il layer Vulkan di validazione installato, usa questa variante.

```bash
QT_QPA_PLATFORM=offscreen SDL_VIDEO_DRIVER=offscreen DOV_VALIDATION=1 \
  ctest --test-dir build -V --output-on-failure
```

Il test Vulkan esplicito richiede un dispositivo Vulkan. Il test OpenGL legacy richiede un contesto 4.5 Core. Per escludere tutti i test legacy usa `ctest -LE legacy`. Per limitarsi alle prove indipendenti dalla grafica esegui `ctest --test-dir build -R "core_and_scene|project_lifecycle|import_and_material"`. Per escludere Qt configura con `-DDOV_EDITOR=OFF` e compila il target DovRuntime.

## Cosa è stato misurato

I risultati originali sono in [Test.txt](Test.txt). I test del renderer confrontano i pixel di forme note e controllano UV e picking di una mesh OBJ. Misurano quanti pixel cambiano attivando ombre, metallo e cielo. Non misurano il guadagno di prestazioni. Il test dell'editor usa un progetto temporaneo per verificare il salvataggio senza modificare gli esempi. Le prove Linux sono state eseguite con SDL3 e Qt fuori schermo su Mesa llvmpipe e lavapipe. Nessun test Windows nativo è stato eseguito. Il rapporto [Windows-PE.txt](Windows-PE.txt) elenca le importazioni risolte staticamente per i moduli inclusi.

Per il controllo manuale su Windows, crea un progetto Sky Pilot. Prova il movimento, alterna i tre cieli con Spazio e arresta Play. Seleziona Glider, modifica speed e verifica la nuova velocità al Play successivo. Prova anche un progetto Beacon Island. Muovi un oggetto, salva, chiudi e riapri. Verifica che la posizione sia rimasta invariata. Avvia Play, cambia di nuovo la posizione e premi Stop. Verifica il ripristino del valore salvato e il funzionamento del trascinamento degli assi. Ripeti con OpenGL forzato se disponibile.

Il controllo statico si può ripetere da una macchina di sviluppo con Python 3 e il pacchetto pefile 2024.8.26. Esegui `python tests/verify_pe.py PERCORSO_CARTELLA_WINDOWS` sui file estratti. Controlla l’architettura x64 e le importazioni per nome delle DLL incluse. I componenti del sistema operativo, il caricamento dinamico dei driver e il comportamento durante l’esecuzione richiedono comunque una prova sul computer di destinazione.

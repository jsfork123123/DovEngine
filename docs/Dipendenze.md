# Dipendenze della build 0.2.0

| Componente | Versione di riferimento | Utilizzo |
| --- | --- | --- |
| CMake e Ninja | 4.5.1 e 1.13.2 | Configurazione e build di verifica |
| GCC e MinGW-w64 | GCC 14.2, target x86_64-w64-mingw32 POSIX | Build Linux e cross-compilazione Windows |
| Qt Base | 6.8.2 | Widgets, Core, GUI e plugin Windows, collegamento dinamico |
| SDL3 | 3.2.10 | Input, finestre e contesto OpenGL |
| Vulkan Headers e volk | Header 1.4.309, volk header 304 | Caricamento dinamico di Vulkan |
| glslc | shaderc 2025.2 | GLSL in SPIR-V durante la build |
| GLM e nlohmann-json | 0.9.9.8 e 3.11.3 | Matrici, quaternioni e JSON |
| Assimp | 5.4.3 in Linux, 6.0.6 nella distribuzione Windows | Importazione delle mesh tramite API C |
| stb_image | Copia sorgente in third_party | Immagini RGBA |
| MSYS2 | Assimp, minizip, zlib, bzip2 | DLL per il caricamento dei modelli su Windows |

Il pacchetto portatile include le DLL necessarie al motore e il plugin qwindows. Il driver grafico e le librerie di sistema provengono dal computer di destinazione. Gli SDK completi e i compilatori sono separati dai sorgenti. Non occorre alcun SDK proprietario per compilare il nucleo con una toolchain compatibile.

## Avvisi

La cartella third_party/notices raccoglie i testi delle licenze e le informazioni dei pacchetti impiegati. Il codice di volk conserva il proprio avviso MIT e stb_image conserva i termini in fondo al file. SDL è distribuito con licenza zlib. GLM e nlohmann-json includono gli avvisi MIT. Assimp usa BSD-3-Clause. Per il runtime GCC sono allegati GPL e GCC Runtime Library Exception. Il pacchetto include anche gli avvisi di MinGW-w64 e dei codec di compressione impiegati dalle DLL.

La distribuzione usa Qt Base con librerie dinamiche sostituibili, sotto GNU LGPL versione 3. Sono inclusi i testi LGPL-3 e GPL-3 e gli avvisi di Qt. Le DLL di Qt e il plugin sono distribuiti senza modifiche. È consentito sostituirli con versioni compatibili e analizzare il programma per il debug delle modifiche apportate alle librerie. Il sorgente upstream corrispondente è reperibile presso [Qt Base 6.8.2](https://download.qt.io/archive/qt/6.8/6.8.2/submodules/qtbase-everywhere-src-6.8.2.tar.xz). I sorgenti applicativi di DovEngine sono nell’archivio separato della medesima versione.

La raccolta degli avvisi è una verifica tecnica delle dipendenze raccolte. Resta da completare la revisione per una distribuzione pubblica o commerciale. Non è stata scelta una licenza di pubblicazione per il codice originale di DovEngine.

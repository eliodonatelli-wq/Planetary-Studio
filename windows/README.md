# Planetary Studio • Windows x64 19.6.1 RC1

**Candidata di prova non firmata / Unsigned pre-release.** Windows 10/11 x64. Keep the entire folder together, including runtime and plugin. Mantieni insieme tutte le cartelle estratte.

## Guida rapida

1. Estrai lo ZIP e avvia PlanetaryStudio.exe. Lavora su copie. Importa una foto oppure un SER o AVI. Per i filmati scegli il soggetto, controlla il mosaico Bayer e verifica i fotogrammi validi. In Manual e Global confronta lo stack nativo con Drizzle 2× prima delle regolazioni.
2. Controlla RGB Align, dettagli e colore. Definisci ritaglio e rotazione prima di dipingere. In Final Touch prova Dodge o Burn a 1–2% per passata. Free usa il pennello libero, Luma mask limita il tratto alla gamma scelta, Balanced considera il contrasto locale. Controlla Mask e Before/After. Eraser ripristina localmente. Undo annulla un tratto. Mix a zero conserva i tratti. Salva il progetto e usa un nuovo nome per l’esportazione.
3. MCP è facoltativo. La compatibilità con ChatGPT Desktop per Windows e con i piani Free/Go resta da verificare. Chiudi il client. In MCP scegli Install e conferma, poi Plugin Status. Il runtime Python e la skill sono inclusi. Attiva MCP ON. Se il client riconosce il plugin, riaprilo e in una nuova chat seleziona @Planetary Studio MCP. Chiedi «Esegui ping e leggi lo stato senza aprire file». Risposta attesa PONG e stato.
4. Autorizza solo le cartelle necessarie con Allow Input Folder e Allow Export Folder. Revoke Both revoca entrambe. Una preview condivisa raggiunge il client. Per aggiornare o rimuovere chiudi il client, scegli Update o Remove, conferma e riavvia il client. Backup nel profilo utente sotto AppData/Local/PlanetaryStudio/Backups.

## English

Final Touch adds Orton Effect. Projects save it and presets leave it unchanged. Detail Bands adds CLAHE with Luma ↔ Chroma balance. Denoise Lab processes overlapping regions at native resolution without a separate megapixel cap. For planetary work aim for about 2000 × 2000 or smaller. Wiener requires at most 2048 per side. AI deconvolution needs valid disk geometry and at most 8 million pixels. Crop before processing. Large mosaics still require memory for full images and caches.

Extract the entire ZIP to a local folder and run PlanetaryStudio.exe. This test build is unsigned. Keep the gallery folder, Engine.dll, Jupiter.cube, Mars.txt and Saturn.txt beside the executable. Attribution is in SOURCES.md. Use copies of your files. Open old .pswin projects with File > Open Project and use Save Project As to create a shared .psproj. For restacking, copy the original video beside the project. Windows rebuilds the ranking from the source. Windows .ppwin presets stay local. To transfer a recipe, open the project on the target computer and choose Presets > Add Preset.
Still images and projects support 32 MP. The minimum still image size is 2 × 2. Windows supports SER analysis up to 32 MP, video and native stacking up to 8.4 MP, and Global Drizzle up to 2.5 MP input. Crop is applied after stacking and before finishing. Each curve accepts 16 points. Selections share the available memory and the 320 MB project budget. Each painted mask needs one byte per original pixel.

Windows 10 and 11 x64 are targets. Automated checks use Windows Server 2022. Confirm image quality, mouse controls, performance and codecs on your own PC. Requires .NET Framework 4.8 or 4.8.1 and Media Foundation, which may be missing on N editions. Processing uses the CPU and the C++ runtime is linked statically. No dedicated GPU is required.

## Italiano

Final Touch aggiunge Orton Effect. I progetti lo salvano e i preset lo lasciano invariato. Detail Bands aggiunge CLAHE con bilanciamento Luma ↔ Chroma. Denoise Lab elabora regioni sovrapposte alla risoluzione originale senza un limite proprio in megapixel. Per il planetario si consigliano circa 2000 × 2000 pixel o meno. Wiener richiede al massimo 2048 pixel per lato. La deconvoluzione AI richiede una geometria del disco valida e al massimo 8 milioni di pixel. Usa Crop prima di elaborare. I grandi mosaici richiedono comunque memoria per le immagini intere e le cache.

Estrai l’intero ZIP in una cartella locale e avvia PlanetaryStudio.exe. Questa versione di prova non è firmata. Mantieni la cartella gallery, Engine.dll, Jupiter.cube, Mars.txt e Saturn.txt accanto all’eseguibile. Le attribuzioni sono in SOURCES.md. Usa copie dei dati. Apri i vecchi .pswin con File > Open Project e usa Save Project As per creare un .psproj condiviso. Per rifare lo stack, copia il video originale accanto al progetto. Windows ricostruisce la classifica dalla sorgente. I preset Windows .ppwin restano locali. Per trasferire una ricetta, apri il progetto sul computer di destinazione e scegli Presets > Add Preset.
Immagini e progetti supportano 32 MP. La dimensione minima delle immagini è 2 × 2. Windows supporta analisi SER fino a 32 MP, video e stack nativo fino a 8,4 MP e Drizzle Global fino a 2,5 MP in ingresso. Il crop si applica dopo lo stack e prima dell’elaborazione. Ogni curva accetta 16 punti. Le selezioni condividono la memoria disponibile e il limite di 320 MB per progetto. Ogni maschera dipinta richiede un byte per pixel originale.

Windows 10 e 11 x64 sono i sistemi di destinazione. I test automatici usano Windows Server 2022. Verifica sul tuo PC la resa, i gesti del mouse, le prestazioni e i codec. Servono .NET Framework 4.8 o 4.8.1 e Media Foundation, che può mancare nelle edizioni N. Il calcolo usa la CPU e il runtime C++ è incorporato. Non occorre una GPU dedicata.

## Optional MCP test and compatibility

Close the client and confirm MCP > Install. Check Plugin Status and switch MCP ON. If your desktop client supports the local plugin, reopen it and select @Planetary Studio MCP in a new chat. Ask for ping and status without opening files. Expect PONG. Grant only dedicated input and export folders. Revoke Both clears them. Shared previews go to the client. Close the client before Update or Remove, confirm and restart. Backups are under AppData/Local/PlanetaryStudio/Backups in your profile. Python and the skill are bundled. Actual ChatGPT Desktop on Windows and Free/Go access remain unverified.

## Parità con Mac 19.6.1 / Compatibility matrix

| Area | Windows x64 | Limiti / limits |
|---|---|---|
| SER, AVI, Global, Local, Auto Pick, Drizzle up to 2× | Native C++ and Windows decoding | Codec availability varies. Both classifiers can reject clean RGB frames with abrupt edges. Check valid counts. Use original mono data when applicable. |
| RGB Align, Wiener, AI, bands, CLAHE, denoise, LUT | Shared processing sources, Windows CPU backend | Numeric rounding may differ from Accelerate. |
| Color Families, Final Touch, rotation, Dodge/Burn | WPF controls and native rendering, bundled analysis runtime | Orient and crop before painting. Incompatible geometry can block edits. Use new project copies. |
| MCP | 72 tool schemas, Windows named pipe, bundled skill | Windows dialog and status responses differ. Mac-specific sample shortcuts unavailable. Preview limit 4 MP. Use authorized folders for automation. |
| User interface | WPF, x64, Windows Server 2022 automated tests | Review layout, brush feel, real video, codecs and cross-platform projects on a physical PC. |

Su entrambi i sistemi il filtro può scartare fotogrammi RGB integri con bordi troppo netti. Controlla il numero di validi. Verifica a vista i risultati e la compatibilità dei progetti su copie.

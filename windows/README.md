# Planetary Studio • Windows x64 preview

Estrarre tutto lo ZIP in una cartella locale e avviare PlanetaryStudio.exe. Destinazione Windows 10 x64 o Windows 11 x64. Richiede .NET Framework 4.8 o 4.8.1 e Media Foundation (verificare la presenza nelle edizioni N). Il runtime C++ è collegato staticamente. Elaborazione su CPU e rendering WPF software, senza requisiti di GPU dedicata. Test automatici su Windows Server 2022 x64. Restano da verificare sul PC reale entrambe le versioni desktop. Build di prova senza firma. Conservare insieme tutti i file dello ZIP.

1. Scegliere la percentuale dei migliori frame prima di Open + stack. Aprire un SER con disco completo, una foto o un video supportato dai codec Windows. I video sono convertiti temporaneamente in SER BGR8 e richiedono spazio libero pari a larghezza × altezza × 3 × fotogrammi.
2. Cambiare Fine, Medium, Coarse, AI o Wiener, denoise e colore. Premere Apply. AI e Wiener sono alternativi. Le elaborazioni neurali su CPU possono essere lente.
3. Undo annulla l’ultima applicazione e Reset torna allo stack. I preset usano Strength e Color Only al caricamento. Salvare dopo Apply.
4. Save project incorpora stack e impostazioni. Conservare i file LUT personalizzati nello stesso percorso locale. I formati .pswin e .ppwin sono specifici della prova Windows. Export in formato TIFF salva RGB a 16 bit per canale alla risoluzione dello stack o del ritaglio.

Limiti della prova: massimo 8 MP, Wiener fino a 2048 per lato, denoise fino a 2,4 MP. Drizzle con allineamento globale. La galleria deriva dal plist della build 9. Nessuna importazione diretta dei documenti Mac. Provare con copie dei dati. Il collaudo visivo su PC resta da fare.

## Implementazione

WPF sostituisce AppKit e Objective-C++. WIC tramite WPF sostituisce ImageIO, Media Foundation sostituisce AVFoundation. Il bridge C++ usa il reader SER, Quality, Stack e FinishPipeline originali della build 9. La cartella compat implementa le operazioni SGEMM e FFT di Accelerate richieste dal motore. Nessun nuovo framework di terzi. Per compilare dalla radice con Visual Studio 2022 C++ x64 eseguire windows/build.ps1 in PowerShell.

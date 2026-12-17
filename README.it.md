# OpenCorrect

**Mac con chip Apple** · [Anteprima nativa per macOS 27 e istruzioni di prova](macos/README.md). L’installer qui sotto è per Windows.

**Correttore automatico italiano per Windows con completamento delle parole e scrittura predittiva offline.**

OpenCorrect è un fork indipendente di [TapCorrect](https://github.com/tapcorrect/TapCorrect), creato da Arthur Engelmann. [Gabriele Pettenò](https://github.com/gabrielepetteno) cura il fork e il supporto alla lingua italiana.

[English](README.md) · [Confronto con altri progetti](docs/COMPARISON.md) · [Segnala un problema](https://github.com/gabrielepetteno/OpenCorrect/issues/new)

**[Scarica gratis OpenCorrect 2.0 Preview per Windows x64](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview)**

L’installer sperimentale è privo di firma digitale, richiede i permessi di amministratore e accetta solo nuove installazioni. Verifica il download con `SHA256SUMS.txt`. Avvia OpenCorrect dal menu Start. Dall’icona accanto all’orologio apri le impostazioni, scegli **Italiano** e attiva la barra e **Completa con Spazio**. Riapri l’editor.

| Tema chiaro | Tema notte |
| :---: | :---: |
| ![Barra bianca di OpenCorrect](docs/images/Barra-Bianca.png) | ![Barra scura di OpenCorrect](docs/images/Barra-Notte.png) |

## Come si scrive

| Azione | Risultato previsto |
| --- | --- |
| Digita `perche` e premi Spazio | Corregge l’accento in `perché`. |
| Digita `voglio anch` e premi Spazio con il suggerimento evidenziato | Completa `voglio anche`. |
| Digita `buona ` | Puoi scegliere con un clic tra `serata`, `giornata` e `fortuna`. |
| Premi Esc subito dopo una correzione | Ripristina la parola originale. |
| Premi Backspace dopo il completamento | Cancella lo spazio e conserva la parola. |
| Digita un punto o una virgola dopo il completamento | Il segno sostituisce lo spazio finale. |

Il motore usa un elenco di 120.000 voci e un secondo dizionario per proteggere le forme valide, comprese parole come `immobilizzo` e `riscrivilo`. Considera la parola precedente e le parole del dizionario usate almeno tre volte nella sessione. La versione 2.0 in anteprima può usare le ultime due parole per suggerire quella successiva. Il modello statistico italiano è incluso e funziona offline. Senza il modello resta disponibile una lista di espressioni comuni. [Procedura e risultati](docs/ITALIAN-PROTOTYPE.md#opencorrect-20-preview).

## Memoria personale

Apri **Generale → Memoria personale** dall’icona accanto all’orologio. La funzione è facoltativa e parte disattivata nelle nuove installazioni.

- Annulla due volte con **Esc** la stessa sostituzione. Da quel momento resta un suggerimento da scegliere a mano.
- Se scegli due volte la stessa parola dopo una parola specifica, può salire al primo posto fra le tre proposte disponibili.
- Dopo tre usi dello stesso segno dopo una parola riconosciuta, la barra può proportelo a destra. Lo inserisci con un clic.

Fino a 256 preferenze restano sul PC dopo il riavvio sotto forma di identificativi e contatori. La memoria non archivia le frasi. Gli identificativi non sono cifrati. Disattivare la funzione conserva le preferenze. **Azzera memoria personale** le cancella, lasciando intatto il dizionario delle parole apprese.

## Prova locale su Windows x64

Versione sperimentale per sviluppatori. Servono PowerShell 7, Visual Studio 2022 con sviluppo desktop C++, CMake e Ninja, e .NET SDK 10. Apri PowerShell come utente normale.

```powershell
git clone https://github.com/gabrielepetteno/OpenCorrect.git
cd OpenCorrect
pwsh -NoProfile -File scripts/build.ps1 -Config Release
dotnet build src/panel/OpenCorrect.csproj -c Release -o build/panel
.\build\panel\OpenCorrect.Settings.exe --white-preview
```

Dopo la compilazione puoi riaprire l’anteprima con [scripts/preview.cmd](scripts/preview.cmd). Scrivi nel campo **Prova di scrittura**. Questa modalità lascia invariate le impostazioni del PC. [Dettagli sul pannello](src/panel/README.md).

## Cosa cambia rispetto a TapCorrect

Il progetto originale fornisce il motore, la barra, il servizio di testo Windows e il supporto a inglese, tedesco e spagnolo. OpenCorrect aggiunge l’italiano, nuove regole di completamento, suggerimenti dopo lo spazio, temi e un pannello WPF sperimentale.

La previsione funziona sul PC senza account o servizi AI esterni. I contatori di frequenza della sessione restano in memoria. La funzione separata per le parole apprese può salvarle sul disco.

**Limiti attuali.** Per provare l’italiano scegli Italiano e disattiva il rilevamento automatico della lingua. Il passaggio automatico dall’inglese è migliorato nei test sul motore, ma richiede ancora prove nelle applicazioni Windows. La compatibilità cambia tra applicazioni. Non è disponibile un installer stabile. Evita la registrazione manuale della DLL e gli installer del progetto originale. [Test e limiti noti](docs/ITALIAN-PROTOTYPE.md).

Per contribuire, [apri una segnalazione](https://github.com/gabrielepetteno/OpenCorrect/issues/new) con una frase inventata, l’app usata, i tasti premuti e il risultato atteso. Evita dati personali.

Codice [GPL-3.0](LICENSE). [Fonti e licenze dei dizionari](THIRD_PARTY_NOTICES.md).

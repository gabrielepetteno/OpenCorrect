# OpenCorrect

**Correttore automatico italiano per Windows con completamento delle parole e scrittura predittiva offline.**

OpenCorrect è un fork indipendente di [TapCorrect](https://github.com/tapcorrect/TapCorrect), creato da Arthur Engelmann. [Gabriele Pettenò](https://github.com/gabrielepetteno) cura il fork e il supporto alla lingua italiana.

[English](README.md) · [Confronto con altri progetti](docs/COMPARISON.md) · [Segnala un problema](https://github.com/gabrielepetteno/OpenCorrect/issues/new)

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

Il motore usa un elenco di 120.000 voci e un secondo dizionario per proteggere le forme valide, comprese parole come `immobilizzo` e `riscrivilo`. Considera la parola precedente e le parole del dizionario usate almeno tre volte nella sessione. Le proposte successive coprono un insieme limitato di espressioni italiane.

## Prova locale su Windows x64

Versione sperimentale per sviluppatori. Servono PowerShell 7, Visual Studio 2022 con sviluppo desktop C++, CMake e Ninja, e .NET SDK 10. Apri PowerShell come utente normale.

```powershell
git clone https://github.com/gabrielepetteno/OpenCorrect.git
cd OpenCorrect
pwsh -NoProfile -File scripts/build.ps1 -Config Release
dotnet build src/panel/OpenCorrect.csproj -c Release -o build/panel
.\build\panel\OpenCorrect.Settings.exe --white-preview
```

Scrivi nel campo **Prova di scrittura**. Questa modalità lascia invariate le impostazioni del PC. [Dettagli sul pannello](src/panel/README.md).

## Cosa cambia rispetto a TapCorrect

Il progetto originale fornisce il motore, la barra, il servizio di testo Windows e il supporto a inglese, tedesco e spagnolo. OpenCorrect aggiunge l’italiano, nuove regole di completamento, suggerimenti dopo lo spazio, temi e un pannello WPF sperimentale.

La previsione funziona sul PC senza account o servizi AI esterni. I contatori di frequenza della sessione restano in memoria. La funzione separata per le parole apprese può salvarle sul disco.

**Limiti attuali.** Per provare l’italiano scegli Italiano e disattiva il rilevamento automatico della lingua. Il passaggio dall’inglese può causare sostituzioni errate. La compatibilità cambia tra applicazioni. Non è disponibile un installer stabile. Evita la registrazione manuale della DLL e gli installer del progetto originale. [Test e limiti noti](docs/ITALIAN-PROTOTYPE.md).

Per contribuire, [apri una segnalazione](https://github.com/gabrielepetteno/OpenCorrect/issues/new) con una frase inventata, l’app usata, i tasti premuti e il risultato atteso. Evita dati personali.

Codice [GPL-3.0](LICENSE). [Fonti e licenze dei dizionari](THIRD_PARTY_NOTICES.md).

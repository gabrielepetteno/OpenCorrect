# OpenCorrect

**2.0.0-preview.4** · [Guida a correzioni, regole personali e revisione offline](docs/PREVIEW4.it.md).

**Correttore italiano gratuito e open source per Windows e macOS.** Corregge gli errori, completa le parole e suggerisce come continuare la frase. Funziona offline.

[Prova OpenCorrect e scarica la Preview](https://gabrielepetteno.github.io/OpenCorrect/) · [English](README.md) · [Installazione](docs/INSTALL.it.md) · [Note di rilascio](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.4) · [Segnala un problema](https://github.com/gabrielepetteno/OpenCorrect/issues/new)

Scrivi `voglio anch` e premi **Spazio** quando **anche** è evidenziato. Dopo `Buona ` puoi scegliere **giornata**, **serata** o **fortuna**. Il motore lavora sul dispositivo senza account, chiavi API o servizi cloud.

## Scarica OpenCorrect 2.0

| Sistema | Download | Prima di installare |
| --- | --- | --- |
| Windows 10 o 11 x64 | [Windows Preview 4 (.exe)](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.4/OpenCorrect-2.0.0-preview.4-Windows-x64-Setup.exe) | Senza firma digitale. Richiede i permessi di amministratore. Puoi aggiornare direttamente dalla Preview 3. [Guida Windows](docs/INSTALL.it.md#windows) |
| macOS 27 con chip Apple | [Mac Preview 4 (.zip)](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.4/OpenCorrect-2.0.0-preview.4-macOS-arm64.zip) | Firma ad hoc, senza Developer ID né notarizzazione Apple. [Guida Mac](docs/INSTALL.it.md#macos) |

[SHA-256 Windows e Mac](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.4/SHA256SUMS.txt) · [Verifica il download](docs/INSTALL.it.md#verifica)

Entrambi i pacchetti sono sperimentali. La compatibilità varia da un editor all’altro. Su Mac la prova interattiva nelle applicazioni resta da completare.

| Windows · Tema chiaro | Windows · Tema notte |
| :---: | :---: |
| ![Barra chiara](docs/images/Barra-Bianca.png) | ![Barra scura](docs/images/Barra-Notte.png) |

## Come si scrive

| Azione | Risultato previsto |
| --- | --- |
| Digita `1 perche` e premi Spazio | Corregge l’accento in `1 perché`. |
| Scrivi `Oggi è una splendida giorn` | Propone **giornata**. Spazio accetta il suggerimento centrale attivo. |
| Premi Esc subito dopo una correzione automatica | Ripristina la parola originale. |
| Premi Backspace dopo un completamento | Cancella lo spazio e conserva la parola scelta. |
| Digita un punto dopo il completamento con Spazio | Il punto prende il posto dello spazio finale. |
| Seleziona una parola successiva | Un clic la inserisce. Spazio da solo lascia invariate le proposte. |

Il motore condiviso usa un elenco di 120.000 voci italiane, un dizionario di forme valide e un modello locale che considera fino a due parole precedenti. [Come funziona e risultati dei test](docs/ITALIAN-PROTOTYPE.md).

## Cosa cambia tra Windows e Mac

| | Windows | macOS |
| --- | --- | --- |
| Integrazione | Servizio di testo Windows e icona accanto all’orologio | Sorgente di input selezionabile |
| Impostazioni | Icona di OpenCorrect → Generale | Menu di input → Impostazioni OpenCorrect… |
| Aspetto | Temi, evidenziazione, dimensione del testo e opacità | Barra nativa AppKit con aspetto di sistema |
| Lingue | Italiano, inglese, tedesco e spagnolo | Italiano |
| [Spazio e clic](docs/INSTALL.it.md#spazio-e-clic-su-windows) | Tab resta disponibile per navigare tra i campi | Barra nativa con selezione tramite clic |
| Attivazione | Avvio automatico facoltativo all’accesso | Selezione dal menu di input |

## Memoria personale

È facoltativa e parte disattivata nelle nuove installazioni. Puoi attivarla dalle impostazioni di OpenCorrect.

- Se annulli due volte la stessa sostituzione con **Esc**, rimane disponibile come suggerimento da selezionare a mano.
- Due scelte ripetute dopo la stessa parola possono portare al primo posto una delle tre proposte.
- Dopo tre usi dello stesso segno dopo una parola riconosciuta, la barra può proportelo a destra. Lo inserisci con un clic.

Fino a 256 preferenze restano sul singolo dispositivo come identificativi e contatori. Gli identificativi non sono cifrati. La memoria non archivia le frasi e non si sincronizza tra Windows e Mac. [Come disattivarla o azzerarla](docs/INSTALL.it.md#memoria).

**Apprendimento su Windows.** Con **Impara parole e sequenze** puoi far comparire nella barra una parola che digiti spesso anche quando manca tra le tre proposte iniziali. Contano le ultime due parole e le abitudini recenti. Il profilo aggiuntivo è facoltativo, locale e cifrato da Windows. [Attivazione e prova](docs/INSTALL.it.md#memoria).

**Interfaccia italiana per Windows.** Il menu accanto all’orologio, gli avvisi e le impostazioni seguono la lingua di Windows. La spunta tricolore diventa grigia quando la correzione è disattivata. [Guida al menu](docs/INSTALL.it.md#interfaccia-italiana-su-windows).

## Compilazione e progetto

Per compilare i sorgenti della release esegui `git clone --branch v2.0.0-preview.4 https://github.com/gabrielepetteno/OpenCorrect.git` e apri la cartella OpenCorrect. Su Windows segui [i passaggi per l’editor di prova](README.md#try-the-preview). Per ricreare lo ZIP Mac passa al [commit con la correzione degli accenti](https://github.com/gabrielepetteno/OpenCorrect/tree/d8cf53385a5cd6f00d423159133926ee2f625bb2) con `git switch --detach d8cf53385a5cd6f00d423159133926ee2f625bb2`, poi esegui `bash macos/build.sh` con Xcode 27 e gli strumenti da riga di comando. [Guida tecnica Mac](macos/README.md).

[Gabriele Pettenò](https://github.com/gabrielepetteno) cura OpenCorrect, fork indipendente di [TapCorrect](https://github.com/tapcorrect/TapCorrect) di Arthur Engelmann. Il progetto originale fornisce il motore, il servizio Windows, la barra e il supporto a inglese, tedesco e spagnolo. OpenCorrect aggiunge la scrittura predittiva italiana, le preferenze personali e la sorgente di input per Mac.

[Confronto per Windows](docs/COMPARISON.md) · [Contributi](CONTRIBUTING.md) · [Sicurezza](SECURITY.md) · [Codice GPL-3.0](LICENSE) · [Fonti e licenze dei dati](THIRD_PARTY_NOTICES.md)

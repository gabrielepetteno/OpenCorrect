# OpenCorrect 2.0.0-preview.4

Questa build sperimentale lavora offline. Windows usa il servizio di testo e l’icona nell’area di notifica. Su macOS seleziona OpenCorrect come sorgente di input e apri le impostazioni. La disponibilità dipende dall’editor.

## Mentre scrivi

Il dizionario include 410 sostituzioni esplicite. Prova `sono daccordo`, `un caffe`, `qual'è` e `un pò`. Spazio accetta il suggerimento centrale evidenziato. Esc immediato ripristina il testo originale. Tab resta all’applicazione.

Per le frasi ambigue fai clic al centro. Ad esempio, dopo `Io o fatto` la proposta è `Io ho fatto`. Dopo `Ho visto il il` puoi eliminare la ripetizione. `piano piano` resta com’è. Per `Ciao,come` la proposta inserisce uno spazio. Le regole esaminano la parte finale del testo disponibile prima del cursore. Una regola può intervenire solo finché il cursore si trova alla fine della sequenza. Non correggono retroattivamente l’intero documento.

## Personalizzazione

Su Windows apri **Scrittura italiana…** dal menu dell’icona. Su Mac scegli **Regole e statistiche…**. Inserisci una direttiva per riga e salva. Esempio utilizzabile su entrambi i sistemi.

```text
buon giorno => buongiorno
-ripetizione
-parola piu
@outlook.exe=professionale
@com.apple.mail=professionale
@editor.exe=off
```

Le regole personali sono letterali e richiedono un clic. Fra due regole personali che coincidono prevale quella più lunga. Sono ammesse 64 righe non vuote, 4.096 unità UTF-16 in totale e 40 per lato, con lettere latine, spazi semplici e apostrofi interni. Evita dati sensibili. Per rimuovere le impostazioni elimina le righe e salva.

- `-parola piu` protegge la parola digitata. `-un amica` disabilita quella sequenza. Con il segno meno puoi disattivare anche un gruppo tra `qual`, `elisione`, `ho`, `hai`, `ha`, `hanno`, `pronome`, `esserci`, `essere`, `entrare`, `ripetizione` e `spazi`.
- Usa il nome dell’eseguibile Windows o l’identificativo del pacchetto Mac. Le modalità sono `generale`, `chat` (tollera ripetizioni e spazi), `professionale` e `documento` (propongono anche la virgola dopo un saluto), `tecnico` (salta le frasi predefinite) e `off`. Le esclusioni e le protezioni dei campi sensibili hanno sempre precedenza. Un browser è una sola applicazione.
- L’apprendimento personale è facoltativo. Due annullamenti della stessa sostituzione automatica la rendono facoltativa. Per una frase già facoltativa due annullamenti nascondono la proposta. Per ripartire azzera la memoria personale.
- I contatori di correzioni accettate e annullate sono locali e disattivati inizialmente. Puoi azzerarli separatamente dalla memoria. [Dettagli sui dati locali](../SECURITY.md).

## Revisione del testo

Apri **Revisione del testo…**, scrivi o incolla fino a 16.000 unità UTF-16 e scegli **Analizza**. Il rapporto mostra la lunghezza delle frasi, evidenzia periodi oltre 30 parole e inizi ripetuti, propone alternative più concise e valuta il registro attraverso espressioni riconoscibili. Sono indicazioni basate su regole. Abbreviazioni e a capo possono influire sul conteggio. Le modifiche restano a tua discrezione. **Svuota** o chiudi per cancellare la bozza.

## Installazione e verifica

Il setup locale Windows x64 è sperimentale, senza firma, e richiede i permessi di amministratore. Per passare dalla Preview 3 alla 4 esegui il nuovo setup senza disinstallare. Il programma verifica la cartella predefinita, la registrazione del servizio e la versione. In caso di cartella non riconosciuta o di una versione più recente si ferma.

Durante l’aggiornamento il setup conserva i file precedenti in `CorrettoreItaliano\previous-<data-ora>` e tenta di ripristinarli in caso di errore. Lascia inalterati le preferenze, l’avvio automatico e l’apprendimento del profilo Windows. Se l’icona era attiva, la riavvia. Salva il lavoro e riapri gli editor per caricare il servizio aggiornato. Se l’icona manca, avvia **OpenCorrect (sperimentale)** da Start.

Il pacchetto funziona offline. Vedi la [guida di installazione](INSTALL.it.md) per i prerequisiti. Per verificare l’eseguibile confronta `Get-FileHash` con il file SHA-256 nella stessa cartella. I link pubblici si riferiscono alle build già rilasciate.

Per riprodurre i test Windows esegui `pwsh -NoProfile -File scripts/build.ps1 -Config Release`, poi `python -B -m unittest discover -s tests` e `pwsh -NoProfile -File tests/check_fork_installer.ps1`. Per provare l’aggiornamento su una copia temporanea isolata esegui `pwsh -NoProfile -File tests/check_upgrade.ps1 -Bin build/bin -Compiler "percorso\ISCC.exe"` indicando i percorsi effettivi dei binari e del compilatore Inno Setup 6. Per il controllo delle finestre compilate imposta `OC_TRAY_BINARY` al percorso del nuovo PredictiveInputTray.exe. Su Apple silicon esegui `bash macos/build.sh`, che include i test del motore, della sessione e del client AppKit.

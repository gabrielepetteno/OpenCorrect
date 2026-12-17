# Installare OpenCorrect 2.0

[English](INSTALL.md) · [Mac Preview 2](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.2) · [Windows Preview 3](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.3) · [Funzionalità](../README.it.md)

Scegli **un solo pacchetto** in base al computer. L’installer Windows e lo ZIP per Mac includono già il modello italiano. Gli archivi “Source code” generati da GitHub servono a chi vuole compilare il codice.

## Verifica

Per Windows usa la Preview 3 e per Mac la Preview 2. Scarica anche `SHA256SUMS.txt` dalla stessa release. Apri la cartella dei download nel terminale ed esegui il comando per il tuo sistema.

PowerShell su Windows

```powershell
(Get-FileHash .\OpenCorrect-2.0.0-preview.3-Windows-x64-Setup.exe -Algorithm SHA256).Hash
Get-Content .\SHA256SUMS.txt
```

Terminale su Mac

```bash
shasum -a 256 OpenCorrect-2.0.0-preview.2-macOS-arm64.zip
cat SHA256SUMS.txt
```

Confronta tutti i 64 caratteri con la riga del tuo file. Maiuscole e minuscole sono equivalenti. Se i valori differiscono, fermati. Il checksum verifica la corrispondenza dei file con il manifesto. Non certifica l’identità dell’autore.

## Windows

**Preview 4 locale** — Per aggiornare dalla Preview 3 usa il [setup della Preview 4](PREVIEW4.it.md#installazione-e-verifica) senza disinstallare. Preferenze e apprendimento restano nel profilo Windows. Riapri gli editor dopo l’aggiornamento.

**Preview 3 pubblicata**

1. Usa Windows 10 o 11 x64. L’installer è privo di firma digitale e richiede i permessi di amministratore. Aprilo solo se ritieni affidabile la provenienza.
2. **Se hai già OpenCorrect**, l’installer si ferma quando trova la cartella di installazione `CorrettoreItaliano`. Se vuoi conservare l’installazione attuale, fermati qui. Per sostituirla salva il lavoro, chiudi gli editor, esci dall’icona accanto all’orologio e disinstalla la versione precedente da Impostazioni → App. Riavvia se richiesto. Se resta la cartella, fermati e segnalalo. Evita la sostituzione o registrazione manuale delle DLL.
3. Esegui l’installer. Avvia **OpenCorrect (sperimentale)** da Start. Apri le impostazioni dall’icona accanto all’orologio. In **Generale** attiva **Correzione automatica**, **Mostra la barra dei suggerimenti** e **Completa con Spazio**. Seleziona **Italiano**. Per la prima prova disattiva il rilevamento automatico della lingua. L’opzione **Avvia con Windows** avvia l’app all’accesso.
4. Riapri l’editor. Le applicazioni aperte durante l’installazione possono usare il servizio precedente finché il processo resta in esecuzione.

Per una pausa disattiva **Correzione automatica**. Per rimuovere OpenCorrect esci dall’app, chiudi gli editor e disinstalla da Impostazioni di Windows. Per tornare alla [Preview 2](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.2) installala dopo la disinstallazione completa. Mantieni privato il dizionario personale.

### Interfaccia italiana su Windows

Il menu accanto all’orologio e tutte le impostazioni seguono la lingua di visualizzazione di Windows. Le lingue di scrittura si scelgono separatamente.

Il logo tricolore indica che la correzione è attiva. In pausa, l’icona diventa grigia. Per cambiare stato usa **Ctrl+Maiusc+Q**, salvo personalizzazioni in **Tasti**. Se il menu indica app da riaprire, salva il lavoro e riavvia soltanto quelle app per caricare il motore aggiornato.

## macOS

1. Usa macOS 27 su un Mac con chip Apple. La sorgente di input ha una firma ad hoc, senza firma Developer ID né notarizzazione Apple. Se macOS blocca il pacchetto, lascia attive le protezioni. Puoi [compilare dal codice](../macos/README.md) con Xcode 27 su Mac.
2. Estrai **OpenCorrect.app**. Nel Finder premi **Maiuscole–Comando–G** e inserisci `~/Library/Input Methods/`. Se manca, crea la cartella Input Methods nella Libreria utente. Spostaci l’app. Se sostituisci una copia di prova, seleziona prima la tastiera abituale e conserva la vecchia app fuori da questa cartella.
3. Salva il lavoro, esci dall’account Mac e accedi di nuovo. In Impostazioni di Sistema → Tastiera → Inserimento testo → Modifica, premi **+** e aggiungi **OpenCorrect Italiano**. Mantieni disponibile anche la tastiera abituale.
4. Seleziona OpenCorrect dal menu di input. Da lì apri **Impostazioni OpenCorrect…** e attiva correzione, barra e completamento con Spazio. La sorgente di input si usa dal menu, quindi il doppio clic sull’app può lasciare il desktop invariato.

Per una pausa torna alla tastiera abituale. Per disinstallare, passa a un’altra sorgente, rimuovi OpenCorrect dall’elenco, sposta solo la sua app fuori da Input Methods ed esci e rientra nell’account. Per tornare alla copia precedente riposizionala prima del nuovo accesso.

## Prima prova

Apri un documento vuoto in Blocco note o TextEdit. Per isolare la prova sospendi temporaneamente le correzioni dell’editor. Digita a mano `voglio anch` e premi **Spazio** quando **anche** è evidenziato. Premi subito **Esc**. Ripeti la prova usando il punto al posto di Esc. Poi digita `Buona ` e scegli **giornata**. Ripristina le impostazioni dell’editor.

### Spazio e clic su Windows

In **Impostazioni → Generale** attiva **Mostra la barra dei suggerimenti** e **Completa con Spazio**.

- Digita `anch` e premi **Spazio** quando **anche** è la proposta centrale attiva. OpenCorrect completa la parola e aggiunge uno spazio.
- Nei campi WPF, OpenCorrect gestisce Spazio premuto da solo quando il suggerimento centrale è attivo e visibile. Per provare, digita `voglio anch` e premi Spazio. Verifica che compaia `voglio anche` seguito da un solo spazio.
- Dopo `Buona `, fai clic su una proposta per inserire la parola successiva. Puoi anche continuare a scrivere ignorando la barra.
- **Tab**, **Maiusc+Tab** e **Ctrl+Tab** restano all’app. Le vecchie assegnazioni di Tab vengono ignorate. Per passare da un campo all’altro non serve chiudere la barra con Esc.

## Memoria

Apri **Generale → Memoria personale** su Windows o **Impostazioni OpenCorrect… → Memoria personale** sul Mac. Nei nuovi profili la funzione è disattivata. Disattivarla conserva i contatori. Per eliminarli prima di rimuovere l’app usa **Azzera memoria personale** o **Azzera memoria…**. Le parole apprese su Windows hanno comandi separati. [Dati e privacy](../SECURITY.md#personal-memory).

### Impara parole e sequenze su Windows

In **Generale** attiva **Memoria personale**, **Completa con Spazio** e **Impara parole e sequenze**. Mostra la barra e seleziona l’italiano. Il nuovo interruttore parte spento anche se usavi già la memoria personale.

In Blocco note scrivi a mano `Buona riunione oggi` su tre righe, senza usare i suggerimenti. La prima lettera di `oggi` conferma `riunione`. Attendi qualche secondo e digita `Buona ` su una riga nuova. Cerca **riunione** nella barra. Una preferenza scelta esplicitamente può avere la precedenza. La parola successiva si seleziona con un clic.

Il modello usa parole già presenti nei dizionari. Può proporre completamenti da tre lettere e continuazioni dopo una o due parole. Le osservazioni pesano la metà ogni 30 giorni di inutilizzo. Se il programma non comunica correttamente gli eventi di scrittura, può saltare alcune parole. Disattivare la funzione conserva i conteggi. **Azzera memoria personale** cancella anche il nuovo profilo, lasciando intatto il dizionario separato.

## Risoluzione dei problemi

| Problema | Cosa verificare |
| --- | --- |
| La barra è assente | Controlla lingua, barra e completamento. Riapri l’editor o seleziona la sorgente giusta. Prova prima in un editor semplice. |
| La sorgente Mac è assente | Verifica la posizione dell’app estratta, il chip e la versione di macOS. Esci e accedi di nuovo. |
| Il testo viene corretto due volte | Prova un correttore alla volta, incluso quello dell’editor. |
| Spazio lascia la parola invariata | Solo il suggerimento centrale attivo si applica con Spazio. Le proposte passive e le parole successive richiedono un clic. |
| Il problema riguarda una sola app | Alcuni campi limitano l’accesso al testo. Usa la tastiera abituale nei campi incompatibili. |

[Segnala un problema](https://github.com/gabrielepetteno/OpenCorrect/issues/new) specificando versione del sistema operativo, editor, layout della tastiera, versione di OpenCorrect, tasti premuti e un esempio inventato. Evita password, log e testi personali.

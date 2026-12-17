# OpenCorrect · Mini landing

Visita [OpenCorrect su GitHub Pages](https://gabrielepetteno.github.io/OpenCorrect/). Apri [index.html](index.html) direttamente dal disco oppure servi questa cartella come sito statico. I file possono stare anche in una sottocartella. Non servono compilazione, account o servizi di terze parti per eseguire la demo.

- La prima sezione presenta il correttore e scarica le due edizioni desktop della Preview 4 da GitHub. **Guida** apre le istruzioni per la piattaforma scelta. Per le istruzioni complete vedi [Installazione](https://github.com/gabrielepetteno/OpenCorrect/blob/main/docs/INSTALL.it.md).
- La seconda sezione simula una correzione su una frase predefinita. Premi **Spazio**, poi **Esc** e seleziona **caffè?**. Puoi usare la tastiera, il mouse o il tocco. Non è un editor libero e non esegue il motore nativo.
- [Perché OpenCorrect?](https://gabrielepetteno.github.io/OpenCorrect/#confronto) confronta costo, uso offline ed elaborazione con Grammarly e LanguageTool per Mac. La prova in modalità aereo richiede l’app installata e attiva. Segue l’esempio di `tests/writing_tests.cpp`.
- Dopo il confronto trovi la scheda di Gabriele Pettenò con il [ritratto illustrato](assets/gabriele.png), i link a GitHub e LinkedIn, le domande frequenti e il collegamento per le segnalazioni pubbliche.
- La pagina non legge documenti né salva testo, preferenze o statistiche. Per scaricare i pacchetti o seguire i collegamenti a GitHub serve una connessione.

Il ritratto riprende lo stile della mascotte. La foto originale rimane fuori dal sito. La grafica usa illustrazioni locali e tre pesi di [Outfit](https://fontsource.org/fonts/outfit) ospitati localmente, con [licenza OFL](assets/OFL.txt).

## Manutenzione

Grammarly compare come testo semplice, senza link. Per aggiornare il confronto, verifica i piani e i requisiti sul sito ufficiale di Grammarly e riapri le fonti di LanguageTool collegate nella tabella e nella nota. Verifica sia i piani gratuiti e a pagamento sia i requisiti di rete. Distingui il server locale opzionale di LanguageTool dall’app per Mac. Aggiorna la data della verifica in `index.html` e, se cambiano le fonti, i collegamenti attesi in `tests/landing.py`.

Gli URL della Preview 4 sono espliciti. Quando esce una nuova versione, allinea i collegamenti in `index.html` agli allegati pubblicati e ai nomi verificati in [test_release.py](https://github.com/gabrielepetteno/OpenCorrect/blob/main/tests/test_release.py). Verifica anche le piattaforme supportate e le istruzioni. Il sito non controlla gli aggiornamenti dell’app.

Dalla radice del progetto, con Playwright per Python e i relativi browser di test disponibili, esegui

```sh
python -B tests/test_release.py
python -B tests/landing.py --screenshots build/landing-check
```

Per una versione di WebKit di test già installata puoi specificare il percorso dell’eseguibile con `OPEN_CORRECT_WEBKIT`. Il test usa contesti temporanei e blocca le richieste remote. Controlla la pagina da 320 a 1440 pixel, l’uso della tastiera, i comandi touch, la guida, la ripetizione della demo e le animazioni ridotte. Verifica anche le domande apribili, i profili pubblici e il ritorno a inizio pagina.

## GitHub Pages

Il sito usa la radice del ramo `gh-pages`, che contiene soltanto i file della cartella `landing/` e il file `.nojekyll`. Il ramo `main` conserva sorgenti e test. Per un aggiornamento autorizzato, dopo i test e il push su main, esegui `git subtree push --prefix=landing origin gh-pages` dalla radice del repository. Controlla l’esito di Pages e i download dal sito pubblicato.

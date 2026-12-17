/* Note di rilascio dell'app Android (scheda "Mobile" della pagina Info).
   Le versioni restano allineate a quelle del sito: ogni versione compare in entrambe le
   schede, anche quando non porta novità a una delle due. */
#include "content.h"

const CtBlock ct_info_mobile_blocks[] = {
    {CT_H2, "Release Notes"},
    {CT_VERSION, "3.6.3\03717 dicembre 2026"},
    {CT_LI, "\001La tastiera si apre:\002 Toccando un campo, per esempio la ricerca o l\u2019input di un kit, ora compare la tastiera. Prima Android ignorava la richiesta e non si poteva scrivere."},
    {CT_LI, "\001Accenti e simboli:\002 Lettere accentate, \u20ac, emoji e suggerimenti della tastiera arrivano nel campo come in qualsiasi altra app."},
    {CT_LI, "\001Il campo resta visibile:\002 Quando si apre la tastiera la pagina scorre da sola, così il campo in cui scrivi non finisce sotto la tastiera o sotto la barra degli strumenti."},
    {CT_LI, "\001Tastiera giusta per ogni campo:\002 Il tasto \u2713 chiude la tastiera nei campi su una riga, i campi su più righe vanno a capo e larghezza e altezza di Ridimensiona usano la tastiera numerica."},
    {CT_LI, "\001Campo di ricerca più pulito:\002 Niente più icone sovrapposte: la lente diventa la \u201cx\u201d per svuotare il campo. La ricerca tiene conto anche di simboli come \u20ac."},
    {CT_VERSION, "3.6.2\03717 dicembre 2026"},
    {CT_LI, "\001Note di rilascio divise:\002 La pagina Info ha due schede, Mobile e Web: ognuna mostra solo le novità della sua versione, così non si confondono."},
    {CT_LI, "\001Modalità minimale come sul sito:\002 La CronoBar diventa una barra a tutta larghezza in stile iOS, trasparente in cima e piena quando i contenuti ci passano sotto. Come sul sito, in questa modalità CronoGlass è spento."},
    {CT_LI, "\001Titoli grandi:\002 In modalità minimale ogni pagina ha un titolo grande che, scorrendo, si riduce nel titolo piccolo al centro della barra."},
    {CT_LI, "\001Tab bar:\002 In basso ci sono CronoTools, Converti, Strumenti, Info e Altro, che apre il menu."},
    {CT_LI, "\001Aggiornamenti nell’app:\002 L’app scarica da sola la nuova versione, mostra l’avanzamento e poi apre l’installazione di Android. Non serve più il browser."},
    {CT_VERSION, "3.6.1 Versione definitiva\03717 dicembre 2026"},
    {CT_LI, "\001Prima versione ufficiale:\002 CronoTools arriva su Android come app nativa, scritta in C e disegnata con OpenGL ES, senza pagine web."},
    {CT_LI, "\001Design del sito:\002 CronoGlass, CronoBar con menu e impostazioni, 17 temi, modalità minimale e opzioni di accessibilità."},
    {CT_LI, "\001Strumenti per le immagini:\002 Converti (JPG, PNG, WEBP, PDF, Base64), Ridimensiona, Ritaglia, Ruota, Specchia, Filtri e Colora. I file finiscono in Download/CronoTools."},
    {CT_LI, "\001Taglia video:\002 Scegli inizio e fine; il taglio non ricodifica il video."},
    {CT_LI, "\001QR Code:\002 Stili di punti e angoli, colori, logo al centro, esportazione PNG e SVG."},
    {CT_LI, "\001100 strumenti di testo:\002 Testo, scrittura, web, sviluppo, calcoli, date, colori, codici, sicurezza e dati strutturati."},
    {CT_LI, "\001Aggiornamenti:\002 Dalle Impostazioni l’app controlla le nuove release pubblicate su GitHub."},
};
const int ct_info_mobile_count = (int)(sizeof(ct_info_mobile_blocks) / sizeof(ct_info_mobile_blocks[0]));

/* Italian texts of the game's own files (DATA\TXT, DATA\TXT2 and
 * DATA\ONLINE). When the launcher resolved Italian, game_it_open hands
 * these files to the DOS layer in place of the copy's, so every game version
 * and every text ID shows them. The tables are UTF-8 and become the game
 * fonts' code page 437 when a file is opened. The raw files keep the line
 * endings and the 1A end marker of the copy. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "rt.h"

static const char *const it_ongame[600] = {
    [0x0] = "The Settlers II",
    [0x1] = "Gold Edition - V1.51",
    [0x2] = "Copyright BlueByte 1995-97",
    [0x3] = "Versione italiana - 3.3.1997",
    [0x64] = "Risoluzione - Giocatori",
    [0x65] = "Numero MIDI",
    [0x78] = "Menu di gioco",
    [0x79] = "Mappa",
    [0x7a] = "Osservazione",
    [0x7b] = "Osservazione",
    [0x7c] = "Debug",
    [0x7d] = "Termina partita",
    [0x7e] = "Salvare il mondo?",
    [0x7f] = "Salvare le maschere?",
    [0x80] = "Salvare la partita?",
    [0x81] = "Caricare la partita?",
    [0x82] = "0",
    [0x83] = "1",
    [0x84] = "2",
    [0x85] = "3",
    [0x86] = "Lingua inglese",
    [0x87] = "Lingua tedesca",
    [0x88] = "Attivo",
    [0x89] = "Disattivo",
    [0x8a] = "Avvia partita",
    [0x8b] = "Distribuzione",
    [0x8c] = "Militare",
    [0x8d] = "Tempi di produzione",
    [0x8e] = "Edifici",
    [0x8f] = "Stat. merci",
    [0x90] = "Continua",
    [0x91] = "Entra nel cancello",
    [0x92] = "Deseleziona tutto",
    [0x93] = "Produttività",
    [0x94] = "Scorte",
    [0x9b] = "Menu di gioco",
    [0x9c] = "Attività",
    [0x9d] = "Mappa",
    [0x9e] = "Osservazione",
    [0x9f] = "Osservazione",
    [0xa0] = "Debug",
    [0xa1] = "Output di debug",
    [0xa2] = "Preparazione mappa",
    [0xa3] = "Controllo output",
    [0xa4] = "Disco",
    [0xa5] = "Casa",
    [0xa6] = "Bandiera",
    [0xa7] = "Debug pool",
    [0xa8] = "Debug strada",
    [0xa9] = "Debug uomo",
    [0xaa] = "Debug ordine",
    [0xab] = "Debug prodotto",
    [0xac] = "Leggimi!",
    [0xad] = "Generatore mappe",
    [0xae] = "Distribuzione",
    [0xaf] = "Selezione",
    [0xb0] = "Militare",
    [0xb1] = "Produzione",
    [0xb2] = "Merci",
    [0xb3] = "Posta",
    [0xb4] = "Diario",
    [0xb5] = "Lettore CD",
    [0xb6] = "Disposizione tastiera",
    [0xb7] = "Che cos'è?",
    [0xb8] = "Strumenti",
    [0xb9] = "Statistiche",
    [0xba] = "Debug computer",
    [0xbb] = "Registro navi",
    [0xbc] = "Lettore MIDI",
    [0xbd] = "Trasporto",
    [0xbe] = "Terminare la partita?",
    [0xbf] = "Riavviare la partita?",
    [0xc0] = "Salvare il mondo?",
    [0xc1] = "Salvare le maschere?",
    [0xc2] = "Salvare la partita?",
    [0xc3] = "Caricare la partita?",
    [0xc4] = "Salvare il mondo predefinito?",
    [0xc5] = "Demolire?",
    [0xc6] = "Terminare il capitolo?",
    [0xc8] = "Nessun aiuto disponibile!",
    [0xc9] = "Non ancora disponibile!",
    [0xca] = "Solo per uso interno!",
    [0xcd] = "Menu di gioco",
    [0xce] = "Cambia lo zoom",
    [0xcf] = "Segui il prossimo uomo",
    [0xd0] = "Apri la finestra mappa",
    [0xd1] = "Mostra le immagini dell'intro",
    [0xd2] = "Mostra le immagini del gioco",
    [0xd3] = "Torna al menu principale",
    [0xd4] = "640*480 pixel",
    [0xd5] = "800*600 pixel",
    [0xd6] = "1024*768 pixel",
    [0xd7] = "1280*1024 pixel",
    [0xd8] = "Esegui!",
    [0xd9] = "Annulla!",
    [0xda] = "Ok?",
    [0xdb] = "Vai a",
    [0xdc] = "Effetti audio on/off",
    [0xdd] = "Volume effetti",
    [0xde] = "Musica on/off",
    [0xdf] = "Volume musica",
    [0xe0] = "Finestra priorità",
    [0xe1] = "CD-Audio attivo",
    [0xe2] = "CD-Audio disattivo",
    [0xe6] = "-> Costruisci casa",
    [0xe7] = "-> Pianta bandiera",
    [0xe8] = "-> Costruisci strada",
    [0xe9] = "Demolisci casa",
    [0xea] = "Rimuovi bandiera",
    [0xeb] = "Rimuovi strada",
    [0xec] = "Attacca",
    [0xed] = "Info",
    [0xee] = "Mappa",
    [0xef] = "-> Costruisci capanna",
    [0xf0] = "-> Costruisci casa",
    [0xf1] = "-> Costruisci castello",
    [0xf2] = "-> Scava miniere",
    [0xf3] = "Pianta bandiera",
    [0xf4] = "Costruisci bandiera grande",
    [0xf5] = "Costruisci bandiera di sbarco",
    [0xf6] = "Costruisci strada",
    [0xf7] = "Costruisci strada maestra",
    [0xf8] = "Costruisci canale",
    [0xf9] = "Costruisci QG",
    [0xfa] = "Altre finestre",
    [0xfb] = "Carica il file 'Leggimi'",
    [0xfc] = "Opzioni video",
    [0xfd] = "Modalità ausilio costruzione",
    [0xfe] = "Chiama il geologo",
    [0xff] = "Invia l'esploratore",
    [0x100] = "Globale/Locale",
    [0x101] = "Nomi degli edifici",
    [0x102] = "Vai al QG",
    [0x103] = "Interrompi la strada",
    [0x104] = "Trasporto",
    [0x105] = "Inizio",
    [0x106] = "Su",
    [0x107] = "Giù",
    [0x108] = "Fine",
    [0x109] = "Attacco impossibile!",
    [0x10a] = "Numero di attaccanti",
    [0x10b] = "Attaccanti forti",
    [0x10c] = "Attaccanti deboli",
    [0x10d] = "Più attaccanti",
    [0x10e] = "Meno attaccanti",
    [0x10f] = "Attacca!",
    [0x110] = "Riserva",
    [0x111] = "Consegna oro",
    [0x12c] = "Viveri",
    [0x12d] = "Ferro",
    [0x12e] = "Tavole",
    [0x12f] = "Grano",
    [0x130] = "Carbone",
    [0x131] = "Acqua",
    [0x132] = "Costruzione",
    [0x133] = "Gruppo 1",
    [0x134] = "Gruppo 2",
    [0x135] = "Gruppo 3",
    [0x136] = "15 m",
    [0x137] = "1 h",
    [0x138] = "4 h",
    [0x139] = "16 h",
    [0x13a] = "Ferma riproduzione",
    [0x13b] = "Nessun brano audio!",
    [0x13c] = "<Vassoio vuoto>",
    [0x13d] = "Capitolo",
    [0x13e] = "Mappa",
    [0x13f] = "Tempo",
    [0x140] = "Modalità singolo brano",
    [0x141] = "Modalità casuale",
    [0x142] = "Lettore CD normale",
    [0x154] = "The Settlers II Gold Edition",
    [0x155] = "Campagna romana",
    [0x156] = "Riprendi l'ultima partita",
    [0x157] = "Carica partita",
    [0x158] = "Gioco illimitato",
    [0x159] = "Intro",
    [0x15a] = "Crediti",
    [0x15b] = "Esci dal programma",
    [0x15c] = "Gioco illimitato - Impostazioni",
    [0x15d] = "Giocatore %ld",
    [0x15e] = "In partita?",
    [0x15f] = "Capo",
    [0x160] = "Modalità",
    [0x161] = "Avvia partita",
    [0x162] = "Indietro",
    [0x163] = "° Blue Byte 1995-97 - Italiano - V1.51",
    [0x164] = "Data: %s - %s",
    [0x165] = "Scenario",
    [0x166] = "Condizioni di vittoria",
    [0x167] = "Selezione mappe",
    [0x168] = "\"Isola delle colline\"",
    [0x169] = "\"Battaglia al centro\"",
    [0x16a] = "\"Altopiano dei draghi\"",
    [0x16b] = "\"L'isola verde\"",
    [0x16c] = "\"Quattro isole\"",
    [0x16d] = "\"Febbre dell'oro!\"",
    [0x16e] = "\"I bei vecchi tempi\"",
    [0x16f] = "\"Tra le montagne\"",
    [0x170] = "\"Il triangolo\"",
    [0x171] = "\"La tartaruga\"",
    [0x172] = "\"Il fossato\"",
    [0x173] = "\"L'amuleto\"",
    [0x174] = "\"Mare di lava\"",
    [0x175] = "\"L'altopiano\"",
    [0x176] = "\"Attraverso il deserto\"",
    [0x177] = "\"La foresta di querce\"",
    [0x178] = "\"Terra di nessuno - difettosa\"",
    [0x179] = "\"Il sentiero oscuro\"",
    [0x17a] = "\"Campagna sul fiume\"",
    [0x17b] = "\"La valle nera\"",
    [0x17c] = "(%d x %d) - %d giocatori",
    [0x17d] = "Massimo %d giocatori",
    [0x17e] = "Ok",
    [0x17f] = "Indietro",
    [0x180] = "Obiettivo",
    [0x181] = "Nessuno",
    [0x182] = "Conquista 3/4 della mappa",
    [0x183] = "Dominio totale",
    [0x184] = "Indietro",
    [0x185] = "Opzioni",
    [0x186] = "Opzioni",
    [0x187] = "Risoluzione dello schermo nel gioco",
    [0x188] = "%ld byte allocati. Risoluzione massima: %s.",
    [0x189] = "Indietro",
    [0x18a] = "Campagna romana",
    [0x18b] = "Scegli il capitolo",
    [0x18c] = "Gioca capitolo",
    [0x18d] = "Indietro",
    [0x18e] = "Selezione capitolo",
    [0x18f] = "Indietro",
    [0x190] = "I - Si parte",
    [0x191] = "II - Primo contatto",
    [0x192] = "III - Il valico",
    [0x193] = "IV - In alto mare",
    [0x194] = "V - Nella landa desolata",
    [0x195] = "VI - Paese diviso",
    [0x196] = "VII - Il serpente",
    [0x197] = "VIII - Rotte marittime",
    [0x198] = "IX - L'isola grigia",
    [0x199] = "X - L'ultima porta",
    [0x19a] = "Avvia demo",
    [0x19b] = "Avvia addestramento",
    [0x19c] = "Caratteristiche",
    [0x19d] = "Mouse:",
    [0x19e] = "Mouse I con driver su COM1",
    [0x19f] = "Mouse I con driver su COM2",
    [0x1a0] = "Mouse II su COM1",
    [0x1a1] = "Mouse II su COM2",
    [0x1a2] = "Attivo",
    [0x1a3] = "Disattivo",
    [0x1a4] = "In sequenza",
    [0x1a5] = "Casuale",
    [0x1a6] = "Hai completato con successo il capitolo %d.",
    [0x1a7] = "Esplorazione",
    [0x1a8] = "Posizione iniziale",
    [0x1a9] = "Merci nel QG",
    [0x1aa] = "Poche",
    [0x1ab] = "Normali",
    [0x1ac] = "Molte",
    [0x1ad] = "Alleanze",
    [0x1ae] = "Ognuno per sé",
    [0x1af] = "Umano contro computer",
    [0x1b0] = "Giocatore contro giocatore",
    [0x1b1] = "RAM insufficiente per queste impostazioni!",
    [0x1b2] = " ",
    [0x1b3] = " ",
    [0x1c2] = "Tutte le lettere",
    [0x1c3] = "Lettere militari",
    [0x1c4] = "Lettere geologiche",
    [0x1c5] = "Economia",
    [0x1c6] = "Varie",
    [0x1c7] = "Segnaposto 3",
    [0x1c8] = "Prima lettera",
    [0x1c9] = "Lettera precedente",
    [0x1ca] = "Lettera successiva",
    [0x1cb] = "Ultima lettera",
    [0x1cc] = "Vai al luogo",
    [0x1cd] = "Elimina lettera",
    [0x1ce] = "Edificio militare occupato.",
    [0x1cf] = "%s trovato.",
    [0x1d0] = "Ferro",
    [0x1d1] = "Oro",
    [0x1d2] = "Carbone",
    [0x1d3] = "Granito",
    [0x1d4] = "Acqua",
    [0x1d5] = "Nessuna lettera!",
    [0x1d6] = "Siamo sotto attacco!",
    [0x1d7] = "-",
    [0x1d8] = "-",
    [0x1d9] = "Non hai salvato@da 30 minuti.",
    [0x1da] = "Non hai salvato@da 60 minuti.",
    [0x1db] = "-",
    [0x1dc] = "Lettera: %ld/%ld - Ora: %ld:%2.2ld:%2.2ld",
    [0x1dd] = "Nuovo tipo di edificio:",
    [0x1de] = "Il programma di emergenza@è stato attivato!",
    [0x1df] = "Il programma di emergenza@è stato disattivato!",
    [0x1e0] = "Un magazzino è pronto",
    [0x1e1] = "Questa miniera@è esaurita",
    [0x1e2] = "Non c'è acqua@in questo pozzo",
    [0x1e3] = "Spazio insufficiente@per una nave",
    [0x1e4] = "Una nave è pronta",
    [0x1e5] = "Per salvare",
    [0x1e6] = "Edificio nemico@conquistato",
    [0x1e7] = "Edificio perso@al nemico",
    [0x1e8] = "Niente più@pesce",
    [0x1e9] = "Niente più@pietra",
    [0x1ea] = "Nave spedizione@pronta a salpare",
    [0x1eb] = "Nave spedizione@sbarcata",
    [0x1ec] = "Torre di avvistamento@occupata",
    [0x1ed] = "Missione",
    [0x1ee] = "Questo edificio ti ha fatto@perdere territorio",
    [0x1ef] = "Siamo bombardati@da una catapulta!",
    [0x1f4] = "Meno reclute",
    [0x1f5] = "Più reclute",
    [0x1f6] = "Pagina successiva",
    [0x1f7] = "Demolisci casa",
    [0x1f8] = "Informazioni",
    [0x1f9] = "Ordine cantiere",
    [0x1fa] = "Chiama geologo",
    [0x1fb] = "Chiama esploratori",
    [0x1fc] = "Elimina bandiera",
    [0x1fd] = "Attacca",
    [0x1fe] = "Difesa debole",
    [0x1ff] = "Difesa forte",
    [0x200] = "Meno difensori",
    [0x201] = "Più difensori",
    [0x202] = "Meno attaccanti",
    [0x203] = "Più attaccanti",
    [0x204] = "Interno",
    [0x205] = "Centro del paese",
    [0x206] = "Aree di confine",
    [0x207] = "Navi/Barche",
    [0x208] = "Dimensione del paese",
    [0x209] = "Edifici",
    [0x20a] = "Abitanti",
    [0x20b] = "Merci",
    [0x20c] = "Forza militare",
    [0x20d] = "Oro",
    [0x20e] = "Produttività",
    [0x20f] = "Nemici sconfitti",
    [0x210] = "Prima nave",
    [0x211] = "Nave precedente",
    [0x212] = "Nave successiva",
    [0x213] = "Ultima nave",
    [0x214] = "Vai alla nave",
    [0x215] = "Nessuna nave disponibile",
    [0x216] = "Al porto di destinazione",
    [0x217] = "Avvia spedizione",
    [0x218] = "A nord",
    [0x219] = "A nord-ovest",
    [0x21a] = "A nord-est",
    [0x21b] = "A sud-est",
    [0x21c] = "A sud-ovest",
    [0x21d] = "A sud",
    [0x21e] = "Fonda colonia",
    [0x21f] = "Usa valori predefiniti",
    [0x220] = "(Casa disabitata)",
    [0x221] = "Produzione on/off",
    [0x222] = "(fermata)",
    [0x223] = "Preleva dal magazzino",
    [0x224] = "Ferma stoccaggio",
    [0x225] = "(edificio)",
    [0x226] = "(1 soldato)",
    [0x227] = "(%d soldati)",
    [0x228] = "Interrompi spedizione",
    [0x229] = "Seleziona tutto",
    [0x22a] = "Aiuto",
    [0x22b] = "Salvataggio automatico",
    [0x22c] = "Disattivo",
    [0x22d] = "15 m.",
    [0x22e] = "30 m.",
    [0x22f] = "60 m.",
    [0x230] = "120 m.",
    [0x231] = "Fine della partita",
    [0x232] = "Continua la partita",
    [0x233] = "Termina partita",
    [0x234] = "Il vincitore:",
    [0x235] = "I vincitori:",
    [0x236] = "Memoria libera: %ld byte",
    [0x237] = "Memoria usata: Mappa: %ld + Grafica: %ld = %ld byte",
    [0x238] = "Memoria rimanente: %ld byte",
    [0x239] = "GTXT_WIN_COMPUSA",
    [0x23a] = "Fine",
    [0x23b] = "Rotte commerciali",
    [0x23c] = "Nuova rotta",
    [0x23d] = "Campagna mondiale",
    [0x23e] = "Avvia",
    [0x23f] = "Mappe proprie",
    [0x240] = "Mappe vecchie",
    [0x241] = "Mappe nuove",
    [0x242] = "di",
    [0x243] = "Larghezza",
    [0x244] = "Altezza",
    [0x245] = "Domini questo continente!",
    [0x246] = "Domini il mondo!",
    [0x247] = "Mouse:",
    [0x248] = "Mouse I con driver (modo PS2)",
    [0x249] = "Mouse I con driver (COM1)",
    [0x24a] = "Mouse I con driver (COM2)",
    [0x24b] = "Driver mouse sconosciuto o assente",
    [0x24c] = "Mouse seriale I su COM1",
    [0x24d] = "Mouse diretto II su COM1",
    [0x24e] = "Mouse diretto II su COM2",
    [0x24f] = "Mappa non valida",
};
static const char *const it_names[300] = {
    [0x0] = "Legno",
    [0x1] = "Tavole",
    [0x2] = "Pietre",
    [0x3] = "Carne",
    [0x4] = "Grano",
    [0x5] = "Farina",
    [0x6] = "Pesce",
    [0x7] = "Prosciutto",
    [0x8] = "Pane",
    [0x9] = "Acqua",
    [0xa] = "Birra",
    [0xb] = "Carbone",
    [0xc] = "Ferro grezzo",
    [0xd] = "Oro",
    [0xe] = "Ferro",
    [0xf] = "Monete",
    [0x10] = "Pinze",
    [0x11] = "Ascia",
    [0x12] = "Sega",
    [0x13] = "Piccone",
    [0x14] = "Martello",
    [0x15] = "Pala",
    [0x16] = "Crogiolo",
    [0x17] = "Canna e lenza",
    [0x18] = "Falce",
    [0x19] = "Mannaia",
    [0x1a] = "Mattarello",
    [0x1b] = "Arco",
    [0x1c] = "Spada",
    [0x1d] = "Scudo",
    [0x1e] = "Barca",
    [0x32] = "Taglialegna",
    [0x33] = "Foresteria",
    [0x34] = "Cava",
    [0x35] = "Pescheria",
    [0x36] = "Cacciatore",
    [0x37] = "Segheria",
    [0x38] = "Fattoria",
    [0x39] = "Porcile",
    [0x3a] = "Allev. asini",
    [0x3b] = "Macello",
    [0x3c] = "Mulino",
    [0x3d] = "Panetteria",
    [0x3e] = "Fonderia ferro",
    [0x3f] = "Officina",
    [0x40] = "Armeria",
    [0x41] = "Zecca",
    [0x42] = "Cantiere",
    [0x43] = "Birrificio",
    [0x44] = "Min. oro",
    [0x45] = "Min. ferro",
    [0x46] = "Min. carbone",
    [0x47] = "Min. granito",
    [0x48] = "Magazzino",
    [0x49] = "Porto",
    [0x4a] = "Quartier gen.",
    [0x4b] = "Caserma",
    [0x4c] = "Corpo guardia",
    [0x4d] = "Torre guardia",
    [0x4e] = "Fortezza",
    [0x4f] = "Vedetta",
    [0x50] = "Pozzo",
    [0x51] = "Catapulta",
    [0x78] = "Aiutante",
    [0x79] = "Taglialegna",
    [0x7a] = "Pescatore",
    [0x7b] = "Guardaboschi",
    [0x7c] = "Carpentiere",
    [0x7d] = "Scalpellino",
    [0x7e] = "Cacciatore",
    [0x7f] = "Contadino",
    [0x80] = "Mugnaio",
    [0x81] = "Panettiere",
    [0x82] = "Macellaio",
    [0x83] = "Minatore",
    [0x84] = "Birraio",
    [0x85] = "Porcaro",
    [0x86] = "Asinaio",
    [0x87] = "Fonditore",
    [0x88] = "Coniatore",
    [0x89] = "Metallurgico",
    [0x8a] = "Armaiolo",
    [0x8b] = "Costruttore",
    [0x8c] = "Progettista",
    [0x8d] = "Geologo",
    [0x8e] = "Soldato",
    [0x8f] = "Soldato scelto",
    [0x90] = "Sergente",
    [0x91] = "Ufficiale",
    [0x92] = "Generale",
    [0x93] = "Esploratore",
    [0x94] = "Carpentiere",
    [0x95] = "Asino da soma",
    [0xa0] = "Romani",
    [0xa1] = "Vichinghi",
    [0xa2] = "Giapponesi",
    [0xa3] = "Africani",
    [0xaa] = "Umano",
    [0xab] = "Umano",
    [0xac] = "Computer",
    [0xb4] = "Legno",
    [0xb5] = "Tavole",
    [0xb6] = "Pietre",
    [0xb7] = "Cibo",
    [0xb8] = "Acqua",
    [0xb9] = "Birra",
    [0xba] = "Carbone",
    [0xbb] = "Ferro grezzo",
    [0xbc] = "Oro",
    [0xbd] = "Ferro",
    [0xbe] = "Monete",
    [0xbf] = "Strumenti",
    [0xc0] = "Armi",
    [0xc1] = "Barche",
    [0xc8] = "Nettuno",
    [0xc9] = "Marte",
    [0xca] = "Apollo",
    [0xcb] = "Venere",
    [0xcc] = "Diana",
    [0xcd] = "Giove",
    [0xce] = "Plutone",
    [0xcf] = "Saturno",
    [0xd0] = "Giulio Cesare",
    [0xd1] = "Ottaviano",
    [0xd2] = "Augusto",
    [0xd3] = "Giunone",
    [0xd4] = "Tiberio",
    [0xd5] = "Caligola",
    [0xd6] = "Claudio",
    [0xd7] = "Nerone",
    [0xd8] = "Galba",
    [0xd9] = "Otone",
    [0xda] = "Vitellio",
    [0xdb] = "Vespasiano",
    [0xdc] = "Tito",
    [0xdd] = "Domiziano",
    [0xde] = "Nerva",
    [0xdf] = "Traiano",
    [0xe0] = "Romolo",
    [0xe1] = "Remo",
    [0xe2] = "Vesta",
    [0xe3] = "Latonia",
    [0xe4] = "Faustolo",
    [0xe5] = "Amulio",
    [0xe6] = "Bruto",
    [0xe7] = "Quirino",
    [0xe8] = "Bounty",
    [0xe9] = "Latium",
    [0xea] = "Camilla",
    [0xeb] = "Gallus",
    [0xec] = "Sparta",
    [0xed] = "Ben Hur",
    [0xee] = "Pontius",
    [0xfa] = "Ottaviano",
    [0xfb] = "Giulio",
    [0xfc] = "Bruto",
    [0xfd] = "Erik",
    [0xfe] = "Knut",
    [0xff] = "Olof",
    [0x100] = "Yamauchi",
    [0x101] = "Tsunami",
    [0x102] = "Hakirawashi",
    [0x103] = "Shaka",
    [0x104] = "Todo",
    [0x105] = "Mnga Tscha",
};
static const char *const it_miss_000[120] = {
    [0x0] = "Diario di Ottavio:@@@@@@Quarto giorno dopo il naufragio.@@@@@@Ieri tutti i supe"
        "rstiti si sono riuniti per fare il punto. Non essendoci prospettive di un salva"
        "taggio a breve, abbiamo deciso di stabilirci su questa isola straniera. Le merc"
        "i salvate dalla nave ci saranno di grande aiuto. La cosa più importante sarà re"
        "ndere utilizzabili le materie prime dell'isola per costruire un insediamento. A"
        "bbiamo urgente bisogno di alloggi per un taglialegna, un carpentiere e lo scalp"
        "ellino.",
    [0x1] = "Costruisci alloggi per un taglialegna, un carpentiere e uno scalpellino.",
    [0x2] = "Ottavo giorno dopo il naufragio.@@@@@@Le basi per costruire il nostro insediame"
        "nto sono pronte. Ma gli alberi in questa zona non dureranno a lungo. Per garant"
        "ire a lungo termine la fornitura di legno ci serve un guardaboschi.",
    [0x3] = "Costruisci una foresteria.",
    [0x4] = "Undicesimo giorno del secondo mese dopo il naufragio.@@@@@@Non sappiamo ancora "
        "se siamo soli su quest'isola. Per sicurezza dovremmo erigere un avamposto ai co"
        "nfini aperti verso l'interno.",
    [0x5] = "Costruisci una caserma al confine settentrionale del tuo insediamento.",
    [0x6] = "Quinto giorno del terzo mese.@@@@@@Espandendo il nostro territorio abbiamo ragg"
        "iunto la montagna a nord. Il nostro geologo dovrebbe esaminare il terreno laggi"
        "ù. A lungo termine ci servono combustibile, materiali da costruzione e anche ar"
        "mi e denaro. Dobbiamo quindi trovare ferro, oro, carbone e granito.",
    [0x7] = "Costruisci una strada verso la montagna e invia lì il tuo geologo.",
    [0x8] = "Sedicesimo giorno del sesto mese.@@@@@@Abbiamo trovato minerale di ferro e@ora "
        "potremmo produrre armi. Nulla ostacola più l'ulteriore@esplorazione dell'isola."
        " Ma prima dobbiamo costruire una@miniera di ferro e la relativa fonderia. Un'ar"
        "meria@potrebbe poi occuparsi di produrre spade e scudi. Dobbiamo@però sfamare a"
        "nche i minatori. Le nostre scorte sono@quasi esaurite. Ci servono cacciatori e "
        "pescatori!",
    [0x9] = "Costruisci una miniera di ferro, una fonderia di ferro e un'armeria.",
    [0xa] = "Ultimo giorno dell'ottavo mese dopo lo sbarco.@@@@@@A nord del nostro nuovo ava"
        "mposto si estende una vasta pianura fertile. Lì si aprono nuove possibilità per"
        " ampliare il nostro insediamento. Per farlo però ci servono soldati.",
    [0xb] = "Raggiungi la pianura settentrionale.",
    [0xc] = "Dodicesimo giorno del nono mese.@@@@@@Dopo esserci spinti più a nord abbiamo ra"
        "ggiunto la pianura. Finalmente c'è spazio per costruire edifici più grandi e fa"
        "ttorie. Ora vogliamo cercare materie prime nelle montagne circostanti.",
    [0xd] = "Cerca nuove materie prime.",
    [0xe] = "Abbiamo trovato una vena d'oro e ora possiamo coniare preziose monete. Piano pi"
        "ano la vita qui diventa quasi comoda come a casa.",
    [0x10] = "La fornitura alle fonderie è garantita: abbiamo trovato carbone nelle montagne "
        "occidentali. Ora possiamo lavorare senza problemi i nostri minerali. Tutto proc"
        "ede molto bene.",
    [0x12] = "Poiché i geologi hanno trovato giacimenti di granito in montagna, la fornitura "
        "di pietre è assicurata per il momento.",
    [0x14] = "Il nostro geologo ha trovato una sorgente. Ora possiamo ricavare acqua con un p"
        "ozzo.",
    [0x16] = "Abbiamo coniato le prime monete d'oro e ora possiamo pagare l'addestramento dei"
        " nostri soldati.",
    [0x18] = "La costruzione della nostra prima fattoria di grano è terminata. Il grano può e"
        "ssere macinato in farina al mulino oppure dato da mangiare ai maiali. La situaz"
        "ione degli approvvigionamenti migliora sempre di più.",
    [0x1a] = "Il nuovo allevamento di maiali garantisce forniture sicure al nostro macello.",
    [0x1c] = "Il mulino a vento fornirà alla panetteria abbastanza farina.",
    [0x1e] = "I nostri esploratori hanno scoperto uno strano oggetto. Sembra un cancello. Evi"
        "dentemente altre persone sono state su quest'isola prima di noi. Sul cancello h"
        "anno trovato perfino un'iscrizione in lettere latine. Sembra molto strana e con"
        "traddittoria, forse un indovinello: 'Sede ad vagari!' 'Fermati per andare avant"
        "i!' Chissà cosa significa?!",
    [0x64] = "Secondo giorno del tredicesimo mese dopo lo sbarco.@@@@@@Ieri è iniziato il sec"
        "ondo anno e oggi ce l'abbiamo fatta. La costruzione del nostro nuovo insediamen"
        "to è completa e i nostri uomini hanno di che vivere. E i geologi riferiscono di"
        " strani movimenti al cancello. Sembra che si sia aperta una via che può portarc"
        "i via da quest'isola. Questo sembra il senso dell'indovinello: bisogna fermarsi"
        " e colonizzare per andare avanti. Staremo a vedere. Forse davvero tutte le stra"
        "de portano a Roma.",
};
static const char *const it_miss_001[120] = {
    [0x0] = "Diario di Ottavio:@@@@@@Quarto giorno dopo il naufragio.@@@@@@Ieri tutti i supe"
        "rstiti si sono riuniti per fare il punto. Non essendoci prospettive di un salva"
        "taggio a breve, abbiamo deciso di stabilirci su questa isola straniera. Le merc"
        "i salvate dalla nave ci saranno di grande aiuto. La cosa più importante sarà re"
        "ndere utilizzabili le materie prime dell'isola per costruire un insediamento. A"
        "bbiamo urgente bisogno di alloggi per un taglialegna, un carpentiere e uno scal"
        "pellino.",
    [0x1] = "Costruisci alloggi per un taglialegna, un carpentiere e uno scalpellino.",
    [0x2] = "Ottavo giorno dopo il naufragio.@@@@@@Le basi per costruire il nostro insediame"
        "nto sono pronte. Ma gli alberi in questa zona non dureranno a lungo. Per garant"
        "ire a lungo termine la fornitura di legno ci serve un guardaboschi.",
    [0x3] = "Costruisci una foresteria.",
    [0x4] = "Undicesimo giorno del secondo mese dopo il naufragio.@@@@@@Non sappiamo ancora "
        "se siamo soli su quest'isola. Per sicurezza dovremmo erigere una caserma al con"
        "fine esposto verso l'interno dell'isola.",
    [0x5] = "Costruisci una caserma al confine settentrionale del tuo insediamento.",
    [0x6] = "Quinto giorno del terzo mese.@@@@@@Il nostro territorio si è esteso fino alla m"
        "ontagna a nord. Il nostro geologo ne studierà il terreno. A lungo termine ci se"
        "rvono combustibile e materiali da costruzione, oltre ad armi e oro coniato. Dob"
        "biamo quindi trovare ferro, oro, carbone e granito.",
    [0x7] = "Costruisci una strada verso la montagna e invia lì il tuo geologo.",
    [0x8] = "Sedicesimo giorno del sesto mese.@@@@@@Abbiamo trovato minerale di ferro e ora "
        "possiamo produrre armi. Non ci sono più ostacoli all'esplorazione dell'isola. P"
        "rima dobbiamo costruire una miniera di ferro e una fonderia di ferro. Un'armeri"
        "a può poi iniziare a produrre spade e scudi. Dobbiamo anche sfamare i minatori,"
        " le nostre scorte sono quasi esaurite. Ci servono cacciatori e pescatori!",
    [0x9] = "Costruisci una miniera di ferro, una fonderia di ferro e un'armeria.",
    [0xa] = "Ultimo giorno dell'ottavo mese dopo lo sbarco.@@@@@@A nord del nostro nuovo ava"
        "mposto si estende una pianura aperta e fertile. Lì si aprono nuove possibilità "
        "per ampliare il nostro insediamento, ma per farlo ci servono più soldati.",
    [0xb] = "Raggiungi la pianura settentrionale e continua ad ampliare il confine.",
    [0xc] = "Dodicesimo giorno del nono mese.@@@@@@Dopo esserci spinti più a nord abbiamo fi"
        "nalmente trovato spazio per costruire edifici più grandi e fattorie. Ora intend"
        "iamo cercare materie prime nelle montagne circostanti.",
    [0xd] = "Cerca nuove materie prime e assicurati il cibo. Esplora tutta l'isola.",
    [0xe] = "Abbiamo scoperto una vena d'oro e ora possiamo produrre preziose monete in una "
        "zecca. Così la vita qui sarà quasi comoda come a casa.",
    [0x10] = "Abbiamo garantito il combustibile alle officine trovando carbone nelle montagne"
        " occidentali. Ora possiamo lavorare senza problemi i nostri minerali. Tutto va "
        "benissimo.",
    [0x12] = "I geologi hanno trovato giacimenti di granito in montagna: questo garantirà nuo"
        "ve scorte di pietra per il momento.",
    [0x14] = "Il nostro geologo ha trovato una sorgente. Ora possiamo fornire acqua fresca al"
        " nostro insediamento.",
    [0x16] = "Abbiamo coniato le prime monete d'oro e ora possiamo pagare l'addestramento dei"
        " nostri soldati.",
    [0x18] = "La costruzione della nostra prima fattoria di grano è terminata. Il grano può e"
        "ssere lavorato in farina al mulino oppure usato per nutrire i maiali. La situaz"
        "ione degli approvvigionamenti dovrebbe ora continuare a migliorare.",
    [0x1a] = "Il nostro nuovo allevamento di maiali può fornire animali a un macellaio.",
    [0x1c] = "Il mulino a vento può fornire a un panettiere abbastanza farina per cuocere il "
        "pane.",
    [0x1e] = "I nostri esploratori hanno scoperto uno strano oggetto. Sembra un cancello. Evi"
        "dentemente non siamo i primi uomini su quest'isola. Hanno perfino trovato un'is"
        "crizione latina sul cancello. Sembra bizzarra e contraddittoria, forse un indov"
        "inello: \"Consiste ut procederas!\" - \"Fermati per andare avanti!\". Che cosa "
        "può significare?",
    [0x64] = "Secondo giorno del tredicesimo mese dopo lo sbarco.@@@@@@Ieri è iniziato il sec"
        "ondo anno e sembra che siamo riusciti a colonizzare quest'isola. Gli esplorator"
        "i riferiscono di strani movimenti vicino al cancello. Sembra che si sia aperta "
        "una via che può portarci via da quest'isola. Questo sembra il senso dell'indovi"
        "nello: dobbiamo fermarci per andare avanti. Diamo un'occhiata, forse davvero tu"
        "tte le strade portano a Roma.@@@@@@@@@@@@@@@@@@",
    [0x65] = "Hai completato questa missione. Il secondo Capitolo ti attende... @@@@ Puoi ini"
        "ziare la prossima missione dal menu principale quando vuoi.",
};
static const char *const it_miss_002[120] = {
    [0x0] = "Terzo giorno del secondo anno.@@@@@@Abbiamo raggiunto una seconda isola che sem"
        "bra disabitata. Le scorte di attrezzi del buon vecchio Tortius si stanno esaure"
        "ndo. Abbiamo urgente bisogno di un'officina dei metalli per fabbricare nuovi at"
        "trezzi.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x1] = "Costruisci un'officina dei metalli e addentrati nell'interno dell'isola. Fai mo"
        "lta attenzione alle scorte di viveri e materie prime.",
    [0x2] = "Ci siamo spinti un po' più a nord e abbiamo incontrato un connazionale. Era l'u"
        "nico superstite di un altro naufragio ed è molto felice di rivedere altri uomin"
        "i. Anche noi siamo contenti: l'uomo è un birraio. Se dovessimo entrare in confl"
        "itto, la birra darà coraggio ai nostri uomini. Un soldato ha bisogno di molto p"
        "iù di uno scudo e di una spada! @@@@L'uomo ci parla anche di rovine che ha scop"
        "erto sull'isola. Temo che prima o poi dovremo stare più attenti.@@@@@@@@@@@@@@@"
        "@@@@@@@@@@@@@@@@@",
    [0x3] = "Addentrati nell'interno dell'isola. Fai molta attenzione alle scorte di viveri "
        "e materie prime.",
    [0x4] = "Abbiamo trovato le rovine. Contenevano progetti per una torre di guardia. Ora d"
        "ovremmo pensare a costruire fortificazioni. Sono più convinto che mai che non s"
        "iamo soli su quest'isola.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x5] = "Addentrati nell'interno dell'isola. Fai molta attenzione alle scorte di viveri "
        "e materie prime.",
    [0x6] = " Abbiamo trovato le rovine. Contenevano progetti per una torre di guardia. Qual"
        " è l'origine di queste strutture? Chi le ha costruite? Temo che la pace finirà "
        "presto.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x7] = "Addentrati nell'interno dell'isola. Fai molta attenzione alle scorte di viveri "
        "e materie prime.",
    [0x8] = "Chiunque sia o sia stato su quest'isola se ne intende di costruzioni. Abbiamo t"
        "rovato le rovine di una possente fortezza dalla fattura esemplare. I nostri arc"
        "hitetti hanno già preparato un progetto.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x9] = "Addentrati nell'interno dell'isola. Fai molta attenzione alle scorte di viveri "
        "e materie prime.",
    [0xa] = "Ventiseiesimo giorno del terzo mese del secondo anno.@@@@@@I miei timori trovan"
        "o nuova conferma. I miei uomini hanno trovato una bambola di pezza e due punte "
        "di lancia del tipo usato dalle tribù nubiane. Questi manufatti non sembrano mol"
        "to antichi.",
    [0xc] = "Il nostro territorio si allarga e le vie di trasporto diventano sempre più lung"
        "he. Dobbiamo costruire un magazzino per rispondere più rapidamente ai bisogni d"
        "ella nostra gente.",
    [0xe] = "Diario di Ottavio.@@@@Quarto giorno del quarto mese del secondo anno.@@@@Era pr"
        "evedibile: abbiamo incontrato i nubiani. All'inizio sono stati molto cordiali. "
        "Ci hanno perfino raccontato della loro reliquia sacra e presto è stato chiaro c"
        "he era uno dei cancelli. Ci hanno negato l'accesso alla reliquia sacra; dovremo"
        " combattere per entrarci.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0xf] = "Attacca i nubiani e impadronisciti del loro cancello.",
    [0x10] = "I nubiani sono pessimi combattenti, ma hanno una catapulta che dobbiamo distrug"
        "gere. Forse potremo catturare i progetti per costruire un'arma simile.@@@@@@@@@"
        "@@@@@@@@@@@@@@@@@@@@@@@",
    [0x11] = "Cattura la catapulta e poi entra nel cancello.",
    [0x12] = "Ventisettesimo giorno del nono mese.@@@@@@Abbiamo vinto la battaglia e l'isola "
        "è nostra. Il cancello si è riattivato. Sono entusiasta all'idea di dove ci port"
        "erà il nostro viaggio. L'iscrizione sul cancello è in latino. Spero di seguire "
        "le orme dei nostri leggendari predecessori quando viaggiarono verso Roma...@@@@"
        "@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x13] = "Hai completato questa missione. Il terzo Capitolo ti attende...",
};
static const char *const it_miss_003[50] = {
    [0x0] = "Diciassettesimo giorno del terzo mese del terzo anno.@@@@Abbiamo ormai preso l'"
        "abitudine a fondare un insediamento vitale. Tutto dovrebbe ormai funzionare com"
        "e un orologio.@@@@Abbiamo incontrato un altro naufrago. Ci ha messi in guardia "
        "dalle tribù nubiane ostili nell'est dell'isola. Secondo lui anche le montagne a"
        " est hanno grandi quantità d'oro. L'uomo non sapeva nulla di un cancello, ma co"
        "nosceva solo una piccola parte dell'isola.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x1] = "Spostati verso est.",
    [0x2] = "Ventitreesimo giorno del dodicesimo mese del terzo anno.@@@@Siamo entrati in co"
        "ntatto con i nubiani. Il loro atteggiamento è molto minaccioso ma non apertamen"
        "te aggressivo. Probabilmente cambierà presto. Dovremmo costruire una torre di a"
        "vvistamento per tenere d'occhio le loro terre.@@@@Le notizie sui ricchi giacime"
        "nti d'oro sembrano vere. Il capo nubiano si pavoneggia con i suoi gioielli d'or"
        "o come un pavone.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x3] = "Cerca il cancello.",
    [0x4] = "Primo giorno del secondo mese @@del quarto anno dopo lo sbarco. @@@@La tribù a "
        "nord ci sbarra la strada verso un altro cancello. Lo considera anch'essa la pro"
        "pria reliquia sacra. Non ci resta che combattere.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x5] = "Ottieni l'accesso al cancello a nord.",
    [0x6] = "Abbiamo raggiunto il cancello e lo abbiamo attivato. Non sappiamo dove ci porte"
        "rà il prossimo passo, ma andremo avanti.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x7] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_004[50] = {
    [0x0] = "Nono giorno del nono mese del quarto anno.@@@@Ieri abbiamo incontrato uno scono"
        "sciuto dall'aspetto davvero spaventoso. Ha una stazza enorme, occhi azzurri e c"
        "apelli d'oro luminosi. Molto tempo fa in una taverna di un porto romano ho sent"
        "ito storie di gente simile che vive nel lontano nord. Come è arrivato qui? Semb"
        "ra sospettoso e rifiuta di parlarci. Lo tratteremo come nostro ospite per qualc"
        "he giorno (il poveretto sembra affamato). Forse poi cambierà atteggiamento.@@@@"
        "@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x1] = "Esplora i dintorni.",
    [0x2] = "Sedicesimo giorno del nono mese del quarto anno.@@@@Ebbene, quali meraviglie pu"
        "ò fare un po' di generosità. Il gigante biondo ci ha detto di appartenere a un "
        "popolo che si chiama \"Vichinghi\". Dice che vivevano su una grande isola non l"
        "ontano a est, ma che furono sconfitti da una tribù ostile. Si chiama Erik. Che "
        "nome strano! Se gli crediamo, di mestiere fa il carpentiere navale. Il mio cuor"
        "e batte più forte all'idea di poter presto risalire su una nave, sentire le ond"
        "e sotto la chiglia, il grido dei gabbiani e il vento nelle vele...@@Ma prima do"
        "bbiamo costruire un cantiere navale e un porto.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x3] = "Costruisci un porto e un cantiere navale. Nel cantiere costruisci una grande na"
        "ve mercantile e organizza una spedizione dal porto.",
    [0x4] = "Su una piccola isola in mezzo a un arcipelago abbiamo scoperto un enorme cimite"
        "ro di balene, con centinaia di scheletri giganteschi. Che vista imponente. All'"
        "inizio non capivamo come fossero arrivate lì quelle creature. Erik ci ha spiega"
        "to che il suo popolo viveva di questi animali e li venerava come creature sacre"
        ". Per questo le loro ossa venivano portate in questo luogo sacro dopo la caccia"
        ". Erik è inquieto, vuole andarsene perché teme gli spiriti delle creature morte"
        ".@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x5] = "Esplora l'isola. Cerca il cancello successivo.",
    [0x6] = "Abbiamo raggiunto il cancello e lo abbiamo attivato. Ora la via è libera.@@@@@@"
        "@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@ ",
    [0x7] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_005[50] = {
    [0x0] = "Siamo circondati solo da una landa desolata. I confini di questo mondo sembrano"
        " montagne impenetrabili o colate di lava.@@@@Qui è impossibile tenere il conto "
        "del tempo. Un crepuscolo perenne e fioco avvolge ogni cosa e non c'è né luce de"
        "l sole né luce delle stelle.@@@@Quali meraviglie e quali pericoli si nascondono"
        " qui?@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x1] = "Continua a cercare il cancello. C'è poco spazio per costruire; valuta bene come"
        " sfruttare le risorse.",
    [0x2] = "Abbiamo incontrato uomini dall'aspetto molto più strano del nostro carpentiere "
        "navale vichingo. @@Si fanno chiamare \"Figli del Nippon\". Sono bassi e magri m"
        "a chiaramente abili e tenaci. Il loro tratto più strano è il colore della pelle"
        ": giallo ocra, e gli occhi sono solo due sottili fessure. Si comportano in modo"
        " amichevole, ma è inquietante guardarli per il loro aspetto così strano.",
    [0x4] = "I \"Figli del Nippon\" a sud hanno parenti a nord. I loro rapporti sembrano mol"
        "to amichevoli. Fare la guerra a uno dei due popoli significa farla anche all'al"
        "tro. Dobbiamo considerare con attenzione la prospettiva di una guerra...",
    [0x6] = "Abbiamo trovato il cancello e lo abbiamo occupato. Possiamo attraversarlo quand"
        "o vogliamo!@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x7] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_006[50] = {
    [0x0] = "Ultimo giorno del quinto anno.@@@@Incisioni nella roccia suggeriscono che a sud"
        "-ovest ci sia un'isola. Sembra che vi siano grandi giacimenti d'oro.@@@@@@@@@@@"
        "@@@@@@@@@@@@@@@@@@@",
    [0x1] = "Trova il cancello e occupalo! Verifica le possibilità di costruire un porto.",
    [0x2] = "I vichinghi hanno un insediamento dietro la grande catena montuosa a est della "
        "nostra isola. Dalle cime delle montagne si vede a nord-est un'altra grandissima"
        " terraferma.@@@@@@@@ Non abbiamo ancora trovato traccia di un cancello e i prig"
        "ionieri di guerra dicono di non saperne nulla, ma sono pessimi bugiardi.",
    [0x4] = "Abbiamo conquistato ai vichinghi la piccola area di terra oltre la catena montu"
        "osa.@@Abbiamo fatto altri prigionieri che ci hanno detto dov'è il cancello. Com"
        "e sospettavamo, è nell'estremo nord-est.@@Tranne una piccola zona a sud della t"
        "erraferma, è tutta in mano ai vichinghi. Dobbiamo costruire rapidamente un port"
        "o lì e procurarci nuovi rifornimenti.",
    [0x6] = "Abbiamo trovato il cancello e lo abbiamo occupato.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@"
        "@@@@@@@@@@@@@@@@@@@@@@@",
    [0x7] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_007[50] = {
    [0x0] = "Quarto giorno dell'undicesimo mese del sesto anno.@@@@Sembra che la nostra peni"
        "sola sia collegata al resto del continente solo da due strette valli. Le tracce"
        " suggeriscono che a sud ci sia una tribù barbara di vichinghi.@@@@@@@@@@@@@@@@@"
        "@@@@@@@@@@@",
    [0x1] = "Cerca il cancello.",
    [0x2] = "Un vichingo catturato ci ha detto che nella penisola a ovest di noi vive un'alt"
        "ra tribù estremamente ricca. Hanno grandi scorte d'oro. L'accesso alla loro reg"
        "ione a ovest della grande baia è pesantemente fortificato. Non è stato possibil"
        "e ottenere dettagli più precisi.",
    [0x4] = "Diciannovesimo giorno del quarto mese del settimo anno@@@@I vichinghi sembrano "
        "estremamente forti. Dobbiamo in qualche modo entrare nella loro fortezza.@@Inte"
        "ressante: questa tribù ha anch'essa un cimitero di balene su una piccola peniso"
        "la a nord delle sue miniere d'oro. Chissà se anche loro temono gli spiriti dell"
        "e balene?",
    [0x6] = "Abbiamo trovato il cancello e lo abbiamo occupato.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@"
        "@@@@@@@",
    [0x7] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_008[50] = {
    [0x0] = "Gli esploratori mi hanno parlato di un potente nemico a ovest. Dobbiamo cercare"
        " di restare qui il più a lungo possibile. In caso di emergenza possiamo sempre "
        "fuggire a est o per mare...@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x1] = "Cerca un cancello. Considera la possibilità di costruire un porto.",
    [0x2] = "Abbiamo trovato il cancello e lo abbiamo occupato. Quando arriveremo a destinaz"
        "ione?@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x3] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_009[50] = {
    [0x0] = "Ci ritroviamo ancora una volta in un mondo fatto di cenere e lava. L'aria porta"
        " il fetore putrido dello zolfo. Tutto proviene dal vicino vulcano che riversa s"
        "ul terreno il suo contenuto immondo.@@@@I miei uomini insistono per andarsene p"
        "resto; posso solo sperare che gli dei guidino i nostri passi.@@@@@@@@@@@@@@@@@@"
        "@@",
    [0x1] = "Trova il cancello e occupalo! Considera la possibilità di costruire un porto.",
    [0x2] = "Abbiamo trovato il cancello e lo abbiamo occupato. Non restiamo qui più del nec"
        "essario.@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x3] = "Hai completato questa missione. Il prossimo Capitolo ti attende...",
};
static const char *const it_miss_010[50] = {
    [0x0] = "Diciassettesimo giorno del sesto mese del decimo anno.@@@@I romani sono davvero"
        " davanti al decimo cancello. Non sono affatto amichevoli. Forse sono l'altra fa"
        "ccia della medaglia, il fratello nemico Remo. Magari il loro cancello è quello "
        "che ci riporterà nella nostra amata Roma.@@Come dice la vecchia leggenda:@@\"Pe"
        "r il bene di Roma il fratello combatterà contro il fratello.\" Per quasi dieci "
        "anni abbiamo sognato continuamente la patria. Ora non dobbiamo arrenderci.@@@@@"
        "@@@@@@@@@@@@@",
    [0x1] = "Raduna tutte le tue forze per sfondare! Cattura il cancello!",
    [0x2] = "Ultimo giorno del decimo anno.@@Ultima pagina del diario di Ottavio.@@@@ Ce l'a"
        "bbiamo fatta. Domani torneremo a Roma esattamente dieci anni dopo essere naufra"
        "gati su quest'isola. Dieci anni in cui abbiamo viaggiato sulle orme dei nostri "
        "antenati. Dieci anni in cui abbiamo imparato che cosa rese grande Roma. Offrire"
        "mo un grande banchetto di ringraziamento agli dei e rivedremo le nostre famigli"
        "e e i nostri amici.@@Non vedo l'ora.@@@@@@@@@@@@@@@@@@@@",
    [0x3] = "Ce l'hai fatta!",
    [0x4] = "L'aria è carica di attesa e persino di un po' di riluttanza, mentre ci preparia"
        "mo a intraprendere l'ultimo e più pericoloso capitolo del lungo viaggio verso c"
        "asa. Rivedremo mai Roma? Dobbiamo radunare tutte le nostre forze perché quest'i"
        "sola sembra la nostra migliore occasione...@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@",
    [0x5] = "Fai attenzione. Non attaccare finché non sei sicuro di poter sconfiggere entram"
        "bi i nemici.",
};
static const char *const *const miss_tables[] = {it_miss_000, it_miss_001, it_miss_002, it_miss_003, it_miss_004, it_miss_005, it_miss_006, it_miss_007, it_miss_008, it_miss_009, it_miss_010};
static const uint16_t miss_counts[] = {120, 120, 120, 50, 50, 50, 50, 50, 50, 50, 50};

static const char it_keys[] =
    "Disposizione generale della tastiera:\r\n\r\nP:..........Pausa.\r\n\r\nH:.........."
    "Vai al quartier generale.\r\nB:..........Torna alla posizione iniziale.\r\n\r\nN:.."
    "........Apre la finestra dei messaggi.\r\nL:..........Mostra la mappa.\r\nM:......."
    "...Selezione principale.\r\n\r\nSPACE:......Attiva/disattiva l'ausilio alla costruz"
    "ione.\r\nC:..........Controlla le informazioni sugli edifici.\r\nX:..........Mostra"
    " lo stato degli edifici.\r\n\r\nZ:..........Zoom della finestra attuale.\r\nV:....."
    ".....Accelerazione on/off.\r\nI:..........Finestra informazioni.\r\n\r\nALT-W, ESC:"
    ".Chiude la finestra attiva.\r\nALT-Q:......Esce dal gioco.\r\n\r\nF1:.........Caric"
    "a partita.\r\nF2:.........Salva partita.\r\nF8:.........Leggimi \"Disposizione tast"
    "iera\".\r\nF9:.........Leggimi \"Novità\".\r\nF10:........Lettore CD Audio.\r\nF11:"
    "........Lettore MIDI.\r\nF12:........Finestra opzioni.\r\n\r\nTasti cursore: scorro"
    "no la mappa principale.\r\n\r\n\r\nNella finestra dei messaggi:\r\n\r\nDELETE:....."
    "elimina messaggio.\r\nG:..........Vai al luogo dell'evento.\r\n+/-:........Messaggi"
    "o successivo/precedente.\r\n\r\n\032";

static const char *const it_credit[22] = {
    [0] = "I Settlers originali sono:\r ",
    [1] = "THOMAS HÄUSER\r\n\r\n\r\n\r\nResponsabile progetto\r\n\r\nProgrammazione\r\n \r"
        "\n\032",
    [2] = "PETER OHLMANN\r\r\r\rProgrammazione\r ",
    [3] = "CHRISTOPH WERNER\r\r\r\rGrafica\r ",
    [4] = "ADAM SPRYS\r\r\r\rGrafica\r\rTest beta\r ",
    [5] = "THORSTEN KNOP\r\r\r\rIntro\r\rGrafica aggiuntiva\r\rTest beta\r ",
    [6] = "HAIKO RUTTMANN\r\r\r\rMusica ed effetti\r ",
    [7] = "JURIE HORNEMAN\r\r\r\rProgrammazione aggiuntiva\r ",
    [8] = "RAINER REBER\r\r\r\rProgrammazione aggiuntiva\r ",
    [9] = "WOLFGANG WALK\r\r\r\rManuale\r\rRegistrazione voci\r ",
    [10] = "THOMAS FRIEDMANN\r\r\r\rAssistente produzione\r\rTest beta\r ",
    [11] = "THOMAS HERTZLER\r\r\r\rProduttore\r ",
    [12] = "MICHAEL DREHER\r\r\r\rImpaginazione manuale\r ",
    [13] = "JONATHAN FAILLA\r\n\r\n\r\n\r\nNarratore\r\n \r\n\032",
    [14] = "Altri beta tester:\r\n\r\n\r\n\r\nBernhard Ewers\r\n\r\nPeter Okorn\r\n\032",
    [15] = "Ringraziamo per il sostegno morale e la preziosa collaborazione:\r\r\rErik Simo"
        "n\r\rThorsten Mutschall\r ",
    [16] = "\r\r\r\rSvenja Rickmann\r\rEsther Manga\r\rBarbara West\r ",
    [17] = "\r\r\r\rGaby Völker\r\rGünter Cohnen\r\rChristian Riese\r ",
    [18] = "Squadra UK:\r\n\r\n\r\n\r\nDavid Bayliss\r\n\r\nVikki Burgess\r\n\r\nDavid Howe"
        "\r\n\r\nDene Landucci\r\n\r\n\r\n\r\n\032",
    [19] = "Squadra USA:\r\n\r\n\r\n\r\nTerry Fleming\r\n\r\nBeth Rodgers\r\n\r\nBrian Walt"
        "er\r\n\032",
    [20] = "\r\n\r\n\r\n\r\nSettlers II\r\n\r\n\r\n\r\n                  Fine ...\r\n \r\n"
        "\032",
    [21] = " ",
};

static const char *const it_help0[32] = {
    [0] = "Un taglialegna rifornisce la segheria di tronchi. Un guardaboschi può ripiantar"
        "e la foresta esaurita.\r\n\032\r\n",
    [1] = "Nel suo raggio d'azione il guardaboschi garantisce la sopravvivenza della fores"
        "ta. Pianta tutti i tipi di alberi.\r\n\032",
    [2] = "Lo scalpellino lavora la pietra vicino alla sua cava ricavandone blocchi. Servo"
        "no soprattutto per costruire case e come munizioni per le catapulte.\r\n\032\r"
        "\n",
    [3] = "Il pescatore si occupa di trovare acque ricche di pesci. I suoi pesci sfamano m"
        "olti minatori.\r\n\032",
    [4] = "La carne procurata dal cacciatore serve a sfamare i minatori.\r\n\032\r\n",
    [5] = "Il carpentiere trasforma i tronchi del taglialegna in tavole su misura. Queste "
        "costituiscono la base per costruire case e navi.\r\n\032",
    [6] = "Il contadino semina e raccoglie il grano nei campi circostanti. Il mulino a ven"
        "to lavora poi il grano raccolto per farne farina o lo usa per nutrire i maiali."
        "\r\n\032\r\n",
    [7] = "Per allevare maiali servono grano e acqua. La carne così ottenuta può poi esser"
        "e lavorata da un macellaio.\r\n\032",
    [8] = "Gli asini da soma allevati qui servono a trasportare le tue merci in modo più e"
        "fficiente. Si nutrono di acqua e grano.\r\n\032\r\n",
    [9] = "Il macellaio trasforma il bestiame consegnato in nutriente prosciutto con cui s"
        "famare i tuoi minatori.\r\n\032\r\n",
    [10] = "Il grano viene macinato nel mulino a vento. La farina del mulino viene poi usat"
        "a nella panetteria per cuocere il pane.\r\n\032\r\n",
    [11] = "La farina prodotta nel mulino a vento può essere unita all'acqua nella panetter"
        "ia per fare pane appena sfornato. Il preferito dei tuoi minatori!\r\n\032\r\n",
    [12] = "Il minerale di ferro grezzo viene fuso nelle fonderie di ferro con l'aiuto di c"
        "arbone e ferro grezzo. Il ferro lavorato serve poi a fabbricare armi (nell'arme"
        "ria) e strumenti (nell'officina dei metalli).\r\n\032\r\n",
    [13] = "I moltissimi strumenti che servono ai tuoi lavoratori vengono fabbricati nell'o"
        "fficina dei metalli. Per farlo servono tavole e ferro.\r\n\032",
    [14] = "L'armeria produce spade e solidi scudi. Questa attrezzatura è indispensabile pe"
        "r i tuoi soldati.\r\n\032\r\n",
    [15] = "La zecca si occupa di produrre preziose monete d'oro. Questi oggetti di valore "
        "si ottengono usando carbone e oro.\r\n\032\r\n",
    [16] = "In un cantiere navale si possono costruire piccole barche a remi e grandi navi "
        "mercantili. Le tavole necessarie vengono lavorate con maestria dai carpentieri "
        "navali.\r\n\032",
    [17] = "Il birraio produce ottima birra da grano e acqua. Questa bevanda serve a infond"
        "ere coraggio ai soldati.\r\n\032",
    [18] = "Una miniera d'oro ti permette di cercare preziosi giacimenti d'oro. Per farlo b"
        "isogna assicurarsi che i minatori abbiano cibo in abbondanza.\r\n\032\r\n",
    [19] = "Nel profondo delle montagne i minatori scavano minerale di ferro. Per questo du"
        "ro lavoro hanno chiaramente bisogno di molto cibo.\r\n\032\r\n",
    [20] = "L'estrazione del carbone alimenta l'officina dei metalli e la fucina. Questo du"
        "ro lavoro richiede un adeguato rifornimento di cibo.\r\n\032",
    [21] = "L'estrazione della pietra in una miniera di granito garantisce la fornitura di "
        "pietra per costruire. Però anche una miniera di granito deve sfamare i suoi lav"
        "oratori.\r\n\032\r\n",
    [22] = "Il magazzino può aiutare a ridurre i lunghi tragitti di trasporto ed è adatto a"
        "llo stoccaggio temporaneo di merci e abitanti. Puoi prelevare determinate merci"
        " dal magazzino quando serve. In alternativa, puoi disattivare la funzione di st"
        "occaggio. Per farlo scegli prima l'icona corrispondente e poi il simbolo della "
        "merce o del lavoro desiderato.\r\n\032\r\n",
    [23] = "Le navi possono essere caricate e scaricate solo in un porto. Qui si possono an"
        "che preparare le spedizioni. Puoi prelevare determinate merci dal magazzino qua"
        "ndo serve. In alternativa, puoi disattivare la funzione di stoccaggio. Per farl"
        "o scegli prima l'icona corrispondente e poi il simbolo della merce o del lavoro"
        " desiderato.\r\n\032\r\n",
    [24] = "Il quartier generale è il centro del tuo regno. Il grande spazio di stoccaggio "
        "disponibile permette di conservare qui in sicurezza moltissime cose. Puoi prele"
        "vare determinate merci dal quartier generale quando serve o interromperne lo st"
        "occaggio. Per farlo scegli prima l'icona corrispondente e poi il simbolo della "
        "merce o del lavoro desiderato. Nella terza pagina puoi regolare il numero di so"
        "ldati di riserva incaricati di sorvegliare il quartier generale. Sono indicati "
        "due valori: il primo il numero attuale di uomini, il secondo il numero desidera"
        "to.\r\n\032\r\n",
    [25] = "La caserma è una capanna molto piccola che i tuoi soldati possono usare come al"
        "loggio. Con il pulsante della moneta d'oro puoi interrompere la consegna di mon"
        "ete d'oro ai soldati di stanza qui. Però senza monete d'oro i soldati qui non p"
        "ossono addestrarsi e migliorare le proprie abilità.\r\n\032\r\n",
    [26] = "Il corpo di guardia è un alloggio confortevole per i militari, protetto anche d"
        "a solide mura di pietra. Con il pulsante della moneta d'oro puoi interrompere l"
        "a consegna di monete d'oro ai soldati di stanza qui. Però senza monete d'oro i "
        "soldati qui non possono addestrarsi e migliorare le proprie abilità.\r\n\032\r"
        "\n",
    [27] = "La torre di guardia, con la sua grande capacità, è la più adatta a ospitare mol"
        "ti dei tuoi soldati. Con il pulsante della moneta d'oro puoi interrompere la co"
        "nsegna di monete d'oro ai soldati di stanza qui. Però senza monete d'oro i sold"
        "ati qui non possono addestrarsi e migliorare le proprie abilità.\r\n\032\r\n",
    [28] = "Le capacità difensive e le dimensioni della fortezza sono impareggiabili. Quest"
        "a roccaforte garantisce la protezione di altri preziosi edifici e merci. Con il"
        " pulsante della moneta d'oro puoi interrompere la consegna di monete d'oro ai s"
        "oldati di stanza qui. Però senza monete d'oro i soldati qui non possono addestr"
        "arsi e migliorare le proprie abilità.\r\n\032\r\n",
    [29] = "Dalla torre di avvistamento puoi vedere lontano in terre prima inesplorate.\r\n"
        "\032\r\n",
    [30] = "Un pozzo fornisce acqua alla panetteria, al birrificio, all'allevamento di asin"
        "i e all'allevamento di maiali.\r\n\032",
    [31] = "Grazie alla sua immensa forza, la catapulta è un'arma efficace contro gli edifi"
        "ci militari nemici.\r\n\032",
};

static const char *const it_help1[11] = {
    [0] = "Questa è la finestra delle opzioni militari.\r\n\032",
    [1] = "La finestra delle statistiche merci permette di controllare le quantità delle t"
        "ue merci. Cliccando con il tasto sinistro del mouse puoi attivare o disattivare"
        " la visualizzazione delle singole merci. Queste possono essere mostrate su quat"
        "tro diversi periodi di tempo. Per eliminare tutte le visualizzazioni clicca sul"
        " pulsante del cestino.\r\n\032\r\n",
    [2] = "Qui puoi regolare tutte le questioni militari. Il valore superiore corrisponde "
        "al tasso di reclutamento del tuo esercito. Più è alto, più abitanti vengono arr"
        "uolati come soldati. Sotto c'è l'impostazione per proteggere le tue capanne. Se"
        " questo valore è al massimo, le tue capanne sono difese dall'unità più forte. P"
        "er aumentare il numero di attaccanti che escono dalle tue capanne a ogni attacc"
        "o scegli l'impostazione successiva. Il numero di difensori che respingono il ne"
        "mico in caso di attacco è mostrato dal quarto valore. Gli ultimi tre valori cor"
        "rispondono all'occupazione delle tue capanne all'interno, al centro del paese e"
        " ai confini.\r\n\032",
    [3] = "Questa finestra permette un confronto diretto con i nemici. Fattori come la ric"
        "chezza, l'area territoriale, gli abitanti ecc. di tutte le fazioni possono esse"
        "re confrontati. Questi dati possono essere mostrati su quattro diversi periodi "
        "di tempo.\r\n\032",
    [4] = "Il registro navi contiene tutte le navi della tua flotta. Qui puoi controllare "
        "il carico e la destinazione delle singole navi. Anche le navi in spedizione ven"
        "gono gestite da qui.\r\n\032",
    [5] = "Queste impostazioni controllano la produzione di strumenti della tua officina d"
        "ei metalli. Più alto è il valore, maggiore è la probabilità che questo strument"
        "o venga prodotto.\r\n\032",
    [6] = "Qui si può impostare la priorità delle merci per i singoli edifici. Più alto è "
        "il valore, più rapidamente le merci richieste vengono consegnate all'edificio i"
        "nteressato.\r\n\032",
    [7] = "Tutti i messaggi importanti vengono raccolti in questa finestra e ordinati in g"
        "ruppi. Se questa finestra non è aperta, il simbolo della colomba in fondo allo "
        "schermo indica l'arrivo di un nuovo messaggio.\r\n\032",
    [8] = "La finestra delle statistiche degli edifici dà un'idea del numero di edifici ch"
        "e possiedi, per tipo. Il numero a sinistra è il totale di questo tipo di edific"
        "io completato, quello a destra mostra quanti sono attualmente in costruzione.\r"
        "\n\032\r\n",
    [9] = "Qui si può determinare la priorità di trasporto di un tipo di merce. Più alta è"
        " la priorità di un elemento nella lista, più rapidamente viene trasportato dagl"
        "i aiutanti.\r\n\032\r\n",
    [10] = "Qui troverai una lista di tutte le tue scorte di merci e di tutti gli abitanti "
        "del tuo regno.\r\n\032",
};

static uint8_t *encode_text(const char *s, size_t *len)
{
    uint8_t *out = malloc(strlen(s) + 1);
    if (!out)
        return NULL;
    size_t n = 0;
    const uint8_t *p = (const uint8_t *)s;
    while (*p) {
        uint32_t code = *p++;
        int more = code >= 0xf0 ? 3 : code >= 0xe0 ? 2 : code >= 0xc0 ? 1 : 0;
        if (more)
            code &= 0x3f >> more;
        for (; more > 0 && (*p & 0xc0) == 0x80; more--)
            code = code << 6 | (*p++ & 0x3f);
        out[n++] = dos_cp437_code(code);
    }
    out[n] = 0;
    *len = n;
    return out;
}

static bool build_raw(const char *s, uint8_t **data, size_t *size)
{
    size_t len;
    uint8_t *out = encode_text(s, &len);
    if (!out)
        return false;
    *data = out;
    *size = len;
    return true;
}

/* The game's text files start with E7 FD, a 16-bit count, version 1, the
 * 32-bit size after the header and count 32-bit offsets from byte 10. */
static bool build_indexed(const char *const *table, uint16_t count,
                          uint8_t **data, size_t *size)
{
    uint32_t *offsets = calloc(count, sizeof *offsets);
    if (!offsets)
        return false;
    size_t total = 0;
    for (int i = 0; i < count; i++) {
        if (!table[i] || !table[i][0])
            continue;
        size_t len;
        uint8_t *enc = encode_text(table[i], &len);
        if (!enc) {
            free(offsets);
            return false;
        }
        free(enc);
        offsets[i] = (uint32_t)((size_t)count * 4 + total);
        total += len + 1;
    }
    size_t file_len = 10 + (size_t)count * 4 + total;
    uint8_t *out = calloc(1, file_len);
    if (!out) {
        free(offsets);
        return false;
    }
    out[0] = 0xe7;
    out[1] = 0xfd;
    out[2] = (uint8_t)(count & 0xff);
    out[3] = (uint8_t)(count >> 8);
    out[4] = 1;
    uint32_t body = (uint32_t)(file_len - 10);
    for (int i = 0; i < 4; i++)
        out[6 + i] = (uint8_t)(body >> (8 * i));
    for (int i = 0; i < count; i++)
        for (int j = 0; j < 4; j++)
            out[10 + 4 * i + j] = (uint8_t)(offsets[i] >> (8 * j));
    uint8_t *dst = out + 10 + (size_t)count * 4;
    for (int i = 0; i < count; i++) {
        if (!table[i] || !table[i][0])
            continue;
        size_t len;
        uint8_t *enc = encode_text(table[i], &len);
        if (!enc) {
            free(out);
            free(offsets);
            return false;
        }
        memcpy(dst, enc, len + 1);
        dst += len + 1;
        free(enc);
    }
    free(offsets);
    *data = out;
    *size = file_len;
    return true;
}

static void normalize(const char *path, char *out, size_t outsz)
{
    while (*path == '\\' || *path == '/')
        path++;
    if (path[0] && path[1] == ':')
        path += 2;
    while (*path == '\\' || *path == '/')
        path++;
    if (!strncasecmp(path, ".\\", 2) || !strncasecmp(path, "./", 2))
        path += 2;
    else if (!strncasecmp(path, "S2\\", 3) || !strncasecmp(path, "S2/", 3))
        path += 3;
    size_t n = 0;
    for (; *path && n + 1 < outsz; path++)
        out[n++] = *path == '/' ? '\\' : *path;
    out[n] = 0;
}

static bool is_ext(const char *s)
{
    return !strcasecmp(s, ".ENG") || !strcasecmp(s, ".GER");
}

static bool is_file(const char *path, const char *base)
{
    size_t n = strlen(base);
    return !strncasecmp(path, base, n) && is_ext(path + n);
}

static bool parse_num(const char *s, int digits, int *value)
{
    int v = 0;
    for (int i = 0; i < digits; i++) {
        if (s[i] < '0' || s[i] > '9')
            return false;
        v = v * 10 + (s[i] - '0');
    }
    *value = v;
    return true;
}

bool game_it_open(const char *dos_path, uint8_t **data, size_t *size)
{
    if (settings_get("ui_language", -1) != 2)
        return false;
    char path[128];
    normalize(dos_path, path, sizeof path);
    if (is_file(path, "DATA\\TXT\\ONGAME"))
        return build_indexed(it_ongame, 600, data, size);
    if (is_file(path, "DATA\\TXT\\NAMES"))
        return build_indexed(it_names, 300, data, size);
    static const char miss_base[] = "DATA\\TXT\\MISS_";
    if (!strncasecmp(path, miss_base, sizeof miss_base - 1)) {
        const char *d = path + sizeof miss_base - 1;
        int n;
        if (parse_num(d, 3, &n) && is_ext(d + 3) && n < 11)
            return build_indexed(miss_tables[n], miss_counts[n], data, size);
        return false;
    }
    if (is_file(path, "DATA\\TXT2\\KEYS"))
        return build_raw(it_keys, data, size);
    static const char credit_base[] = "DATA\\TXT2\\CREDIT";
    if (!strncasecmp(path, credit_base, sizeof credit_base - 1)) {
        const char *d = path + sizeof credit_base - 1;
        int n;
        if (parse_num(d, 2, &n) && is_ext(d + 2) && n < 22)
            return build_raw(it_credit[n], data, size);
        return false;
    }
    static const char help_base[] = "DATA\\ONLINE\\HELP";
    if (!strncasecmp(path, help_base, sizeof help_base - 1)) {
        const char *d = path + sizeof help_base - 1;
        int n;
        if (parse_num(d, 4, &n) && is_ext(d + 4)) {
            if (n < 32)
                return build_raw(it_help0[n], data, size);
            if (n >= 1000 && n < 1011)
                return build_raw(it_help1[n - 1000], data, size);
        }
    }
    return false;
}

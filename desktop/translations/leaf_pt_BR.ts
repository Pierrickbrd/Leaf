<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="pt_BR" sourcelanguage="fr">
<context>
    <name>Main</name>
    <message>
        <source>Leaf</source>
        <translation>Leaf</translation>
    </message>
</context>
<context>
    <name>Words</name>
    <message>
        <source>tome</source>
        <extracomment>The word « tome » on its own, lowercase. A volume&apos;s name that already contains this word is shown as it is, instead of being introduced by it a second time.
----------
Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …</extracomment>
        <translation>volume</translation>
    </message>
    <message>
        <source>Tome %1</source>
        <extracomment>A volume named by its number, lowercase, inside a sentence: « tome 2 ». %1 is the number or the name the files gave it.
----------
A volume named by its number: « Tome 13 ». %1 is the number.
----------
Words::missingVolumes() — « Tome 7 », « Tomes 7, 9, 12, 18 » — commas to the end and no « et »: this is a list of identifiers, not a sentence, and « 7, 9, 12, 21, 24 et 30 » is a preciosity on a series with holes in it.
----------
Words::chaptersWindowTitle() — Title of the window that edits the chapters of a volume, when the volume is named by its number: « Chapitres du tome 2 ». %1 is the volume, in lowercase.</extracomment>
        <translation>Volume %1</translation>
    </message>
    <message>
        <source>tome %1</source>
        <extracomment>Words::arcRange() — What an arc or a reading step covers when it is one volume or one chapter: « tome 7 » or « chapitre 98 ». %1 is the number.</extracomment>
        <translation>volume %1</translation>
    </message>
    <message>
        <source>Chapitre %1</source>
        <extracomment>A chapter named by its number, « Chapitre 98 »; %1 is the number.
----------
Words::chapterNamed() — A chapter named by its number, as a tile&apos;s caption: « Chapitre 98 ». %1 is the number.</extracomment>
        <translation>Capítulo %1</translation>
    </message>
    <message>
        <source>T%1</source>
        <extracomment>A volume named by its number, short, in the narrowest lines: « T13 ». %1 is the number.</extracomment>
        <translation>V%1</translation>
    </message>
    <message>
        <source>Page %1/%2</source>
        <extracomment>Where the reader stands in a volume, in the line under a series&apos; name: « Page 12/187 ». %1 is the page, %2 the number of pages.</extracomment>
        <translation>Página %1/%2</translation>
    </message>
    <message>
        <source>%1&#xa0;: %2</source>
        <extracomment>Words::chapterName() — A chapter named by its label and its title: « Chap. 13 : Le réveil ». %1 is the label, %2 the title.
----------
Words::labelled() — A label, a colon and its value, with a non-breaking space before the colon: « Dernier scan : 12 mars 2026 ». %1 is the label, %2 the value.
----------
Words::volumeCredits() — One line of the credits of a volume: « Scénario : A, B ». %1 is the role, %2 the names of the people.
----------
Words::creditsLine() — One line of the credits of a series in the checking frame: « Scénario : A, B ». %1 is the role, %2 the names of the people.</extracomment>
        <translation>%1: %2</translation>
    </message>
    <message numerus="yes">
        <source>%n album(s)</source>
        <extracomment>What a series holds, under its tile: a count of the albums of a comic (BD). Words::volumes() — &quot;21 tomes&quot;, &quot;7 albums&quot;, &quot;1 tome&quot;. A BD comes in albums and everything else in volumes — which is a fact about the medium, so it is read from the medium and not from the shelf.
----------
Words::counted() — A count of the albums of a BD: « 28 albums ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n álbum</numerusform>
            <numerusform>%n álbuns</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s)</source>
        <extracomment>What a series holds, under its tile: a count of its volumes (manga, books, anything that is not a BD).
----------
Words::counted() — A count of volumes: « 12 tomes ». %n is the number.
----------
Words::seriesHolds() — A series in a list: « 2 éditions · 76 tomes · 1,2 Gio ».
----------
Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.</extracomment>
        <translation>
            <numerusform>%n volume</numerusform>
            <numerusform>%n volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n chapitre(s)</source>
        <extracomment>Words::holdings() — What a series holds, under its tile: « 12 tomes », or « 120 chapitres » when it holds no volume and files that are all chapters — a webtoon is downloaded as chapters and read « 0 tome » for as long as the line counted volumes only. %n is the number of chapters.
----------
Words::counted() — A count of chapters: « 120 chapitres ». %n is the number.
----------
Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
----------
Words::seriesHolds() — A series of chapters in a list: « 2 éditions · 120 chapitres · 1,2 Gio ».
----------
Words::weights() — « 29 albums · 5 arcs · Tout public · Gauche à droite » — what it weighs. The count of volumes follows the medium, so a BD is counted in albums; the rest is left out when it is not recorded.
----------
Words::chaptersCount() — « 12 chapitres · 188 pages » — beside the title of a volume&apos;s chapters window; the pages left out when the file was not counted (-1).</extracomment>
        <translation>
            <numerusform>%n capítulo</numerusform>
            <numerusform>%n capítulos</numerusform>
        </translation>
    </message>
    <message>
        <source>Non lues</source>
        <extracomment>A filter pill over the series, the first of three: nothing in it has been read. Words::readStatus() — The pills, left to right: « Non lues », « En cours », « Terminées ».</extracomment>
        <translation>Não lidas</translation>
    </message>
    <message>
        <source>En cours</source>
        <extracomment>A filter pill over the series, the second of three: started and not finished. Words::readStatus() — The pills, left to right: « Non lues », « En cours », « Terminées ».</extracomment>
        <translation>Em leitura</translation>
    </message>
    <message>
        <source>Terminées</source>
        <extracomment>A filter pill over the series, the third of three: read to the end. Words::readStatus() — The pills, left to right: « Non lues », « En cours », « Terminées ».</extracomment>
        <translation>Lidas</translation>
    </message>
    <message>
        <source>Manga</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Mangá</translation>
    </message>
    <message>
        <source>BD</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>BD</translation>
    </message>
    <message>
        <source>Comics</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Comics</translation>
    </message>
    <message>
        <source>Manhwa</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Manhwa</translation>
    </message>
    <message>
        <source>Manhua</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Manhua</translation>
    </message>
    <message>
        <source>Webtoon</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Webtoon</translation>
    </message>
    <message>
        <source>Autre</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Outro</translation>
    </message>
    <message>
        <source>Tout effacer</source>
        <extracomment>Words::clearEveryFilter() — « Tout effacer » — the one command of the filter panel&apos;s heading, and the only way out of a selection spread across eight axes that a reader has lost track of.</extracomment>
        <translation>Limpar tudo</translation>
    </message>
    <message>
        <source>Rien à filtrer ici&#xa0;: tout ce que vous avez porte les mêmes réponses.</source>
        <extracomment>Words::nothingToFilter() — What the panel says when the library gives it nothing to narrow by: six series all unread and all manga leave no axis that cuts anything, and an empty panel with no sentence in it reads as a panel that failed to load.</extracomment>
        <translation>Nada a filtrar aqui: tudo o que você tem dá as mesmas respostas.</translation>
    </message>
    <message>
        <source>Votre étagère est vide</source>
        <extracomment>Words::emptyShelfHeadline() — What an empty shelf says, headline then sentence. The shelf of a library with nothing in it drew a bar, a row of pills and four hundred and fifty pixels of bare paper in the audit of 23/10/2026: not one word to tell an empty library from a …</extracomment>
        <translation>Sua estante está vazia</translation>
    </message>
    <message>
        <source>Cette bibliothèque ne contient encore aucune série. Importez des fichiers, ou lancez un scan dans les réglages s’ils sont déjà dans son dossier.</source>
        <extracomment>Words::emptyShelf()</extracomment>
        <translation>Esta biblioteca ainda não tem nenhuma série. Importe arquivos ou inicie uma varredura nas configurações, se eles já estiverem na pasta da biblioteca.</translation>
    </message>
    <message>
        <source>Aucune série ne correspond</source>
        <extracomment>Words::nothingLeftHeadline() — What a shelf emptied by its own filters says — not the same thing as a library with nothing in it, and a reader told « vide » would go looking for the files.</extracomment>
        <translation>Nenhuma série corresponde</translation>
    </message>
    <message>
        <source>Les filtres choisis ne laissent aucune série. Retirez-en un, ou effacez-les tous.</source>
        <extracomment>Words::nothingLeft()</extracomment>
        <translation>Os filtros escolhidos não deixam nenhuma série. Remova um deles ou limpe todos.</translation>
    </message>
    <message>
        <source>L’étagère n’a pas pu s’afficher</source>
        <extracomment>Words::shelfTroubleHeadline() — The headline over what went wrong when the shelf could not fill, said above the trouble itself: the trouble names the cause, this names what it cost.</extracomment>
        <translation>Não foi possível exibir a estante</translation>
    </message>
    <message>
        <source>Chercher dans %1…</source>
        <extracomment>Words::searchWithin() — « Chercher dans Auteur… » — the field that narrows one long axis, named after the axis so that nobody mistakes it for the one that asks the server a question.</extracomment>
        <translation>Buscar em %1…</translation>
    </message>
    <message>
        <source>Aucune valeur ne porte ce nom.</source>
        <extracomment>Words::noValueByThatName() — What one axis says when its own field matches none of its values.</extracomment>
        <translation>Nenhum valor tem esse nome.</translation>
    </message>
    <message>
        <source>Connexion</source>
        <extracomment>Words::theServer() — The three things the settings screen says, in the order it says them.</extracomment>
        <translation>Conexão</translation>
    </message>
    <message>
        <source>La clé</source>
        <extracomment>Words::theKey()</extracomment>
        <translation>A chave</translation>
    </message>
    <message>
        <source>Le scan</source>
        <extracomment>Words::theScan()</extracomment>
        <translation>A varredura</translation>
    </message>
    <message>
        <source>Apparence</source>
        <extracomment>Words::appearance()</extracomment>
        <translation>Aparência</translation>
    </message>
    <message>
        <source>Lecteur</source>
        <extracomment>Words::readerDefaults() — The card of the reader&apos;s own habits — layout, fit, backdrop, motion — as the general settings hold them: what a volume opens with, before it is changed from inside the reader.
----------
Words::destination() — The screen&apos;s own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.</extracomment>
        <translation>Leitor</translation>
    </message>
    <message>
        <source>Clair</source>
        <extracomment>Words::appearanceChoice()</extracomment>
        <translation>Claro</translation>
    </message>
    <message>
        <source>Sombre</source>
        <extracomment>Words::appearanceChoice()</extracomment>
        <translation>Escuro</translation>
    </message>
    <message>
        <source>Système</source>
        <extracomment>Words::appearanceChoice()
----------
Words::aboutFact()</extracomment>
        <translation>Sistema</translation>
    </message>
    <message>
        <source>Bibliothèque connectée</source>
        <extracomment>Words::connected() — « Bibliothèque connectée », « Pas de connexion ». What a reader needs of a server: not its address, not its version — whether their books are there.</extracomment>
        <translation>Biblioteca conectada</translation>
    </message>
    <message>
        <source>Pas de connexion</source>
        <translation>Sem conexão</translation>
    </message>
    <message>
        <source>Retour</source>
        <extracomment>Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
----------
Words::back() — Back out of a sheet, without the destination `goBack` and `backTo` would name.</extracomment>
        <translation>Voltar</translation>
    </message>
    <message>
        <source>Retour à l’étagère</source>
        <extracomment>Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.</extracomment>
        <translation>Voltar à estante</translation>
    </message>
    <message>
        <source>Retour à la série</source>
        <extracomment>Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.</extracomment>
        <translation>Voltar à série</translation>
    </message>
    <message>
        <source>Retour au lecteur</source>
        <extracomment>Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.</extracomment>
        <translation>Voltar ao leitor</translation>
    </message>
    <message>
        <source>Retour à la santé</source>
        <extracomment>Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.</extracomment>
        <translation>Voltar à saúde</translation>
    </message>
    <message>
        <source>Retour aux réglages</source>
        <extracomment>Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.</extracomment>
        <translation>Voltar às configurações</translation>
    </message>
    <message>
        <source>Ce qu’il a trouvé</source>
        <extracomment>Words::whatItFound() — « Ce qu’il a trouvé » — the card beside the scan, which is what the scan is for.</extracomment>
        <translation>O que ela encontrou</translation>
    </message>
    <message>
        <source>Général</source>
        <extracomment>Words::generalSettings() — Its sections, behind the same pills the search scopes use. Two today; the reader&apos;s own preferences will be a third, and adding one is adding a line here.</extracomment>
        <translation>Geral</translation>
    </message>
    <message>
        <source>Bibliothèque</source>
        <extracomment>Words::librarySettings()
----------
Words::heldSide() — « Bibliothèque » and « Apport », the two sides of a comparison, and its row labels.</extracomment>
        <translation>Biblioteca</translation>
    </message>
    <message>
        <source>Dans l’environnement</source>
        <extracomment>Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.</extracomment>
        <translation>No ambiente</translation>
    </message>
    <message>
        <source>Dans le trousseau de la session</source>
        <extracomment>Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.</extracomment>
        <translation>No chaveiro da sessão</translation>
    </message>
    <message>
        <source>Dans un fichier protégé</source>
        <extracomment>Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.</extracomment>
        <translation>Em um arquivo protegido</translation>
    </message>
    <message>
        <source>Introuvable</source>
        <extracomment>Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.</extracomment>
        <translation>Não encontrada</translation>
    </message>
    <message>
        <source>En cours…</source>
        <extracomment>Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.</extracomment>
        <translation>Em andamento…</translation>
    </message>
    <message>
        <source>Terminé</source>
        <extracomment>Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.
----------
Words::endingUnnumbered() — The end card&apos;s first line for a file that has no number: « Terminé ».</extracomment>
        <translation>Concluída</translation>
    </message>
    <message>
        <source>À l’arrêt</source>
        <extracomment>Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.</extracomment>
        <translation>Parada</translation>
    </message>
    <message>
        <source>Inconnu</source>
        <extracomment>Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.</extracomment>
        <translation>Desconhecido</translation>
    </message>
    <message>
        <source>Dans un état que Leaf ne connaît pas</source>
        <extracomment>Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.</extracomment>
        <translation>Em um estado que o Leaf não conhece</translation>
    </message>
    <message>
        <source>Lancer un scan</source>
        <extracomment>Words::startAScan()</extracomment>
        <translation>Iniciar varredura</translation>
    </message>
    <message>
        <source>Cache</source>
        <extracomment>Words::theCache()</extracomment>
        <translation>Cache</translation>
    </message>
    <message>
        <source>Exporter ma lecture</source>
        <extracomment>Words::exportReading()</extracomment>
        <translation>Exportar minha leitura</translation>
    </message>
    <message>
        <source>Enregistre en un fichier JSON les séries que ce profil peut voir, leurs tomes et où il en est dans chacun. Ni chemins, ni clés, ni autres profils.</source>
        <extracomment>Words::exportExplained()</extracomment>
        <translation>Salva em um arquivo JSON as séries que este perfil pode ver, os volumes delas e em que ponto você está em cada um. Sem caminhos, sem chaves, sem outros perfis.</translation>
    </message>
    <message>
        <source>Export enregistré&#xa0;: %1</source>
        <extracomment>Words::readingExported() — « Export enregistré : /chemin/leaf-lecture.json »</extracomment>
        <translation>Exportação salva: %1</translation>
    </message>
    <message>
        <source>Vider le cache</source>
        <extracomment>Words::purgeTheCache()</extracomment>
        <translation>Limpar o cache</translation>
    </message>
    <message>
        <source>Supprime les couvertures et les pages redimensionnées que le serveur garde sur son disque. Rien de la bibliothèque ni des lectures n’est touché&#xa0;: les images sont recalculées à la demande, un peu plus lentement la première fois.</source>
        <extracomment>Words::purgeExplained()</extracomment>
        <translation>Apaga as capas e as páginas redimensionadas que o servidor guarda no disco. Nada da biblioteca nem das leituras é afetado: as imagens são recalculadas sob demanda, um pouco mais devagar na primeira vez.</translation>
    </message>
    <message>
        <source>Le cache était déjà vide.</source>
        <extracomment>Words::cachePurged() — « Cache vidé : 12 fichiers, 3,4 Mio. », or that there was nothing to empty.</extracomment>
        <translation>O cache já estava vazio.</translation>
    </message>
    <message>
        <source>Cache vidé&#xa0;: 1 fichier, %1.</source>
        <extracomment>Words::cachePurged() — « Cache vidé : 12 fichiers, 3,4 Mio. », or that there was nothing to empty.</extracomment>
        <translation>Cache limpo: 1 arquivo, %1.</translation>
    </message>
    <message>
        <source>Cache vidé&#xa0;: %1 fichiers, %2.</source>
        <extracomment>Words::cachePurged() — « Cache vidé : 12 fichiers, 3,4 Mio. », or that there was nothing to empty.</extracomment>
        <translation>Cache limpo: %1 arquivos, %2.</translation>
    </message>
    <message numerus="yes">
        <source>%n seconde(s)</source>
        <extracomment>A wait whose length the server did not say: « Attendez un instant. »</extracomment>
        <translation>
            <numerusform>%n segundo</numerusform>
            <numerusform>%n segundos</numerusform>
        </translation>
    </message>
    <message>
        <source>un instant</source>
        <translation>um instante</translation>
    </message>
    <message>
        <source>%1ᵉʳ</source>
        <extracomment>The first, as an ordinal number: « 1ᵉʳ ». %1 is 1. Used for « le 1ᵉʳ en cours ».</extracomment>
        <translation>%1º</translation>
    </message>
    <message>
        <source>%1ᵉ</source>
        <extracomment>Any ordinal number from the second on: « 5ᵉ ». %1 is the number.</extracomment>
        <translation>%1º</translation>
    </message>
    <message numerus="yes">
        <source>%n univers</source>
        <extracomment>Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
----------
Words::apportSummary() — « 1 univers · 2 séries · 42 fichiers · JSON Leaf ». No universe is not « 0 univers ».
----------
Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.
----------
Words::rootSummary() — « 1 univers · 5 séries · 2 archives à sa racine » — what an universe holds, in the line under its title: how many universes are dropped. %n is the number.
----------
Words::ordersSummary() — « 1 univers · 5 séries · universe.json et 2 ordres de lecture » — the line under the title when a universe of the drop declares its reading orders.</extracomment>
        <translation>
            <numerusform>%n universo</numerusform>
            <numerusform>%n universos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n série(s)</source>
        <extracomment>Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
----------
Words::libraryHolds() — How many series the library holds, in the settings: « 12 séries ». %n is the number.
----------
Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card&apos;s own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …
----------
Words::seriesCount()
----------
Words::exportOfSeveral() — « 3 séries » — the name of an export of a selection, which has none of its own.
----------
Words::orderLine() — « 5 séries · 7 étapes, dont 3 recopiées » — the line under an order. `flat` is what it reads once its inclusions are read in place; `copied` is the steps that are not its own to write: read from an included order when it `includes` one (« …
----------
Words::apportSummary() — « 1 univers · 2 séries · 42 fichiers · JSON Leaf ». No universe is not « 0 univers ».
----------
Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.
----------
Words::rootSummary() — The series dropped, in the same line. %n is the number.
----------
Words::ordersSummary() — « 1 univers · 5 séries · universe.json et 2 ordres de lecture » — the line under the title when a universe of the drop declares its reading orders.</extracomment>
        <translation>
            <numerusform>%n série</numerusform>
            <numerusform>%n séries</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n reprise(s) de lecture conservée(s)</source>
        <extracomment>Words::placesCarried() — « 42 reprises de lecture conservées » — how many reading positions the scan carried over to the volumes it identified. %n is the number.</extracomment>
        <translation>
            <numerusform>%n ponto de leitura mantido</numerusform>
            <numerusform>%n pontos de leitura mantidos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n perdue(s)</source>
        <extracomment>Words::placesCarried() — « 42 reprises de lecture conservées · 1 perdue » — said only when a scan had any to carry, which is the one after a library stops being identified by its folder names. A line of two zeroes on every other scan teaches a reader to stop …</extracomment>
        <translation>
            <numerusform>%n perdido</numerusform>
            <numerusform>%n perdidos</numerusform>
        </translation>
    </message>
    <message>
        <source>N’a pas pu être lu</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>Não foi possível ler</translation>
    </message>
    <message>
        <source>Rien de déclaré</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>Nada declarado</translation>
    </message>
    <message>
        <source>Lu, puis écarté</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>Lido e descartado</translation>
    </message>
    <message>
        <source>Dit deux choses à la fois</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>Diz duas coisas ao mesmo tempo</translation>
    </message>
    <message>
        <source>L’identité ne correspond pas au dossier</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>A identidade não corresponde à pasta</translation>
    </message>
    <message>
        <source>Ne dit rien de soi</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>Não diz nada sobre si</translation>
    </message>
    <message>
        <source>Deux fois le même numéro</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>O mesmo número duas vezes</translation>
    </message>
    <message>
        <source>Deux fois le même nom de page</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>O mesmo nome de página duas vezes</translation>
    </message>
    <message>
        <source>Arcs déduits, donc par tome</source>
        <extracomment>Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.</extracomment>
        <translation>Arcos deduzidos, portanto por volume</translation>
    </message>
    <message numerus="yes">
        <source>%n chapitre(s) sans page de départ</source>
        <extracomment>Words::withoutStartPage() — « 3 chapitres sans page de départ » — chapters of the scan whose file does not say on which page they start. %n is the number.</extracomment>
        <translation>
            <numerusform>%n capítulo sem página inicial</numerusform>
            <numerusform>%n capítulos sem página inicial</numerusform>
        </translation>
    </message>
    <message>
        <source>Le scan a échoué&#xa0;: %1</source>
        <extracomment>Words::scanFailed()</extracomment>
        <translation>A varredura falhou: %1</translation>
    </message>
    <message>
        <source>Dernières notifications</source>
        <extracomment>Words::notificationHistory() — « Dernières notifications » and what it says before there is one: the list of what the bubbles said lately, in the notifications tab.</extracomment>
        <translation>Últimas notificações</translation>
    </message>
    <message>
        <source>Rien à signaler pour l’instant.</source>
        <extracomment>Words::nothingToldYet()</extracomment>
        <translation>Nada a informar por enquanto.</translation>
    </message>
    <message>
        <source>Tout voir (%1)</source>
        <extracomment>Words::seeAllFindings() — « Tout voir (12) » and « Replier »: a finding of the scan is three lines until asked for the rest, so that nine of them do not stack into a wall.</extracomment>
        <translation>Ver tudo (%1)</translation>
    </message>
    <message>
        <source>Replier</source>
        <extracomment>Words::foldFindings()</extracomment>
        <translation>Recolher</translation>
    </message>
    <message>
        <source>et un autre</source>
        <extracomment>Words::andMore() — « et 18 autres » — a list is capped at sixteen, and the cap has to be visible or the screen quietly claims there were sixteen.</extracomment>
        <translation>e mais um</translation>
    </message>
    <message>
        <source>et %1 autres</source>
        <translation>e mais %1</translation>
    </message>
    <message>
        <source>Jamais lancé</source>
        <extracomment>Words::lastScan()</extracomment>
        <translation>Nunca iniciada</translation>
    </message>
    <message>
        <source>Dernier scan&#xa0;: %1</source>
        <translation>Última varredura: %1</translation>
    </message>
    <message>
        <source>Commencé&#xa0;: %1</source>
        <extracomment>Words::scanStarted() — « Commencé : 12 mars 2026, 14:03 » — when the last scan started. %1 is the date and the time.</extracomment>
        <translation>Início: %1</translation>
    </message>
    <message>
        <source>Répond</source>
        <extracomment>Words::answering() — « Répond », « Ne répond pas ». The second is not the same as having no address at all, and the screen says which — one is fixed by reading, the other by looking at the machine.</extracomment>
        <translation>Responde</translation>
    </message>
    <message>
        <source>Ne répond pas</source>
        <translation>Não responde</translation>
    </message>
    <message>
        <source>Aucune série</source>
        <extracomment>Words::libraryHolds()</extracomment>
        <translation>Nenhuma série</translation>
    </message>
    <message>
        <source>API %1 · format %2</source>
        <extracomment>Words::apiVersion()</extracomment>
        <translation>API %1 · formato %2</translation>
    </message>
    <message>
        <source>Dossier de dépôt partagé</source>
        <extracomment>Words::sharedFolder()</extracomment>
        <translation>Pasta de depósito compartilhada</translation>
    </message>
    <message>
        <source>Pas de dossier de dépôt partagé</source>
        <translation>Sem pasta de depósito compartilhada</translation>
    </message>
    <message>
        <source>Lecture</source>
        <comment>filter axis</comment>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …</extracomment>
        <translation>Leitura</translation>
    </message>
    <message>
        <source>Type</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
----------
Words::editing() — label of the field choosing the kind of work (manga, BD, comics…).
----------
Words::fact()</extracomment>
        <translation>Tipo</translation>
    </message>
    <message>
        <source>Univers</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
----------
Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
----------
Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.
----------
Words::universeHeading()</extracomment>
        <translation>Universo</translation>
    </message>
    <message>
        <source>Genre</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …</extracomment>
        <translation>Gênero</translation>
    </message>
    <message>
        <source>Auteur</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …</extracomment>
        <translation>Autor</translation>
    </message>
    <message>
        <source>Éditeur</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
----------
Words::editing() — label of the publisher field.
----------
Words::fact()
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Editora</translation>
    </message>
    <message>
        <source>Langue</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
----------
Words::editing() — label of the language field.
----------
Words::fact()
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
----------
Words::languageTitle() — The heading of the settings card that holds the language, and the name a screen reader gives its list.</extracomment>
        <translation>Idioma</translation>
    </message>
    <message>
        <source>Statut</source>
        <extracomment>Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract&apos;s own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
----------
Words::editing() — label of the publication status field.
----------
Words::fact()
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Situação</translation>
    </message>
    <message>
        <source>En parution</source>
        <extracomment>Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …</extracomment>
        <translation>Em publicação</translation>
    </message>
    <message>
        <source>Terminée</source>
        <extracomment>Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …</extracomment>
        <translation>Concluída</translation>
    </message>
    <message>
        <source>En pause</source>
        <comment>publication status</comment>
        <extracomment>Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …</extracomment>
        <translation>Pausada</translation>
    </message>
    <message>
        <source>Abandonnée</source>
        <extracomment>Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …</extracomment>
        <translation>Abandonada</translation>
    </message>
    <message numerus="yes">
        <source>%1&#xa0;· %n album(s) annoncé(s)</source>
        <extracomment>Words::runAnnounced() — « En parution · 30 albums annoncés » — the state of the run beside what the publisher announces, one line, because « En parution » alone leaves « out of how many? » unanswered. The space before « · » does not break. %1 is the state, %n the number of albums (a BD comes in albums).</extracomment>
        <translation>
            <numerusform>%1 · %n álbum anunciado</numerusform>
            <numerusform>%1 · %n álbuns anunciados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%1&#xa0;· %n tome(s) annoncé(s)</source>
        <extracomment>Words::runAnnounced() — The same line for everything that is not a BD: « En parution · 30 tomes annoncés ». %1 is the state, %n the number of volumes.</extracomment>
        <translation>
            <numerusform>%1 · %n volume anunciado</numerusform>
            <numerusform>%1 · %n volumes anunciados</numerusform>
        </translation>
    </message>
    <message>
        <source>Nom</source>
        <extracomment>Words::sortOrder() — « Nom », « Ajout », « Nombre de tomes », « Dernière lecture » — the four the bar offers, and the only place they are worded. The value is the information, so the bar shows it in full rather than an icon alone.
----------
Words::profileName() — Label of the name field.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
----------
Words::arcsColumn()</extracomment>
        <translation>Nome</translation>
    </message>
    <message>
        <source>Ajout</source>
        <extracomment>Words::sortOrder() — « Nom », « Ajout », « Nombre de tomes », « Dernière lecture » — the four the bar offers, and the only place they are worded. The value is the information, so the bar shows it in full rather than an icon alone.</extracomment>
        <translation>Adição</translation>
    </message>
    <message>
        <source>Nombre de tomes</source>
        <extracomment>Words::editing() — label of the field holding how many volumes the publisher announces.</extracomment>
        <translation>Número de volumes</translation>
    </message>
    <message>
        <source>Dernière lecture</source>
        <extracomment>Words::sortOrder() — « Nom », « Ajout », « Nombre de tomes », « Dernière lecture » — the four the bar offers, and the only place they are worded. The value is the information, so the bar shows it in full rather than an icon alone.</extracomment>
        <translation>Última leitura</translation>
    </message>
    <message>
        <source>Nom · Z → A</source>
        <extracomment>Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.</extracomment>
        <translation>Nome · Z → A</translation>
    </message>
    <message>
        <source>Nom · A → Z</source>
        <translation>Nome · A → Z</translation>
    </message>
    <message>
        <source>Ajout · ancien → récent</source>
        <extracomment>Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.</extracomment>
        <translation>Adição · antiga → recente</translation>
    </message>
    <message>
        <source>Ajout · récent → ancien</source>
        <translation>Adição · recente → antiga</translation>
    </message>
    <message>
        <source>Lecture · ancienne → récente</source>
        <extracomment>Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.</extracomment>
        <translation>Leitura · antiga → recente</translation>
    </message>
    <message>
        <source>Lecture · récente → ancienne</source>
        <translation>Leitura · recente → antiga</translation>
    </message>
    <message>
        <source>Trier&#xa0;: %1</source>
        <extracomment>Words::sortedBy() — The label of the sort button in the application bar: « Trier : Nom · A → Z ». %1 is the criterion and its direction, already said.</extracomment>
        <translation>Ordenar: %1</translation>
    </message>
    <message>
        <source>Reprendre</source>
        <extracomment>Words::resumeAction() — « Reprendre » while you are inside an entry; « Continuer » for the next unread entry.
----------
Words::resumeIt()</extracomment>
        <translation>Retomar</translation>
    </message>
    <message>
        <source>Continuer</source>
        <extracomment>Words::resumeAction() — « Reprendre » while you are inside an entry; « Continuer » for the next unread entry.</extracomment>
        <translation>Continuar</translation>
    </message>
    <message>
        <source>Fichiers · %1</source>
        <extracomment>Words::files() — « Fichiers · 17 » — the heading over what a search found that is not a series. The count is the whole of it: a file is a line, and the lines say what they are by being lines.</extracomment>
        <translation>Arquivos · %1</translation>
    </message>
    <message>
        <source>Aperçu</source>
        <extracomment>Words::overview() — The three scopes of a search. Counts stay in the labels because a scope named only « Séries » makes the reader enter it merely to learn whether anything is there.</extracomment>
        <translation>Visão geral</translation>
    </message>
    <message>
        <source>Séries · %1</source>
        <extracomment>Words::series()</extracomment>
        <translation>Séries · %1</translation>
    </message>
    <message>
        <source>Voir la série</source>
        <extracomment>Words::seeAllSeries() — The overview never unfolds in place: these actions change scope, so the page above the series cannot turn into sixty file rows and push the series several screens away.</extracomment>
        <translation>Ver a série</translation>
    </message>
    <message>
        <source>Voir les %1 séries</source>
        <extracomment>Words::seeAllSeries() — The overview never unfolds in place: these actions change scope, so the page above the series cannot turn into sixty file rows and push the series several screens away.</extracomment>
        <translation>Ver as %1 séries</translation>
    </message>
    <message>
        <source>Voir le fichier</source>
        <extracomment>Words::seeAllFiles()</extracomment>
        <translation>Ver o arquivo</translation>
    </message>
    <message>
        <source>Voir les %1 fichiers</source>
        <extracomment>Words::seeAllFiles()</extracomment>
        <translation>Ver os %1 arquivos</translation>
    </message>
    <message numerus="yes">
        <source>%n page(s)</source>
        <extracomment>Words::fileContext() — The size of a volume in the second line of a search result: « 187 pages ». %n is the number of pages.
----------
Words::chaptersCount() — « 12 chapitres · 188 pages » — beside the title of a volume&apos;s chapters window; the pages left out when the file was not counted (-1).</extracomment>
        <translation>
            <numerusform>%n página</numerusform>
            <numerusform>%n páginas</numerusform>
        </translation>
    </message>
    <message>
        <source>Voir l’autre</source>
        <extracomment>Words::seeTheOthers() — « Voir les 12 autres », and « Voir l’autre » when there is one. It unfolds in place, so the wording says how many are hidden rather than where they would be.</extracomment>
        <translation>Ver o outro</translation>
    </message>
    <message>
        <source>Voir les %1 autres</source>
        <extracomment>Words::seeTheOthers() — « Voir les 12 autres », and « Voir l’autre » when there is one. It unfolds in place, so the wording says how many are hidden rather than where they would be.</extracomment>
        <translation>Ver os outros %1</translation>
    </message>
    <message>
        <source>Vouliez-vous dire %1&#xa0;?</source>
        <extracomment>Words::didYouMean() — « Vouliez-vous dire Tsugumi Ōba ? » — the approximate guess, and only when the search found nothing at all. A guess shown like an exact hit costs more trust than finding nothing, so it is phrased as a question, with the space French puts …</extracomment>
        <translation>Você quis dizer %1?</translation>
    </message>
    <message>
        <source>Rechercher une série, un tome, un chapitre…</source>
        <extracomment>Words::searchHint() — « Rechercher une série, un tome, un chapitre… », and the short form for a bar that has lost the width for it. The long one names the three things the search can find, which is the only place a reader is told.</extracomment>
        <translation>Buscar uma série, um volume, um capítulo…</translation>
    </message>
    <message>
        <source>Rechercher…</source>
        <extracomment>Words::searchHintShort()</extracomment>
        <translation>Buscar…</translation>
    </message>
    <message>
        <source>Effacer la recherche</source>
        <extracomment>Words::clearTheSearch() — « Effacer la recherche » — what the cross in the field does. Never drawn: it is what a screen reader announces, and what nothing else would say.</extracomment>
        <translation>Limpar a busca</translation>
    </message>
    <message>
        <source>Filtrer</source>
        <extracomment>Words::filter() — « Filtrer » — the bar&apos;s own command, and where the pills fold when the window narrows.</extracomment>
        <translation>Filtrar</translation>
    </message>
    <message>
        <source>Aucune série ne porte ce nom.</source>
        <extracomment>Words::noSeriesByThatName() — « Aucune série ne porte ce nom. » — under the lines, when a search found files and no series at all. The grid disappears rather than stay empty, and this says why.</extracomment>
        <translation>Nenhuma série tem esse nome.</translation>
    </message>
    <message>
        <source>Rien dans cette bibliothèque ne répond à cette recherche. Essayez un autre mot, ou le nom d’un auteur.</source>
        <extracomment>Words::nothingFound() — What a search that found nothing at all says, alone on its screen: a sentence, where the screen drew two headings reading « 0 » over bare paper before (23/10/2026).</extracomment>
        <translation>Nada nesta biblioteca corresponde a esta busca. Tente outra palavra ou o nome de um autor.</translation>
    </message>
    <message>
        <source>Aucun résultat dans %1 · %2 sans les filtres</source>
        <extracomment>Words::nothingHere() — « aucun résultat dans manga · 3 sans les filtres » — the sentence under the field when a search finds nothing behind a lit pill. Without it the screen just looks broken.</extracomment>
        <translation>Nenhum resultado em %1 · %2 sem os filtros</translation>
    </message>
    <message>
        <source>Étagère</source>
        <extracomment>Words::destination() — The screen&apos;s own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
----------
Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.</extracomment>
        <translation>Estante</translation>
    </message>
    <message>
        <source>Série</source>
        <extracomment>Words::destination() — The screen&apos;s own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
----------
Words::readerFact()
----------
Words::recapSeries()
----------
Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
----------
Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.</extracomment>
        <translation>Série</translation>
    </message>
    <message>
        <source>Santé</source>
        <extracomment>Words::destination() — The screen&apos;s own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.</extracomment>
        <translation>Saúde</translation>
    </message>
    <message>
        <source>Réglages</source>
        <extracomment>Words::destination() — The screen&apos;s own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.</extracomment>
        <translation>Configurações</translation>
    </message>
    <message>
        <source>Large</source>
        <extracomment>Words::band() — The band a window is in, said the way a person reads it — « Large », « Moyenne », « Étroite » — for the same reason `destination` exists: so nothing switches on the enum from inside QML.</extracomment>
        <translation>Larga</translation>
    </message>
    <message>
        <source>Moyenne</source>
        <extracomment>Words::band() — The band a window is in, said the way a person reads it — « Large », « Moyenne », « Étroite » — for the same reason `destination` exists: so nothing switches on the enum from inside QML.</extracomment>
        <translation>Média</translation>
    </message>
    <message>
        <source>Étroite</source>
        <extracomment>Words::band() — The band a window is in, said the way a person reads it — « Large », « Moyenne », « Étroite » — for the same reason `destination` exists: so nothing switches on the enum from inside QML.</extracomment>
        <translation>Estreita</translation>
    </message>
    <message>
        <source>Lire le chapitre %1</source>
        <extracomment>Words::readOn() — « Lire le tome 13 », « Lire le chapitre 108 » — the one button of the end card, saying what it opens. A chapter that arrived on its own is not a volume, and « Lire le tome 108 » would send the reader looking for a book that does not exist. %1 is the number of the chapter.</extracomment>
        <translation>Ler o capítulo %1</translation>
    </message>
    <message>
        <source>Lire le tome %1</source>
        <extracomment>Words::readOn() — The same button for a volume: « Lire le tome 13 ». %1 is the number of the volume.</extracomment>
        <translation>Ler o volume %1</translation>
    </message>
    <message>
        <source>Tome %1 terminé</source>
        <extracomment>Words::finishedVolume() — « Tome 13 terminé », on the end card of the reader. %1 is the number of the volume; the word agrees with « tome ».</extracomment>
        <translation>Volume %1 concluído</translation>
    </message>
    <message>
        <source>Chapitre %1 terminé</source>
        <extracomment>Words::finishedChapter() — « Chapitre 98 terminé », on the end card of the reader. %1 is the number of the chapter; the word agrees with « chapitre ».</extracomment>
        <translation>Capítulo %1 concluído</translation>
    </message>
    <message>
        <source>dernier chapitre de la série</source>
        <extracomment>Words::lastOfSeries() — « dernier tome de la série », « dernier chapitre de la série » — said after the line above when nothing follows, so that a card with no button reads as an end and not as a suite that failed to load.</extracomment>
        <translation>último capítulo da série</translation>
    </message>
    <message>
        <source>dernier tome de la série</source>
        <translation>último volume da série</translation>
    </message>
    <message>
        <source>page %1</source>
        <extracomment>Words::readerScrubbing() — The label shown while the reader drags its progress bar: « Chap. 13 : Le réveil · page 4 », or « page 4 » alone when the chapter has no name. %1 is the chapter&apos;s name, %2 the page.
----------
Words::pageNumbered()</extracomment>
        <translation>página %1</translation>
    </message>
    <message>
        <source>%1&#xa0;· page %2</source>
        <translation>%1 · página %2</translation>
    </message>
    <message>
        <source>&#xa0;: %1</source>
        <extracomment>Words::readerBesideLabel() — The title drawn right after the label of a chapter, introduced by the colon: « : Le réveil ». %1 is the title.</extracomment>
        <translation>: %1</translation>
    </message>
    <message>
        <source>fin du tome</source>
        <extracomment>Words::readerVolumeEnd() — « Chap.107 · fin du tome » — the other end of that line: the last chapter of the volume by its label, by its title when it has no label, and « fin du tome » alone when it has neither.</extracomment>
        <translation>fim do volume</translation>
    </message>
    <message>
        <source>%1&#x202f;%</source>
        <extracomment>Words::readerZoom() — The zoom level of the reader: « 150 % ». %1 is the number; the space before the sign is a narrow non-breaking one, and the language writes it, or not, as it writes percentages.</extracomment>
        <translation>%1%</translation>
    </message>
    <message>
        <source>Zoom temporaire · Échap</source>
        <extracomment>Words::readerLoupe() — « Zoom temporaire · Échap » — said in the bar at the foot while a pinch magnifies a strip: nothing of it is kept, and the reader is told so, and how to leave it.</extracomment>
        <translation>Zoom temporário · Esc</translation>
    </message>
    <message>
        <source>sur&#xa0;%1</source>
        <extracomment>Words::readerAmong() — « sur 187 », after the page the reader is on, in the bar&apos;s caption. %1 is the number of pages.</extracomment>
        <translation>de %1</translation>
    </message>
    <message>
        <source>Agrandir</source>
        <extracomment>Words::readerZoomStep() — « Agrandir », « Réduire » — the zoom steps of a webtoon&apos;s band, for the bubble and for whoever reads the screen aloud.</extracomment>
        <translation>Ampliar</translation>
    </message>
    <message>
        <source>Réduire</source>
        <translation>Reduzir</translation>
    </message>
    <message>
        <source>Arrêter la lecture automatique</source>
        <extracomment>Words::readerAutoRead() — « Lecture automatique », and « Arrêter la lecture automatique » while it runs: the A of a webtoon&apos;s band.</extracomment>
        <translation>Parar a leitura automática</translation>
    </message>
    <message>
        <source>Lecture automatique</source>
        <extracomment>Words::readerSetting()
----------
Words::shortcutDoes()</extracomment>
        <translation>Leitura automática</translation>
    </message>
    <message>
        <source>%1 à %2</source>
        <extracomment>Words::readerChapterSpan() — The chapters a volume holds, as a range: « 12 à 18 ». %1 and %2 are the first and the last chapter number.</extracomment>
        <translation>%1 a %2</translation>
    </message>
    <message>
        <source>Fichier</source>
        <extracomment>Words::fileFact()</extracomment>
        <translation>Arquivo</translation>
    </message>
    <message>
        <source>Taille</source>
        <extracomment>Words::fileFact()
----------
Words::recapSize()</extracomment>
        <translation>Tamanho</translation>
    </message>
    <message>
        <source>Ajouté le</source>
        <extracomment>Words::fileFact()</extracomment>
        <translation>Adicionado em</translation>
    </message>
    <message>
        <source>Pages</source>
        <extracomment>Words::readerFact()
----------
Words::readerDeskGroup()
----------
Words::pagesLabel()</extracomment>
        <translation>Páginas</translation>
    </message>
    <message>
        <source>Chapitres</source>
        <extracomment>Words::readerFact()
----------
Words::recapVolumes() — Header of the column that counts what each line sends, when everything sent is chapters.
----------
Words::tab() — The first tab of a series page when everything it holds is chapters.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
----------
Words::chaptersSection() — The chapters of a volume, as the sheet and the window that edits them say them.
----------
Words::orderUnit() — « Œuvre entière », « Tomes », « Chapitres » — a step&apos;s unit, &quot;&quot;, &quot;VOLUME&quot; or &quot;CHAPTER&quot;.
----------
Words::chaptersLabel()</extracomment>
        <translation>Capítulos</translation>
    </message>
    <message>
        <source>Paru le</source>
        <extracomment>Words::readerFact()</extracomment>
        <translation>Publicado em</translation>
    </message>
    <message>
        <source>ISBN</source>
        <extracomment>Words::readerFact()
----------
Words::editing() — label of the ISBN field (the code printed as a barcode on a book).
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>ISBN</translation>
    </message>
    <message>
        <source>Lu</source>
        <extracomment>Words::readerFact()</extracomment>
        <translation>Lido</translation>
    </message>
    <message>
        <source>Cliquer pour copier</source>
        <extracomment>Words::readerCopyIsbn() — « Cliquer pour copier », under the ISBN drawn as a barcode in the volume&apos;s panel.</extracomment>
        <translation>Clique para copiar</translation>
    </message>
    <message>
        <source>1er</source>
        <extracomment>Words::readerPublished() — « 4 mars 2015 », « 1er mars 2015 » — a date as the server writes it (« 2015-03-04 »). What does not read as a date is returned as it came, since a wrong date is worse than a plain one.</extracomment>
        <translation>1º</translation>
    </message>
    <message>
        <source>%1 %2 %3</source>
        <extracomment>Words::readerPublished() — The order a date is written in: day, month, year (« 4 mars 2015 »). %1 is the day, %2 the name of the month, %3 the year.</extracomment>
        <translation>%1 de %2 de %3</translation>
    </message>
    <message>
        <source>Modifier la série</source>
        <extracomment>Words::editing() — window title of the form that edits a series.</extracomment>
        <translation>Editar série</translation>
    </message>
    <message>
        <source>Modifier le tome</source>
        <extracomment>Words::editing() — window title of the form that edits one volume.</extracomment>
        <translation>Editar volume</translation>
    </message>
    <message>
        <source>Titre</source>
        <extracomment>Words::editing() — label of the title field.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
----------
Words::chaptersColumn()</extracomment>
        <translation>Título</translation>
    </message>
    <message>
        <source>Résumé</source>
        <extracomment>Words::editing() — label of the summary field.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Sinopse</translation>
    </message>
    <message>
        <source>Scénario</source>
        <extracomment>Words::editing() — label of the field for the writers of a work, as a comic credits them.
----------
Words::creditLines() — The label of the line of people who wrote the story of a work, in the credits under a series: « Scénario ».
----------
Words::fact()
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Roteiro</translation>
    </message>
    <message>
        <source>Dessin</source>
        <extracomment>Words::editing() — label of the field for the artists of a work, as a comic credits them.
----------
Words::creditLines() — The label of the line of people who drew a work, in the credits under a series: « Dessin ».
----------
Words::fact()
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Arte</translation>
    </message>
    <message>
        <source>Genres</source>
        <extracomment>Words::editing() — label of the genres field.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Gêneros</translation>
    </message>
    <message>
        <source>Étiquettes</source>
        <extracomment>Words::editing() — label of the tags field.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Tags</translation>
    </message>
    <message>
        <source>Collection</source>
        <extracomment>Words::editing() — label of the collection field (the publisher&apos;s line of books).
----------
Words::fact()</extracomment>
        <translation>Coleção</translation>
    </message>
    <message>
        <source>Âge</source>
        <extracomment>Words::editing() — label of the age rating field (the age a work is meant for).
----------
Words::fact()</extracomment>
        <translation>Faixa etária</translation>
    </message>
    <message>
        <source>Numéro</source>
        <extracomment>Words::editing() — label of the field holding the volume number.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Número</translation>
    </message>
    <message>
        <source>Parution</source>
        <extracomment>Words::editing() — label of the publication date field.
----------
Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Publicação</translation>
    </message>
    <message>
        <source>Chercher ou créer, Entrée pour ajouter</source>
        <extracomment>Words::editing() — placeholder of a field that takes several values: type to search the existing ones or to create a new one, Enter adds it.</extracomment>
        <translation>Buscar ou criar; Enter para adicionar</translation>
    </message>
    <message>
        <source>Créer «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::editing() — option offered under a list field to create a new value; %1 is what was typed, between quotation marks.</extracomment>
        <translation>Criar “%1”</translation>
    </message>
    <message>
        <source>JJ/MM/AAAA</source>
        <extracomment>Words::editing() — placeholder of the date field: the day, month, year order the date is typed in.</extracomment>
        <translation>DD/MM/AAAA</translation>
    </message>
    <message>
        <source>La date s’écrit JJ/MM/AAAA, MM/AAAA ou AAAA.</source>
        <extracomment>Words::editing() — message under the date field: the three shapes a date can be typed in (day/month/year, month/year, year).</extracomment>
        <translation>A data se escreve DD/MM/AAAA, MM/AAAA ou AAAA.</translation>
    </message>
    <message>
        <source>Indiquez l’année de parution.</source>
        <extracomment>Words::editing() — message under the date field: the year is missing.</extracomment>
        <translation>Informe o ano de publicação.</translation>
    </message>
    <message>
        <source>L’année s’écrit avec quatre chiffres.</source>
        <extracomment>Words::editing() — message under the date field: the year is not written with four digits.</extracomment>
        <translation>O ano se escreve com quatro dígitos.</translation>
    </message>
    <message>
        <source>Indiquez le mois de parution.</source>
        <extracomment>Words::editing() — message under the date field: the month is missing.</extracomment>
        <translation>Informe o mês de publicação.</translation>
    </message>
    <message>
        <source>Ce mois n’existe pas.</source>
        <extracomment>Words::editing() — message under the date field: there is no such month.</extracomment>
        <translation>Este mês não existe.</translation>
    </message>
    <message>
        <source>Ce jour n’existe pas dans ce mois.</source>
        <extracomment>Words::editing() — message under the date field: the month has no such day.</extracomment>
        <translation>Este dia não existe neste mês.</translation>
    </message>
    <message>
        <source>Choisir dans le calendrier</source>
        <extracomment>Words::editing() — tooltip of the button that opens the calendar beside the date field.</extracomment>
        <translation>Escolher no calendário</translation>
    </message>
    <message>
        <source>Calendrier</source>
        <extracomment>Words::editing() — accessible name of the calendar popup.</extracomment>
        <translation>Calendário</translation>
    </message>
    <message>
        <source>Année affichée</source>
        <extracomment>Words::editing() — accessible name of the year shown in the calendar.</extracomment>
        <translation>Ano exibido</translation>
    </message>
    <message>
        <source>Mois précédent</source>
        <extracomment>Words::editing() — tooltip of the calendar button that goes to the previous month.</extracomment>
        <translation>Mês anterior</translation>
    </message>
    <message>
        <source>Mois suivant</source>
        <extracomment>Words::editing() — tooltip of the calendar button that goes to the next month.</extracomment>
        <translation>Próximo mês</translation>
    </message>
    <message>
        <source>Année précédente</source>
        <extracomment>Words::editing() — tooltip of the calendar button that goes to the previous year.</extracomment>
        <translation>Ano anterior</translation>
    </message>
    <message>
        <source>Année suivante</source>
        <extracomment>Words::editing() — tooltip of the calendar button that goes to the next year.</extracomment>
        <translation>Próximo ano</translation>
    </message>
    <message>
        <source>Couverture</source>
        <extracomment>Words::editing() — label of the cover section of the form.</extracomment>
        <translation>Capa</translation>
    </message>
    <message>
        <source>Aucune couverture</source>
        <extracomment>Words::editing() — what the cover section says when the series has no cover.</extracomment>
        <translation>Nenhuma capa</translation>
    </message>
    <message>
        <source>Choisir une image…</source>
        <extracomment>Words::editing() — menu item: pick an image file from the disk as the cover.</extracomment>
        <translation>Escolher uma imagem…</translation>
    </message>
    <message>
        <source>Choisir une page…</source>
        <extracomment>Words::editing() — menu item: pick a page of a volume as the cover.</extracomment>
        <translation>Escolher uma página…</translation>
    </message>
    <message>
        <source>Choisir un tome…</source>
        <extracomment>Words::editing() — menu item: pick which volume&apos;s cover stands for the series.</extracomment>
        <translation>Escolher um volume…</translation>
    </message>
    <message>
        <source>Changer…</source>
        <extracomment>Words::editing() — button under the cover that opens the menu of ways to change it.</extracomment>
        <translation>Alterar…</translation>
    </message>
    <message>
        <source>Revenir au tome 1</source>
        <extracomment>Words::editing() — menu item: go back to using the cover of volume 1.</extracomment>
        <translation>Voltar ao volume 1</translation>
    </message>
    <message>
        <source>Revenir par défaut</source>
        <extracomment>Words::editing() — menu item: go back to the default cover.</extracomment>
        <translation>Voltar ao padrão</translation>
    </message>
    <message>
        <source>Images (*.jpg *.jpeg *.png *.webp)</source>
        <extracomment>Words::editing() — file dialog filter: image files, with their extensions between parentheses (keep the extensions).</extracomment>
        <translation>Imagens (*.jpg *.jpeg *.png *.webp)</translation>
    </message>
    <message>
        <source>Choisir l’image de couverture</source>
        <extracomment>Words::editing() — title of the file dialog that picks an image for the cover.</extracomment>
        <translation>Escolher a imagem da capa</translation>
    </message>
    <message>
        <source>Choisir la page de couverture</source>
        <extracomment>Words::editing() — title of the dialog that picks a page for the cover.</extracomment>
        <translation>Escolher a página da capa</translation>
    </message>
    <message>
        <source>Choisir le tome de couverture</source>
        <extracomment>Words::editing() — title of the dialog that picks a volume for the cover.</extracomment>
        <translation>Escolher o volume da capa</translation>
    </message>
    <message>
        <source>Page %1</source>
        <extracomment>Words::editing() — a page in the page picker; %1 is its number.</extracomment>
        <translation>Página %1</translation>
    </message>
    <message>
        <source>Couverture du tome 1</source>
        <extracomment>Words::editing() — caption: the cover is the one of volume 1.</extracomment>
        <translation>Capa do volume 1</translation>
    </message>
    <message>
        <source>Couverture par défaut</source>
        <extracomment>Words::editing() — caption: the cover is the default one.</extracomment>
        <translation>Capa padrão</translation>
    </message>
    <message>
        <source>Page %1 du tome</source>
        <extracomment>Words::editing() — caption: the cover is a page of the volume; %1 is the page number.</extracomment>
        <translation>Página %1 do volume</translation>
    </message>
    <message>
        <source>Image choisie</source>
        <extracomment>Words::editing() — caption: the cover is an image picked from the disk.</extracomment>
        <translation>Imagem escolhida</translation>
    </message>
    <message>
        <source>Cette image ne peut pas être lue.</source>
        <extracomment>Words::editing() — error under the cover: the chosen image cannot be read.</extracomment>
        <translation>Não foi possível ler esta imagem.</translation>
    </message>
    <message>
        <source>Cette image dépasse 20 Mo.</source>
        <extracomment>Words::editing() — error under the cover: the chosen image is above 20 megabytes.</extracomment>
        <translation>Esta imagem ultrapassa 20 MB.</translation>
    </message>
    <message>
        <source>Le numéro est obligatoire.</source>
        <extracomment>Words::editing() — error under the number field: the number is required.</extracomment>
        <translation>O número é obrigatório.</translation>
    </message>
    <message>
        <source>Le numéro doit être un nombre, comme 12 ou 2,5.</source>
        <extracomment>Words::editing() — error under the number field: it must be a number, written with the decimal mark of the language (12 or 2,5).</extracomment>
        <translation>O número deve ser um número, como 12 ou 2,5.</translation>
    </message>
    <message>
        <source>Non précisé</source>
        <extracomment>Words::editing() — option of a choice list: nothing stated.</extracomment>
        <translation>Não informado</translation>
    </message>
    <message>
        <source>Enregistrer</source>
        <extracomment>Words::editing() — button that saves the form.
----------
Words::saveProfile() — The form&apos;s button when it changes a profile that exists.</extracomment>
        <translation>Salvar</translation>
    </message>
    <message>
        <source>Annuler</source>
        <extracomment>Words::editing() — button that closes the form without saving.
----------
Words::cancel() — The commands along the bottom, in the order they appear and change.
----------
Words::cancelAction() — The button that closes a window without doing what it asked.</extracomment>
        <translation>Cancelar</translation>
    </message>
    <message>
        <source>Le fichier sera réécrit&#xa0;: l’archive est modifiée sur le disque.</source>
        <extracomment>Words::editing() — note by the Save button: saving rewrites the archive file on the disk.</extracomment>
        <translation>O arquivo será reescrito: o arquivo compactado é modificado no disco.</translation>
    </message>
    <message>
        <source>Ce résumé est celui de cette édition.</source>
        <extracomment>Words::editing() — note under the summary of an edition: it belongs to this edition only.</extracomment>
        <translation>Esta sinopse é a desta edição.</translation>
    </message>
    <message>
        <source>Ce résumé est celui de l’œuvre, commun à ses éditions.</source>
        <extracomment>Words::editing() — note under the summary of an edition: it belongs to the work and is shared by all its editions.</extracomment>
        <translation>Esta sinopse é a da obra, comum às suas edições.</translation>
    </message>
    <message>
        <source>terminé</source>
        <extracomment>Words::readerReadAt() — « page 47 / 190 », or « terminé » for a volume read to its end and not opened since.</extracomment>
        <translation>concluído</translation>
    </message>
    <message>
        <source>page %1&#xa0;/&#xa0;%2</source>
        <extracomment>Words::readerReadAt() — « page 47 / 190 », or « terminé » for a volume read to its end and not opened since. Words::readerReadAt() — Where a volume stands in the reader&apos;s panel: « page 12 / 187 ». %1 is the page, %2 the number of pages.</extracomment>
        <translation>página %1&#xa0;/&#xa0;%2</translation>
    </message>
    <message>
        <source>p.&#xa0;%1</source>
        <extracomment>Words::readerChapterPage() — The page a chapter starts on, in the reader&apos;s panel: « p. 34 ». %1 is the page.</extracomment>
        <translation>p.&#xa0;%1</translation>
    </message>
    <message>
        <source>Le tome</source>
        <extracomment>The noun of a volume with its article, opening a sentence: « Le tome ».</extracomment>
        <translation>O volume</translation>
    </message>
    <message>
        <source>Réglages de lecture</source>
        <extracomment>Words::readerSettings()</extracomment>
        <translation>Configurações de leitura</translation>
    </message>
    <message>
        <source>Plein écran</source>
        <extracomment>Words::readerFullScreen()
----------
Words::shortcutDoes()</extracomment>
        <translation>Tela cheia</translation>
    </message>
    <message>
        <source>Quitter le plein écran</source>
        <translation>Sair da tela cheia</translation>
    </message>
    <message>
        <source>Page suivante</source>
        <extracomment>Words::readerPage()</extracomment>
        <translation>Próxima página</translation>
    </message>
    <message>
        <source>Page précédente</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Página anterior</translation>
    </message>
    <message>
        <source>Chapitre suivant</source>
        <extracomment>Words::nextEntryCaption() — Label under the play button of the card a webtoon offers at the foot of a chapter: « Chapitre suivant ». The number of the chapter is written above it, on the picture.
----------
Words::readerChapterStep()</extracomment>
        <translation>Próximo capítulo</translation>
    </message>
    <message>
        <source>Chapitre précédent</source>
        <translation>Capítulo anterior</translation>
    </message>
    <message>
        <source>Lecture</source>
        <extracomment>Words::readerCardTitle() — The settings card. Two groups, named for what they reach: what is kept for the series on the server and so follows the reader to every device, and what is kept on this desk alone. « Lecture » — the card&apos;s own heading — and what its cross …</extracomment>
        <translation>Leitura</translation>
    </message>
    <message>
        <source>Fermer les réglages</source>
        <extracomment>Words::readerCloseCard()</extracomment>
        <translation>Fechar as configurações</translation>
    </message>
    <message>
        <source>Revenir à la série</source>
        <extracomment>Words::readerBackToSeries() — The two quiet links of the end card: leave for the series page, and put the card away to stay on the last page.
----------
Words::shortcutDoes()</extracomment>
        <translation>Voltar à série</translation>
    </message>
    <message>
        <source>Rester sur cette page</source>
        <extracomment>Words::readerStayHere()</extracomment>
        <translation>Ficar nesta página</translation>
    </message>
    <message>
        <source>Pour cette série</source>
        <extracomment>Words::readerThisSeries()</extracomment>
        <translation>Para esta série</translation>
    </message>
    <message>
        <source>Sur cet appareil</source>
        <extracomment>Words::readerThisDesk()</extracomment>
        <translation>Neste dispositivo</translation>
    </message>
    <message>
        <source>Par défaut</source>
        <extracomment>Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.
----------
Words::defaultOrder() — The badge of the order read when none is chosen, and of one another order holds.</extracomment>
        <translation>Padrão</translation>
    </message>
    <message>
        <source>De gauche à droite</source>
        <extracomment>Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.</extracomment>
        <translation>Da esquerda para a direita</translation>
    </message>
    <message>
        <source>De droite à gauche</source>
        <extracomment>Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.</extracomment>
        <translation>Da direita para a esquerda</translation>
    </message>
    <message>
        <source>De haut en bas</source>
        <extracomment>Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.</extracomment>
        <translation>De cima para baixo</translation>
    </message>
    <message>
        <source>Simple</source>
        <extracomment>Words::readerLayout()</extracomment>
        <translation>Simples</translation>
    </message>
    <message>
        <source>Deux pages</source>
        <extracomment>Words::readerLayout()</extracomment>
        <translation>Duas páginas</translation>
    </message>
    <message>
        <source>Auto</source>
        <extracomment>Words::readerLayout()</extracomment>
        <translation>Auto</translation>
    </message>
    <message>
        <source>Hauteur</source>
        <extracomment>Words::readerFit()</extracomment>
        <translation>Altura</translation>
    </message>
    <message>
        <source>Largeur</source>
        <extracomment>Words::readerFit()</extracomment>
        <translation>Largura</translation>
    </message>
    <message>
        <source>Original</source>
        <extracomment>Words::readerFit()</extracomment>
        <translation>Original</translation>
    </message>
    <message>
        <source>Gris</source>
        <extracomment>Words::readerBackdrop() — « Noir », « Gris », « Blanc » — what is behind the pages.</extracomment>
        <translation>Cinza</translation>
    </message>
    <message>
        <source>Blanc</source>
        <extracomment>Words::readerBackdrop() — « Noir », « Gris », « Blanc » — what is behind the pages.</extracomment>
        <translation>Branco</translation>
    </message>
    <message>
        <source>Noir</source>
        <extracomment>Words::readerBackdrop() — « Noir », « Gris », « Blanc » — what is behind the pages.</extracomment>
        <translation>Preto</translation>
    </message>
    <message>
        <source>Fondu</source>
        <extracomment>Words::readerMotion() — « Glisser », « Fondu », « Sans effet » — how a page that comes takes the place of the last. Not « Aucune »: alone on its row, under « Changement de page », it read as the change of page being switched off rather than drawn without a motion.</extracomment>
        <translation>Esmaecer</translation>
    </message>
    <message>
        <source>Sans effet</source>
        <extracomment>Words::readerMotion() — « Glisser », « Fondu », « Sans effet » — how a page that comes takes the place of the last. Not « Aucune »: alone on its row, under « Changement de page », it read as the change of page being switched off rather than drawn without a motion.</extracomment>
        <translation>Sem efeito</translation>
    </message>
    <message>
        <source>Glisser</source>
        <extracomment>Words::readerMotion() — « Glisser », « Fondu », « Sans effet » — how a page that comes takes the place of the last. Not « Aucune »: alone on its row, under « Changement de page », it read as the change of page being switched off rather than drawn without a motion.</extracomment>
        <translation>Deslizar</translation>
    </message>
    <message>
        <source>Défilement</source>
        <extracomment>Words::readerDeskGroup()</extracomment>
        <translation>Rolagem</translation>
    </message>
    <message>
        <source>Commandes</source>
        <extracomment>Words::readerDeskGroup()
----------
Words::readerSetting()</extracomment>
        <translation>Controles</translation>
    </message>
    <message>
        <source>Confort</source>
        <extracomment>Words::readerDeskGroup()</extracomment>
        <translation>Conforto</translation>
    </message>
    <message>
        <source>Mise en page</source>
        <extracomment>Words::readerSetting()</extracomment>
        <translation>Disposição</translation>
    </message>
    <message>
        <source>Ajustement</source>
        <extracomment>Words::readerSetting()</extracomment>
        <translation>Ajuste</translation>
    </message>
    <message>
        <source>Fond</source>
        <extracomment>Words::readerSetting()</extracomment>
        <translation>Fundo</translation>
    </message>
    <message>
        <source>Sensibilité</source>
        <extracomment>Words::readerSetting()</extracomment>
        <translation>Sensibilidade</translation>
    </message>
    <message>
        <source>Changement de page</source>
        <extracomment>Words::readerSetting()</extracomment>
        <translation>Troca de página</translation>
    </message>
    <message>
        <source>La série ne déclare rien&#xa0;: %1 par défaut. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils.</source>
        <extracomment>Words::readerDeclares() — « La série déclare : **droite → gauche**. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils. » The bold is `&lt;b&gt;…&lt;/b&gt;` for a `Text` in styled-text format, so the emphasis is decided here with the words and …</extracomment>
        <translation>A série não declara nada: %1 por padrão. O que você escolher aqui vale só para esta série, mas em todos os seus dispositivos.</translation>
    </message>
    <message>
        <source>gauche&#xa0;→&#xa0;droite</source>
        <translation>esquerda&#xa0;→&#xa0;direita</translation>
    </message>
    <message>
        <source>droite&#xa0;→&#xa0;gauche</source>
        <extracomment>Words::readerDeclares() — The direction a series&apos; files declare, as a path between two edges: « droite → gauche ». Shown in bold inside the sentence, so no markup here.</extracomment>
        <translation>direita&#xa0;→&#xa0;esquerda</translation>
    </message>
    <message>
        <source>haut&#xa0;→&#xa0;bas</source>
        <translation>cima&#xa0;→&#xa0;baixo</translation>
    </message>
    <message>
        <source>La série déclare&#xa0;: %1. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils.</source>
        <extracomment>Words::readerDeclares() — « La série déclare : droite → gauche. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils. » %1 is the direction, in bold (`&lt;b&gt;…&lt;/b&gt;`, for a `Text` in styled-text format).</extracomment>
        <translation>A série declara: %1. O que você escolher aqui vale só para esta série, mas em todos os seus dispositivos.</translation>
    </message>
    <message>
        <source>Pour tous les livres, sur ce bureau seulement.</source>
        <extracomment>Words::readerDeskNote() — « Pour tous les livres, sur ce bureau seulement. »</extracomment>
        <translation>Para todos os livros, só neste computador.</translation>
    </message>
    <message>
        <source>Pour tous les webtoons, sur ce bureau seulement.</source>
        <extracomment>Words::readerStripDeskNote() — « Pour tous les webtoons, sur ce bureau seulement. »</extracomment>
        <translation>Para todos os webtoons, só neste computador.</translation>
    </message>
    <message>
        <source>Douce</source>
        <extracomment>Words::readerStepEnd()</extracomment>
        <translation>Suave</translation>
    </message>
    <message>
        <source>Vive</source>
        <extracomment>Words::readerStepEnd()</extracomment>
        <translation>Viva</translation>
    </message>
    <message>
        <source>Lente</source>
        <extracomment>Words::readerStepEnd()</extracomment>
        <translation>Lenta</translation>
    </message>
    <message>
        <source>Rapide</source>
        <extracomment>Words::readerStepEnd()</extracomment>
        <translation>Rápida</translation>
    </message>
    <message>
        <source>En remontant</source>
        <extracomment>Words::readerStripControls() — « Discrètes », « En remontant », « Au clic » — when a webtoon&apos;s bars go and come back.</extracomment>
        <translation>Ao subir</translation>
    </message>
    <message>
        <source>Au clic</source>
        <extracomment>Words::readerStripControls() — « Discrètes », « En remontant », « Au clic » — when a webtoon&apos;s bars go and come back.</extracomment>
        <translation>Ao clicar</translation>
    </message>
    <message>
        <source>Discrètes</source>
        <extracomment>Words::readerStripControls() — « Discrètes », « En remontant », « Au clic » — when a webtoon&apos;s bars go and come back.</extracomment>
        <translation>Discretas</translation>
    </message>
    <message>
        <source>En descendant. Reviennent en remontant d’un quart d’écran, au clic ou à Tab.</source>
        <extracomment>Words::readerStripControlsHint() — The line under those pills, saying what the one chosen does.</extracomment>
        <translation>Ao descer. Voltam ao subir um quarto de tela, ao clicar ou com Tab.</translation>
    </message>
    <message>
        <source>Au clic ou à Tab seulement. Défiler ne les touche pas.</source>
        <extracomment>Words::readerStripControlsHint() — The line under those pills, saying what the one chosen does.</extracomment>
        <translation>Só ao clicar ou com Tab. Rolar não as afeta.</translation>
    </message>
    <message>
        <source>En descendant. Reviennent au clic ou à Tab.</source>
        <extracomment>Words::readerStripControlsHint() — The line under those pills, saying what the one chosen does.</extracomment>
        <translation>Ao descer. Voltam ao clicar ou com Tab.</translation>
    </message>
    <message>
        <source>Reviennent aussi à l’arrêt, après 5&#xa0;s sans défiler</source>
        <extracomment>Words::readerStripAtRest() — « Reviennent aussi à l’arrêt, après 5 s sans défiler ».</extracomment>
        <translation>Voltam também em repouso, após 5&#xa0;s sem rolar</translation>
    </message>
    <message>
        <source>Raccourcis</source>
        <extracomment>Words::readerShortcuts() — « Raccourcis » — the card of the reader&apos;s keys: its title, and what the bar&apos;s button that opens it says under the pointer.</extracomment>
        <translation>Atalhos</translation>
    </message>
    <message>
        <source>Naviguer</source>
        <extracomment>Words::shortcutGroup()</extracomment>
        <translation>Navegar</translation>
    </message>
    <message>
        <source>Affichage</source>
        <extracomment>Words::shortcutGroup()</extracomment>
        <translation>Exibição</translation>
    </message>
    <message>
        <source>Zoom</source>
        <extracomment>Words::shortcutGroup()</extracomment>
        <translation>Zoom</translation>
    </message>
    <message>
        <source>Quitter</source>
        <extracomment>Words::shortcutGroup()
----------
Words::trayQuit() — The menu of the icon in the notification area (Windows): close the application.</extracomment>
        <translation>Sair</translation>
    </message>
    <message>
        <source>Page précédente, suivante</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Página anterior, próxima</translation>
    </message>
    <message>
        <source>Page suivante, précédente</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Próxima página, anterior</translation>
    </message>
    <message>
        <source>Défiler</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Rolar</translation>
    </message>
    <message>
        <source>Descendre, remonter d’un écran</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Descer, subir uma tela</translation>
    </message>
    <message>
        <source>Début, fin du chapitre</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Início, fim do capítulo</translation>
    </message>
    <message>
        <source>Première, dernière page</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Primeira, última página</translation>
    </message>
    <message>
        <source>Dernière, première page</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Última, primeira página</translation>
    </message>
    <message>
        <source>Les infos du tome</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>As informações do volume</translation>
    </message>
    <message>
        <source>Les réglages de lecture</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>As configurações de leitura</translation>
    </message>
    <message>
        <source>Ces raccourcis</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Estes atalhos</translation>
    </message>
    <message>
        <source>Zoomer, dézoomer</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Aumentar, diminuir o zoom</translation>
    </message>
    <message>
        <source>Revenir à 100&#x202f;%</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Voltar a 100%</translation>
    </message>
    <message>
        <source>Zoomer à la molette, autour du curseur</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Zoom com a roda, em torno do cursor</translation>
    </message>
    <message>
        <source>Zoomer là où l’on vise</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Zoom onde você aponta</translation>
    </message>
    <message>
        <source>Pincer au pavé tactile</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Pinça no touchpad</translation>
    </message>
    <message>
        <source>Fermer ce qui est ouvert</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Fechar o que estiver aberto</translation>
    </message>
    <message>
        <source>Fermer le lecteur</source>
        <extracomment>Words::shortcutDoes()</extracomment>
        <translation>Fechar o leitor</translation>
    </message>
    <message>
        <source>Espace</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Espaço</translation>
    </message>
    <message>
        <source>Maj</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Shift</translation>
    </message>
    <message>
        <source>Ctrl</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Ctrl</translation>
    </message>
    <message>
        <source>Alt</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Alt</translation>
    </message>
    <message>
        <source>Échap</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Esc</translation>
    </message>
    <message>
        <source>Entrée</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Enter</translation>
    </message>
    <message>
        <source>Tab</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Tab</translation>
    </message>
    <message>
        <source>Menu</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>Menu</translation>
    </message>
    <message>
        <source>Début</source>
        <comment>keyboard key</comment>
        <extracomment>Words::keyName()</extracomment>
        <translation>Home</translation>
    </message>
    <message>
        <source>Fin</source>
        <extracomment>Words::keyName()</extracomment>
        <translation>End</translation>
    </message>
    <message>
        <source>ou</source>
        <extracomment>Words::shortcutOr()</extracomment>
        <translation>ou</translation>
    </message>
    <message>
        <source>double-clic</source>
        <extracomment>Words::doubleClick()</extracomment>
        <translation>duplo clique</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu s’installer&#xa0;: il n’y a rien à afficher.</source>
        <extracomment>Words::notSetUp() — What the shelf says when Leaf could not set itself up: « Leaf n’a pas pu s’installer : il n’y a rien à afficher. » One sentence for each screen that can be asking, since the verb at the end is the screen&apos;s.</extracomment>
        <translation>O Leaf não conseguiu se instalar: não há nada para exibir.</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu s’installer&#xa0;: il n’y a rien à rechercher.</source>
        <extracomment>Words::notSetUp() — The same sentence for the search: « … il n’y a rien à rechercher. »</extracomment>
        <translation>O Leaf não conseguiu se instalar: não há nada para pesquisar.</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu s’installer&#xa0;: il n’y a rien à filtrer.</source>
        <extracomment>Words::notSetUp() — The same sentence for the filters: « … il n’y a rien à filtrer. »</extracomment>
        <translation>O Leaf não conseguiu se instalar: não há nada para filtrar.</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu s’installer&#xa0;: il n’y a rien à reprendre.</source>
        <extracomment>Words::notSetUp() — The same sentence for the « continue reading » band: « … il n’y a rien à reprendre. »</extracomment>
        <translation>O Leaf não conseguiu se instalar: não há nada para retomar.</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu s’installer&#xa0;: il n’y a rien à demander.</source>
        <extracomment>Words::notSetUp() — The same sentence for what asks the server for its state: « … il n’y a rien à demander. »</extracomment>
        <translation>O Leaf não conseguiu se instalar: não há nada para consultar.</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu s’installer&#xa0;: il n’y a rien à lire.</source>
        <extracomment>Words::notSetUp() — The same sentence for the reader: « … il n’y a rien à lire. »</extracomment>
        <translation>O Leaf não conseguiu se instalar: não há nada para ler.</translation>
    </message>
    <message>
        <source>Leaf ne sait pas où est votre bibliothèque.</source>
        <extracomment>Words::noLibrary() — « Leaf ne sait pas où est votre bibliothèque. » — no address at all, which is a setup that never happened rather than a server that is down.</extracomment>
        <translation>O Leaf não sabe onde está a sua biblioteca.</translation>
    </message>
    <message>
        <source>Le serveur est injoignable — %1</source>
        <extracomment>Words::unreachable() — « Le serveur est injoignable — connexion refusée ». The tail is Qt&apos;s own words for the network error, which Qt does translate; only Leaf&apos;s half of the sentence was English.</extracomment>
        <translation>O servidor está inacessível — %1</translation>
    </message>
    <message>
        <source>Ce serveur est plus récent que cette application&#xa0;: mettez Leaf à jour pour le lire.</source>
        <translation>Este servidor é mais recente que este aplicativo: atualize o Leaf para lê-lo.</translation>
    </message>
    <message>
        <source>Ce serveur est trop ancien pour cette application&#xa0;: il faut le mettre à jour.</source>
        <translation>Este servidor é antigo demais para este aplicativo: é preciso atualizá-lo.</translation>
    </message>
    <message>
        <source>Leaf n’a pas pu lire la réponse du serveur&#xa0;: ce n’est pas ce qu’il attend. Le serveur et l’application ne sont sans doute pas de la même version.</source>
        <extracomment>Words::unreadableAnswer() — « Leaf n’a pas pu lire la réponse du serveur… » — an answer that is not the JSON its own contract promises.</extracomment>
        <translation>O Leaf não conseguiu ler a resposta do servidor: não é o que ele espera. O servidor e o aplicativo provavelmente não são da mesma versão.</translation>
    </message>
    <message>
        <source>il manque «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::answerNotUnderstood() — What the client says when the server answered and the answer lacks what it needs, from the machine&apos;s « part: field is missing ». A line that is not in that shape is returned as it came: it was already a sentence.</extracomment>
        <translation>falta “%1”</translation>
    </message>
    <message>
        <source>Leaf n’a pas compris la réponse du serveur&#xa0;: %1 dans «&#xa0;%2&#xa0;». Le serveur et l’application ne sont sans doute pas de la même version&#xa0;: mettez le serveur à jour, puis réessayez. Rien ne se corrige dans cette fiche.</source>
        <extracomment>Words::answerNotUnderstood() — The whole message when a part of the server&apos;s answer is missing or wrong. %1 is what is wrong (« il manque « present » »), %2 the part of the answer it was found in; both stay between quotation marks for whoever has to look for them in the code.</extracomment>
        <translation>O Leaf não entendeu a resposta do servidor: %1 em “%2”. O servidor e o aplicativo provavelmente não são da mesma versão: atualize o servidor e tente de novo. Nada disso se corrige nesta ficha.</translation>
    </message>
    <message>
        <source>La clé a été refusée.</source>
        <extracomment>Words::keyRefused() — « La clé a été refusée. », and what the server said after it when it said anything.</extracomment>
        <translation>A chave foi recusada.</translation>
    </message>
    <message>
        <source>La clé a été refusée&#xa0;: %1</source>
        <extracomment>Words::keyRefused() — « La clé a été refusée : &lt;ce que le serveur a dit&gt; ». %1 is the server&apos;s sentence, in French when the table knows it and as it came otherwise.</extracomment>
        <translation>A chave foi recusada: %1</translation>
    </message>
    <message>
        <source>Le serveur à cette adresse ne se présente pas comme la bibliothèque attendue. Par prudence, Leaf ne lui envoie rien&#xa0;: prévenez la personne qui a installé la bibliothèque.</source>
        <extracomment>Words::certificateMismatch() — « Le serveur à cette adresse ne se présente pas comme la bibliothèque attendue. … » — the pinned certificate, refused, in words for anyone. It offers no way past: a certificate that is not the pinned one is either a server that changed or …</extracomment>
        <translation>O servidor neste endereço não se apresenta como a biblioteca esperada. Por precaução, o Leaf não envia nada a ele: avise quem instalou a biblioteca.</translation>
    </message>
    <message>
        <source>Aucune bibliothèque reliée</source>
        <extracomment>Words::noLibraryLinked() — The screen&apos;s title, its one paragraph, and the names of its two fields.</extracomment>
        <translation>Nenhuma biblioteca vinculada</translation>
    </message>
    <message>
        <source>Ouvrez le lien de liaison sur cet appareil, ou collez-le ici. Un appareil déjà relié peut l’afficher, ou la personne qui a installé la bibliothèque vous le donner.</source>
        <extracomment>Words::linkIntro()</extracomment>
        <translation>Abra o link de vinculação neste dispositivo ou cole-o aqui. Um dispositivo já vinculado pode exibi-lo, ou quem instalou a biblioteca pode passá-lo para você.</translation>
    </message>
    <message>
        <source>Lien de liaison</source>
        <extracomment>Words::linkField()</extracomment>
        <translation>Link de vinculação</translation>
    </message>
    <message>
        <source>leaf://…</source>
        <extracomment>Words::linkPlaceholder() — What the empty field shows: the shape of what goes in it.</extracomment>
        <translation>leaf://…</translation>
    </message>
    <message>
        <source>Nom de cet appareil</source>
        <extracomment>Words::deviceNameField()</extracomment>
        <translation>Nome deste dispositivo</translation>
    </message>
    <message>
        <source>Pré-rempli avec le nom de la machine. C’est celui que le serveur affichera.</source>
        <extracomment>Words::deviceNameHelp()</extracomment>
        <translation>Já preenchido com o nome da máquina. É o que o servidor vai exibir.</translation>
    </message>
    <message>
        <source>Relier à cette bibliothèque</source>
        <extracomment>Words::linkAction() — « Relier » while there is nothing to link to, « Relier à cette bibliothèque » once found.</extracomment>
        <translation>Vincular a esta biblioteca</translation>
    </message>
    <message>
        <source>Relier</source>
        <translation>Vincular</translation>
    </message>
    <message>
        <source>Chercher la bibliothèque</source>
        <extracomment>Words::lookForTheLibrary() — The button of a link that was read and not yet looked for.</extracomment>
        <translation>Procurar a biblioteca</translation>
    </message>
    <message>
        <source>Leaf cherche la bibliothèque à cette adresse…</source>
        <extracomment>Words::lookingForTheLibrary() — Said while the address in the link is being reached, before anything is known of it.</extracomment>
        <translation>O Leaf está procurando a biblioteca neste endereço…</translation>
    </message>
    <message>
        <source>Bibliothèque trouvée&#xa0;: %1</source>
        <extracomment>Words::libraryFound() — « Bibliothèque trouvée : 192.168.1.20 », and under it what was checked and what it holds.</extracomment>
        <translation>Biblioteca encontrada: %1</translation>
    </message>
    <message>
        <source>Vérifiée · %1</source>
        <extracomment>Words::libraryFoundDetail()</extracomment>
        <translation>Verificada · %1</translation>
    </message>
    <message>
        <source>Ce n’est pas un lien de liaison. Collez celui qu’a donné un appareil relié ou la personne qui a installé la bibliothèque&#xa0;: il commence par leaf://.</source>
        <extracomment>Words::notALink() — « Ce n’est pas un lien de liaison. … » — what is not a link is told where one comes from and what it looks like.</extracomment>
        <translation>Isto não é um link de vinculação. Cole o que foi dado por um dispositivo vinculado ou por quem instalou a biblioteca: ele começa com leaf://.</translation>
    </message>
    <message>
        <source>Aucune bibliothèque Leaf ne répond à ce lien depuis cet appareil. Si on vous a donné plusieurs liens, essayez-en un autre.</source>
        <extracomment>Words::noLibraryAnswers() — « Aucune bibliothèque Leaf ne répond à ce lien … » — `device add` gives one link per address the server listens on, and only some of them are reachable from a given device.</extracomment>
        <translation>Nenhuma biblioteca Leaf responde a este link a partir deste dispositivo. Se você recebeu vários links, tente outro.</translation>
    </message>
    <message>
        <source>Ce lien n’est plus valable&#xa0;: demandez-en un nouveau.</source>
        <extracomment>Words::linkNoLongerValid() — « Ce lien n’est plus valable … » — expired, already used, or never issued: the server gives one answer for the three, and so does this.</extracomment>
        <translation>Este link não é mais válido: peça um novo.</translation>
    </message>
    <message>
        <source>Un autre appareil s’appelle déjà %1.</source>
        <extracomment>Words::nameTaken() — « Un autre appareil s’appelle déjà Bureau. » — the code is still good.</extracomment>
        <translation>Outro dispositivo já se chama %1.</translation>
    </message>
    <message>
        <source>Ce nom ne convient pas&#xa0;: de 1 à 40 caractères, sans caractère de contrôle.</source>
        <extracomment>Words::nameNotAccepted() — The server refused the name itself: empty, too long, or holding a control character.</extracomment>
        <translation>Este nome não serve: de 1 a 40 caracteres, sem caracteres de controle.</translation>
    </message>
    <message>
        <source>Trop d’essais ratés depuis cet appareil. Attendez %1.</source>
        <extracomment>Words::tooManyTries() — Failed codes count against the same throttle as wrong keys, and this is said in terms of codes rather than of keys — this device has no key yet.</extracomment>
        <translation>Muitas tentativas falhas a partir deste dispositivo. Aguarde %1.</translation>
    </message>
    <message>
        <source>Trop de clés fausses ont été essayées. Attendez %1.</source>
        <extracomment>Words::tooManyWrongKeys() — « Trop de clés fausses ont été essayées. Attendez 30 secondes. » — the server&apos;s own `Retry-After`, said rather than counted down, because nothing here ticks.</extracomment>
        <translation>Foram tentadas chaves erradas demais. Aguarde %1.</translation>
    </message>
    <message>
        <source>Il n’y a rien de tel ici.</source>
        <extracomment>Words::noSuchThing() — « Il n’y a rien de tel ici. » — a 404 the server did not word itself.</extracomment>
        <translation>Não há nada assim aqui.</translation>
    </message>
    <message>
        <source>Encore %1 avant de redemander.</source>
        <extracomment>Words::waitingBeforeAsking() — « Encore 12 secondes avant de redemander. » — Leaf stopped asking on purpose, and says so, because a screen that has simply gone quiet reads as a screen that is broken.</extracomment>
        <translation>Mais %1 antes de pedir de novo.</translation>
    </message>
    <message>
        <source>Trop de demandes attendent déjà que Leaf ouvre votre bibliothèque.</source>
        <extracomment>Words::tooManyWaiting() — « Trop de demandes attendent déjà que Leaf ouvre votre bibliothèque. »</extracomment>
        <translation>Há pedidos demais esperando o Leaf abrir sua biblioteca.</translation>
    </message>
    <message>
        <source>Un paramètre se donne à part du chemin, pas collé dedans.</source>
        <extracomment>Words::queryBelongsApart() — « Un paramètre se donne à part du chemin, pas collé dedans. » — a caller&apos;s mistake and not a reader&apos;s, but it comes out on the same screens as the rest.</extracomment>
        <translation>Um parâmetro é informado separadamente do caminho, não colado nele.</translation>
    </message>
    <message>
        <source>Mettez une adresse et une clé dans %1, ou dans LEAF_ADDRESS et LEAF_KEY.</source>
        <extracomment>Words::nothingConfigured() — Second line of the message that says there is no library to open: where to put the address and the key. %1 is the settings file; LEAF_ADDRESS and LEAF_KEY are environment variables and keep their names.</extracomment>
        <translation>Informe um endereço e uma chave em %1, ou em LEAF_ADDRESS e LEAF_KEY.</translation>
    </message>
    <message>
        <source>Pas d’adresse pour le serveur. Posez-la dans %1, ou dans LEAF_ADDRESS.</source>
        <extracomment>Words::noAddress() — The client has no server address. %1 is the settings file; LEAF_ADDRESS is an environment variable and keeps its name.</extracomment>
        <translation>Sem endereço para o servidor. Defina-o em %1 ou em LEAF_ADDRESS.</translation>
    </message>
    <message>
        <source>Pas de clé pour le serveur. Posez-la dans %1, dans LEAF_KEY, ou dans le trousseau.</source>
        <extracomment>Words::noKey()</extracomment>
        <translation>Sem chave para o servidor. Defina-a em %1, em LEAF_KEY ou no chaveiro.</translation>
    </message>
    <message>
        <source>%1 est lisible par d’autres que vous, il n’a donc pas été lu du tout. Faites-en un chmod 600.</source>
        <extracomment>Words::readableByOthers() — « … est lisible par d’autres que vous, il n’a donc pas été lu du tout. » A key file anyone can read is a key already given away; Leaf refuses it rather than use it, and says the one command that fixes it.</extracomment>
        <translation>%1 pode ser lido por outras pessoas além de você, por isso não foi lido de forma alguma. Aplique chmod 600 nele.</translation>
    </message>
    <message>
        <source>L’adresse et la clé de cet appareil sont fixées au lancement de Leaf, qui ne peut pas les changer. Demandez à la personne qui a configuré cet appareil de les retirer.</source>
        <extracomment>Words::settingsFromEnvironment() — Said when the client is asked to write its settings while `LEAF_ADDRESS` or `LEAF_KEY` is set. The environment wins for the run; a link written underneath it would stay invisible until the day the environment went away, so nothing is …</extracomment>
        <translation>O endereço e a chave deste dispositivo são definidos quando o Leaf é iniciado, e ele não pode alterá-los. Peça a quem configurou este dispositivo que os remova.</translation>
    </message>
    <message>
        <source>La clé n’a pas pu être retirée du trousseau de la session. Retirez-la à la main, entrée server-key du service Leaf.</source>
        <extracomment>Words::keyringKeptTheKey() — Said when unlinking could not take the key out of the keyring. Everything else is forgotten already; this names the one thing left and where it sits, so it can be removed by hand.</extracomment>
        <translation>Não foi possível remover a chave do chaveiro da sessão. Remova-a manualmente: entrada server-key do serviço Leaf.</translation>
    </message>
    <message>
        <source>Bibliothèque reliée</source>
        <extracomment>Words::linkedLibrary() — The card&apos;s title, and the names of its two lines.</extracomment>
        <translation>Biblioteca vinculada</translation>
    </message>
    <message>
        <source>Cet appareil</source>
        <extracomment>Words::thisDevice()
----------
Words::aboutFact()</extracomment>
        <translation>Este dispositivo</translation>
    </message>
    <message>
        <source>Relié le</source>
        <extracomment>Words::linkedOnLabel()</extracomment>
        <translation>Vinculado em</translation>
    </message>
    <message>
        <source>Renommer</source>
        <extracomment>Words::renameDevice() — What the pencil beside the name does. Never drawn: a screen reader says it.</extracomment>
        <translation>Renomear</translation>
    </message>
    <message>
        <source>Modifier l’adresse</source>
        <extracomment>Words::changeAddress() — « Modifier l’adresse », the shape of what goes in its field, and the button that tries it.</extracomment>
        <translation>Alterar o endereço</translation>
    </message>
    <message>
        <source>https://…</source>
        <extracomment>Words::addressPlaceholder()</extracomment>
        <translation>https://…</translation>
    </message>
    <message>
        <source>Essayer cette adresse</source>
        <extracomment>Words::tryThisAddress()</extracomment>
        <translation>Testar este endereço</translation>
    </message>
    <message>
        <source>Leaf essaie la clé de cet appareil à cette adresse…</source>
        <extracomment>Words::tryingTheAddress() — Said while the key is tried at the new address, before anything is known of it.</extracomment>
        <translation>O Leaf está testando a chave deste dispositivo neste endereço…</translation>
    </message>
    <message>
        <source>Ce n’est pas une adresse de bibliothèque. Elle s’écrit comme https://leaf.exemple.fr.</source>
        <extracomment>Words::notAnAddress() — What was typed is not an address a library can be at.</extracomment>
        <translation>Este não é um endereço de biblioteca. Ele se escreve como https://leaf.exemplo.com.br.</translation>
    </message>
    <message>
        <source>Vers une autre machine, l’adresse d’une bibliothèque commence par https://.</source>
        <extracomment>Words::httpsElsewhere() — « Vers une autre machine, l’adresse d’une bibliothèque commence par https://. » — plain http only ever on the loopback; what an address looks like, not why.</extracomment>
        <translation>Para outra máquina, o endereço de uma biblioteca começa com https://.</translation>
    </message>
    <message>
        <source>La bibliothèque à cette adresse ne connaît pas la clé de cet appareil&#xa0;: ce n’est pas la même. L’adresse n’a pas changé.</source>
        <extracomment>Words::keyUnknownThere() — The new address answered, and did not know this device&apos;s key: not the same library, or not this device&apos;s. Nothing is written.</extracomment>
        <translation>A biblioteca neste endereço não conhece a chave deste dispositivo: não é a mesma. O endereço não mudou.</translation>
    </message>
    <message>
        <source>Délier cet appareil</source>
        <extracomment>Words::unlinkDevice() — « Délier cet appareil » and its confirmation: the question, what goes, how to come back, what to do when the server does not answer, and the button.</extracomment>
        <translation>Desvincular este dispositivo</translation>
    </message>
    <message>
        <source>Délier cet appareil&#xa0;?</source>
        <extracomment>Words::unlinkQuestion()</extracomment>
        <translation>Desvincular este dispositivo?</translation>
    </message>
    <message>
        <source>Sa clé est retirée du serveur&#xa0;: %1 ne pourra plus lire la bibliothèque. Rien n’est supprimé de la bibliothèque, et la progression reste sur le serveur.</source>
        <extracomment>Words::unlinkWhat()</extracomment>
        <translation>A chave dele é removida do servidor: %1 não poderá mais ler a biblioteca. Nada é apagado da biblioteca, e o progresso continua no servidor.</translation>
    </message>
    <message>
        <source>cet appareil</source>
        <extracomment>Words::unlinkWhat()</extracomment>
        <translation>este dispositivo</translation>
    </message>
    <message>
        <source>Pour revenir, il faudra un nouveau code.</source>
        <extracomment>Words::unlinkComeBack()</extracomment>
        <translation>Para voltar, será preciso um novo código.</translation>
    </message>
    <message>
        <source>Cet appareil oubliera la bibliothèque. Si le serveur ne répond pas, demandez à la personne qui l’a installée de retirer %1 de la liste des appareils de la bibliothèque.</source>
        <extracomment>Words::unlinkIfSilent()</extracomment>
        <translation>Este dispositivo vai esquecer a biblioteca. Se o servidor não responder, peça a quem a instalou que remova %1 da lista de dispositivos da biblioteca.</translation>
    </message>
    <message>
        <source>Cet appareil a oublié la bibliothèque, mais le serveur n’a pas confirmé&#xa0;: demandez à la personne qui l’a installée de retirer %1 de la liste des appareils de la bibliothèque.</source>
        <extracomment>Words::unlinkedWithoutTheServer() — The link screen, after an unlinking the server did not confirm — it did not answer, or the client was holding back and never asked: the key may still work there.</extracomment>
        <translation>Este dispositivo esqueceu a biblioteca, mas o servidor não confirmou: peça a quem a instalou que remova %1 da lista de dispositivos da biblioteca.</translation>
    </message>
    <message>
        <source>Cet appareil a oublié la bibliothèque. Il y entrait avec une ancienne clé, que le serveur ne peut pas retirer seul&#xa0;: demandez à la personne qui a installé la bibliothèque de la supprimer.</source>
        <extracomment>Words::unlinkedAnOldKey() — The link screen, after an unlinking the server refused with a 409: this device came in with a key from `LEAF_KEYS`, which no device command removes — only the file does. The README says how; the screen says who.</extracomment>
        <translation>Este dispositivo esqueceu a biblioteca. Ele entrava nela com uma chave antiga, que o servidor não consegue remover sozinho: peça a quem instalou a biblioteca que a exclua.</translation>
    </message>
    <message>
        <source>Délier</source>
        <extracomment>Words::unlinkGo()</extracomment>
        <translation>Desvincular</translation>
    </message>
    <message>
        <source>Cet appareil a été retiré de la bibliothèque. Reliez-le de nouveau pour la lire.</source>
        <extracomment>Words::deviceRevoked() — « Cet appareil a été retiré de la bibliothèque. … » — the link screen, opened because the server no longer knows this device&apos;s key: `device revoke` was run.</extracomment>
        <translation>Este dispositivo foi removido da biblioteca. Vincule-o de novo para lê-la.</translation>
    </message>
    <message>
        <source>La bibliothèque ne reconnaît plus la clé de cet appareil. Elle est fixée au lancement de Leaf, qui ne peut pas l’oublier&#xa0;: demandez à la personne qui a configuré cet appareil de la retirer, puis reliez-le.</source>
        <extracomment>Words::revokedUnderEnvironment() — The same refusal for a key the environment set, which Leaf does not erase.</extracomment>
        <translation>A biblioteca não reconhece mais a chave deste dispositivo. Ela é definida quando o Leaf é iniciado, e ele não pode esquecê-la: peça a quem configurou este dispositivo que a remova e depois vincule-o.</translation>
    </message>
    <message>
        <source>La demande a été interrompue parce que l’adresse de la bibliothèque a changé. Elle n’est peut-être pas arrivée&#xa0;: refaites-la.</source>
        <extracomment>Words::cutShortByANewPin() — A command cancelled because the pin changed under it, and not by anything the server said: it may have arrived, and it may not.</extracomment>
        <translation>O pedido foi interrompido porque o endereço da biblioteca mudou. Talvez ele não tenha chegado: refaça-o.</translation>
    </message>
    <message>
        <source>Relier un autre appareil</source>
        <extracomment>Words::relayAnother() — « Relier un autre appareil » — the button, and the panel it opens: what to do with the link, how long it lasts, and the one action this client has for it.</extracomment>
        <translation>Vincular outro dispositivo</translation>
    </message>
    <message>
        <source>Ouvrez ce lien sur l’appareil à relier, ou scannez le code QR. Valable 10&#xa0;minutes, une seule fois.</source>
        <extracomment>Words::relayIntro()</extracomment>
        <translation>Abra este link no dispositivo a vincular ou escaneie o QR code. Válido por 10&#xa0;minutos, uma única vez.</translation>
    </message>
    <message>
        <source>Copier</source>
        <extracomment>Words::copyTheLink()
----------
Words::keyCopy() — The button that copies the recovery key.</extracomment>
        <translation>Copiar</translation>
    </message>
    <message>
        <source>Copié</source>
        <extracomment>Words::linkCopied() — Said in place of « Copier » for a moment, so that a click that worked looks like one.</extracomment>
        <translation>Copiado</translation>
    </message>
    <message>
        <source>Valable encore %1:%2 · une seule fois</source>
        <extracomment>Words::relayTimeLeft() — « Valable encore 9:42 · une seule fois » — minutes and seconds, the way a timer reads.</extracomment>
        <translation>Válido por mais %1:%2 · uma única vez</translation>
    </message>
    <message>
        <source>%1 relié</source>
        <extracomment>Words::deviceRelayed() — Said when a device has just been linked with the code: « Salon relié ». %1 is the name of the device.</extracomment>
        <translation>%1 vinculado</translation>
    </message>
    <message>
        <source>Ce lien fonctionne sur le même réseau que la bibliothèque.</source>
        <extracomment>Words::relaySameNetwork() — Under a link the server built from one of its own network addresses, there being no public one: it opens the library from the same network and nowhere else.</extracomment>
        <translation>Este link funciona na mesma rede da biblioteca.</translation>
    </message>
    <message>
        <source>Cette bibliothèque n’est accessible que depuis cet ordinateur.</source>
        <extracomment>Words::onlyThisComputer() — In place of « Relier un autre appareil » and « Délier cet appareil », when the server says nobody else reaches it. Plain words, and nothing more: a person on the machine that runs the library was once shown 127.0.0.1, a tunnel, sudo and …</extracomment>
        <translation>Esta biblioteca só pode ser acessada a partir deste computador.</translation>
    </message>
    <message>
        <source>Ce lien n’est plus valable. Demandez-en un autre.</source>
        <extracomment>Words::relayRanOut() — The code ran out, or was withdrawn elsewhere, before anybody used it.</extracomment>
        <translation>Este link não é mais válido. Peça outro.</translation>
    </message>
    <message>
        <source>Un autre lien</source>
        <extracomment>Words::anotherLink() — Another code, for a panel whose code ran out.</extracomment>
        <translation>Outro link</translation>
    </message>
    <message>
        <source>Fermer</source>
        <extracomment>Words::closeThePanel()
----------
Words::closeWhoReads() — The cross of « Qui lit ? », opened from the bar by a profile free to stay where it is.
----------
Words::closeIt() — « Fermer » — the frame&apos;s button when there is nothing left to import.</extracomment>
        <translation>Fechar</translation>
    </message>
    <message>
        <source>Importer</source>
        <extracomment>Words::importing() — « Importer » — the dialog&apos;s own name, and the bar button&apos;s.
----------
Words::importIt() — « Importer » — the third step&apos;s button, the one that starts the transfer.
----------
Words::mayImport() — Right to import.
----------
Words::importVolumes() — « Importer 2 tomes » — the button, counting what will travel. « Importer » alone when no volume travels and something still will be written: a declaration that changed.</extracomment>
        <translation>Importar</translation>
    </message>
    <message>
        <source>Déposez des dossiers ou des CBZ</source>
        <extracomment>Words::dropFilesHere() — « Déposez vos fichiers ici », and underneath, how. The second line exists because the first one alone leaves a reader wondering whether the window is the target or the box is.</extracomment>
        <translation>Solte pastas ou CBZ</translation>
    </message>
    <message numerus="yes">
        <source>%n fichier(s) à envoyer · %1</source>
        <extracomment>Words::toSendTotal() — The total under the import list: « 12 fichiers à envoyer · 340 Mio ». %n is the number of files, %1 their size.</extracomment>
        <translation>
            <numerusform>%n arquivo a enviar · %1</numerusform>
            <numerusform>%n arquivos a enviar · %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Prêt à envoyer&#xa0;: %n tome(s)</source>
        <extracomment>Words::recapTitle() — The third step, « Envoyer »: what is about to travel, said once at the top and then line by line, and the same frame once a line has gone. Volumes, which is what a reader counts: the archives are what a folder holds that is sent. Words::recapTitle() — Title of the recap before sending: « Prêt à envoyer : 12 tomes ». %n is the number of volumes.</extracomment>
        <translation>
            <numerusform>Pronto para enviar: %n volume</numerusform>
            <numerusform>Pronto para enviar: %n volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%1 · %n série(s) · rien n’a encore été envoyé</source>
        <extracomment>Words::recapAbout() Words::recapAbout() — Under the title of the recap: « 340 Mio · 4 séries · rien n’a encore été envoyé ». %1 is the size, %n the number of series.</extracomment>
        <translation>
            <numerusform>%1 · %n série · nada foi enviado ainda</numerusform>
            <numerusform>%1 · %n séries · nada foi enviado ainda</numerusform>
        </translation>
    </message>
    <message>
        <source>Voici ce que le serveur va recevoir, tel que vous l’avez réglé à l’étape précédente. Aucune case à cocher ici&#xa0;: tout ce qui est dans la liste part.</source>
        <extracomment>Words::recapExplains()</extracomment>
        <translation>Veja o que o servidor vai receber, do jeito que você ajustou na etapa anterior. Nenhuma caixa para marcar aqui: tudo o que está na lista será enviado.</translation>
    </message>
    <message>
        <source>Tomes</source>
        <extracomment>Words::recapVolumes()
----------
Words::tab()
----------
Words::arcsUnit()
----------
Words::orderUnit() — « Œuvre entière », « Tomes », « Chapitres » — a step&apos;s unit, &quot;&quot;, &quot;VOLUME&quot; or &quot;CHAPTER&quot;.</extracomment>
        <translation>Volumes</translation>
    </message>
    <message>
        <source>État</source>
        <extracomment>Words::recapState()
----------
Words::aboutFact()</extracomment>
        <translation>Estado</translation>
    </message>
    <message>
        <source>Choisi à l’étape 1. Chaque page est comparée à l’arrivée, modifications de l’étape 2 comprises&#xa0;; un tome qui diffère n’est pas installé. Plus long, plus sûr.</source>
        <extracomment>Words::recapVerifies() — Under the checking box of the third step, which only recalls what the first chose.</extracomment>
        <translation>Escolhido na etapa 1. Cada página é comparada na chegada, inclusive as alterações da etapa 2; um volume que diferir não é instalado. Mais demorado, mais seguro.</translation>
    </message>
    <message>
        <source>Importer tout</source>
        <extracomment>Words::importAll() — « Importer tout » — the button that sends every line not yet going nor done.</extracomment>
        <translation>Importar tudo</translation>
    </message>
    <message>
        <source>Terminer</source>
        <extracomment>Words::finishIt() — « Terminer » — that same button once every line has arrived: it closes the window.
----------
Words::keyDone() — The button that closes the recovery key window.</extracomment>
        <translation>Concluir</translation>
    </message>
    <message numerus="yes">
        <source>Envoi en cours&#xa0;: %n tome(s) sur %1</source>
        <extracomment>Words::sendingTitle() — « Envoi en cours : 69 tomes sur 79 » and « 3,1 Gio sur 7,5 Gio » — the banner once a line has gone. Words::sendingTitle() — Title while the import uploads: « Envoi en cours : 4 tomes sur 12 ». %n is the volumes done, %1 the volumes in all.</extracomment>
        <translation>
            <numerusform>Enviando: %n volume de %1</numerusform>
            <numerusform>Enviando: %n volumes de %1</numerusform>
        </translation>
    </message>
    <message>
        <source>Le bouton rond de chaque ligne lance, met en pause (vraiment) ou reprend. ✕ remet la ligne à 0&#xa0;: elle reste dans la liste et peut être relancée.</source>
        <extracomment>Words::sendingExplains()</extracomment>
        <translation>O botão redondo de cada linha inicia, pausa (de verdade) ou retoma. ✕ zera a linha: ela continua na lista e pode ser reiniciada.</translation>
    </message>
    <message numerus="yes">
        <source>Envoi terminé&#xa0;: %n tome(s)</source>
        <extracomment>Words::sentTitle() — « Envoi terminé : 79 tomes », or « Envoi interrompu : 69 tomes sur 79 » when a line did not arrive.</extracomment>
        <translation>
            <numerusform>Envio concluído: %n volume</numerusform>
            <numerusform>Envio concluído: %n volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Envoi interrompu&#xa0;: %n tome(s) sur %1</source>
        <extracomment>Words::sentTitle() — « Envoi terminé : 79 tomes », or « Envoi interrompu : 69 tomes sur 79 » when a line did not arrive. Words::sentTitle() — Title of an upload that stopped before the end: « Envoi interrompu : 4 tomes sur 12 ». %n is the volumes done, %1 the volumes in all.</extracomment>
        <translation>
            <numerusform>Envio interrompido: %n volume de %1</numerusform>
            <numerusform>Envio interrompido: %n volumes de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%1 envoyés · %n ligne(s) en échec</source>
        <extracomment>Words::sentAbout() — Under the title of a finished upload: « 340 Mio envoyés », with the lines that failed after it when there are some: « 340 Mio envoyés · 2 lignes en échec ». %1 is the size, %n the number of failed lines.</extracomment>
        <translation>
            <numerusform>%1 enviados · %n linha com falha</numerusform>
            <numerusform>%1 enviados · %n linhas com falha</numerusform>
        </translation>
    </message>
    <message>
        <source>%1 envoyés</source>
        <extracomment>Words::sentAbout() — Under the title of a finished upload with no failure: « 340 Mio envoyés ». %1 is the size.</extracomment>
        <translation>%1 enviados</translation>
    </message>
    <message>
        <source>Importer tout lance l’envoi. Vous pourrez fermer la fenêtre&#xa0;: il continue.</source>
        <extracomment>Words::recapFoot() — The foot&apos;s sentence before and after a line has gone.</extracomment>
        <translation>Importar tudo inicia o envio. Você poderá fechar a janela: ele continua.</translation>
    </message>
    <message>
        <source>Vous pouvez fermer cette fenêtre&#xa0;: l’envoi continue.</source>
        <extracomment>Words::sendingFoot()</extracomment>
        <translation>Você pode fechar esta janela: o envio continua.</translation>
    </message>
    <message>
        <source>%1&#xa0;%</source>
        <extracomment>Words::percentSent() — How much of an upload is done: « 42 % ». %1 is the number; the space before the sign is a non-breaking one, and the language writes it, or not, as it writes percentages.</extracomment>
        <translation>%1%</translation>
    </message>
    <message numerus="yes">
        <source>%n édition(s)</source>
        <extracomment>Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card&apos;s own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …
----------
Words::seriesHolds() — A series of chapters in a list: « 2 éditions · 120 chapitres · 1,2 Gio ».
----------
Words::seriesHolds() — A series of volumes and chapters in a list: « 2 éditions · 14 éléments · 1,2 Gio ».
----------
Words::seriesHolds() — A series in a list: « 2 éditions · 76 tomes · 1,2 Gio ».
----------
Words::editions() — « 2 éditions » — what the switcher offers. Never drawn below two: there is nothing to choose between when a work has one edition, and an implicit edition has no name to show.
----------
Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.</extracomment>
        <translation>
            <numerusform>%n edição</numerusform>
            <numerusform>%n edições</numerusform>
        </translation>
    </message>
    <message>
        <source>JSON Leaf lu</source>
        <extracomment>Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card&apos;s own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …</extracomment>
        <translation>JSON do Leaf lido</translation>
    </message>
    <message>
        <source>ComicInfo.xml lu</source>
        <extracomment>Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card&apos;s own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …</extracomment>
        <translation>ComicInfo.xml lido</translation>
    </message>
    <message>
        <source>En attente · %1</source>
        <extracomment>Words::lineQueued() — The state of a line of the import that waits its turn, before what the line is about: « En attente · 3 séries ». %1 is that description.</extracomment>
        <translation>Na fila · %1</translation>
    </message>
    <message>
        <source>En pause · %1</source>
        <extracomment>Words::linePaused() — The state of a line of the import that is paused, before what the line is about: « En pause · 3 séries ». %1 is that description.</extracomment>
        <translation>Pausada · %1</translation>
    </message>
    <message>
        <source>Remise à zéro…</source>
        <extracomment>Words::lineResetting() — A line put back to zero, until the server has answered again.</extracomment>
        <translation>Zerando…</translation>
    </message>
    <message>
        <source>Envoyer cette ligne</source>
        <extracomment>Words::lineStart() — The tooltips of the three marks of a line: send it, stop it, put it back to zero.</extracomment>
        <translation>Enviar esta linha</translation>
    </message>
    <message>
        <source>Mettre en pause</source>
        <extracomment>Words::lineStop()</extracomment>
        <translation>Pausar</translation>
    </message>
    <message>
        <source>Relancer</source>
        <extracomment>Words::lineRetry()</extracomment>
        <translation>Tentar de novo</translation>
    </message>
    <message>
        <source>Remettre à zéro</source>
        <extracomment>Words::lineCancel()</extracomment>
        <translation>Zerar</translation>
    </message>
    <message numerus="yes">
        <source>%n fichier(s) déjà dans la bibliothèque, non renvoyé(s)</source>
        <extracomment>Words::heldNotResent() — « 12 fichiers déjà dans la bibliothèque, non renvoyés » — empty when none is. %n is how many files.</extracomment>
        <translation>
            <numerusform>%n arquivo já na biblioteca, não reenviado</numerusform>
            <numerusform>%n arquivos já na biblioteca, não reenviados</numerusform>
        </translation>
    </message>
    <message>
        <source>Complet</source>
        <extracomment>Words::readHow() — How a whole card was read — « Complet » (its own JSON), « ComicInfo » (a ComicInfo.xml), « Nu » (nothing).</extracomment>
        <translation>Completo</translation>
    </message>
    <message>
        <source>Nu</source>
        <translation>Básico</translation>
    </message>
    <message numerus="yes">
        <source>%1 existe déjà dans la bibliothèque&#xa0;: %n tome(s) sur %2. Cet apport sera traité comme un réimport.</source>
        <extracomment>Words::heldNamed() — « Blue Period existe déjà dans la bibliothèque : 3 tomes sur 14. Cet apport sera traité comme un réimport. » %1 is the series&apos; name, %n the volumes the library already holds, %2 the volumes the drop holds.</extracomment>
        <translation>
            <numerusform>%1 já existe na biblioteca: %n volume de %2. Este envio será tratado como uma reimportação.</numerusform>
            <numerusform>%1 já existe na biblioteca: %n volumes de %2. Este envio será tratado como uma reimportação.</numerusform>
        </translation>
    </message>
    <message>
        <source>Lecture</source>
        <comment>import step</comment>
        <extracomment>Words::lineCounting() — What a line of the choosing step says of its own count: « Vérification · 6 / 14 » while the walk hashes, « Lecture · 6 / 14 » while it only reads, and bare « 6 / 14 » when the line has no room for the word (`brief`). Said over the line and …
----------
Words::reading() — « Lecture · 23/50 tomes » — the same count when no checksum is computed. The walk still opens every archive to read what it says about itself, which takes long enough on a real series to need a count, and is not a verification: « …</extracomment>
        <translation>Leitura</translation>
    </message>
    <message>
        <source>Vérifié</source>
        <extracomment>Words::lineChecked() — « Vérifié · 14 / 14 » once a walk that hashed is over, « Lu · 14 / 14 » when it did not; bare « 14 / 14 » when brief.</extracomment>
        <translation>Verificado</translation>
    </message>
    <message>
        <source>Pages non vérifiées</source>
        <extracomment>Words::lineCheckedFileOnly() — What the same line says when a walk that hashed could not hash the pages of some archive of the folder: « Fichier vérifié, pages non vérifiées », and « Pages non vérifiées » when brief. Never « Vérifié », which would say the pages that a …</extracomment>
        <translation>Páginas não verificadas</translation>
    </message>
    <message>
        <source>Fichier vérifié, pages non vérifiées</source>
        <translation>Arquivo verificado, páginas não verificadas</translation>
    </message>
    <message numerus="yes">
        <source>Vérification&#xa0;: %n tome(s) sur %1</source>
        <extracomment>Words::checkingAll() — « Vérification : 37 tomes sur 120 » over the whole drop — the one line that says why « Suivant » is not yet there. %n is the volumes checked, %1 the volumes in all.</extracomment>
        <translation>
            <numerusform>Verificação: %n volume de %1</numerusform>
            <numerusform>Verificação: %n volumes de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture&#xa0;: %n tome(s) sur %1</source>
        <extracomment>Words::checkingAll() — « Lecture : 37 tomes sur 120 » over the whole drop when nothing is verified by fingerprint — the one line that says why « Suivant » is not yet there. %n is the volumes read, %1 the volumes in all.</extracomment>
        <translation>
            <numerusform>Leitura: %n volume de %1</numerusform>
            <numerusform>Leitura: %n volumes de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture en cours&#xa0;: %n série(s) sur %1</source>
        <extracomment>Words::readingAll() — « Lecture en cours : 2 séries sur 5 » — before any folder has said how many volumes it holds. Words::readingAll() — The one line over the folders being read: « Lecture en cours : 3 séries sur 8 ». %n is the folders read, %1 the folders to read in all.</extracomment>
        <translation>
            <numerusform>Leitura em andamento: %n série de %1</numerusform>
            <numerusform>Leitura em andamento: %n séries de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Prêt&#xa0;: %n série(s) à importer</source>
        <extracomment>Words::readyAll() — The one line over the folders once everything is read: « Prêt : 8 séries à importer ». %n is the number of series.</extracomment>
        <translation>
            <numerusform>Pronto: %n série para importar</numerusform>
            <numerusform>Pronto: %n séries para importar</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>À vous de dire&#xa0;: %n série(s)</source>
        <extracomment>Words::decidingAll() — « À vous de dire : 2 séries » — what the drop still asks, once it is all read. %n is the number of series waiting for a decision.</extracomment>
        <translation>
            <numerusform>Sua decisão: %n série</numerusform>
            <numerusform>Sua decisão: %n séries</numerusform>
        </translation>
    </message>
    <message>
        <source>Suivant s’active à la fin</source>
        <extracomment>Words::startWaits() — « Suivant s’active à la fin » — beside the count, for as long as it counts.</extracomment>
        <translation>Avançar é ativado no fim</translation>
    </message>
    <message>
        <source>Disponible quand tout est lu et vérifié</source>
        <extracomment>Words::startWaitsHint() — What the greyed « Suivant » says when it is hovered.</extracomment>
        <translation>Disponível quando tudo for lido e verificado</translation>
    </message>
    <message numerus="yes">
        <source>Déjà lu, %n élément(s)</source>
        <extracomment>Words::readSoFar() — « Déjà lu, 3 éléments » — over the cards of what was dropped. Words::readSoFar() — Under the drop zone while folders are still being read: « Déjà lu, 12 éléments ». %n is the number of items read so far.</extracomment>
        <translation>
            <numerusform>Já lido: %n item</numerusform>
            <numerusform>Já lido: %n itens</numerusform>
        </translation>
    </message>
    <message>
        <source>Tout passe par la vérification&#xa0;: rien n’est écrit avant d’avoir été vu.</source>
        <extracomment>Words::everythingIsChecked() — The footer&apos;s sentence while the cards are shown: nothing is written before it was seen.</extracomment>
        <translation>Tudo passa pela verificação: nada é gravado antes de ser visto.</translation>
    </message>
    <message>
        <source>Vider</source>
        <extracomment>Words::emptyTheQueue() — « Vider » — gives up what was dropped and goes back to the empty drop zone.</extracomment>
        <translation>Esvaziar</translation>
    </message>
    <message>
        <source>Depuis votre gestionnaire de fichiers, n’importe où sur la fenêtre</source>
        <extracomment>Words::dropHow()</extracomment>
        <translation>Do seu gerenciador de arquivos, em qualquer lugar da janela</translation>
    </message>
    <message>
        <source>Aucun octet n’est envoyé à cette étape. Leaf lit d’abord, propose ensuite, et ne range qu’après votre accord.</source>
        <extracomment>Words::chooseReassurance() — Under the drop zone: nothing leaves the machine on the choosing step.</extracomment>
        <translation>Nenhum byte é enviado nesta etapa. O Leaf primeiro lê, depois propõe e só guarda com o seu acordo.</translation>
    </message>
    <message>
        <source>On importe %1 séries au plus à la fois.</source>
        <extracomment>Words::importLimit() — Under the drop zone: the most series one import takes. %1 is the number, the server&apos;s limit of imports open at once.</extracomment>
        <translation>Dá para importar no máximo %1 séries de uma vez.</translation>
    </message>
    <message>
        <source>dossier · %1</source>
        <extracomment>Words::folderCount() — At the end of a folder&apos;s line in the list of an import: it is a folder of the drop, not a universe, and holds %1 series.</extracomment>
        <translation>pasta · %1</translation>
    </message>
    <message>
        <source>Revenir en arrière</source>
        <extracomment>Words::goBack()
----------
Words::appShortcut()</extracomment>
        <translation>Voltar</translation>
    </message>
    <message>
        <source>Suivant</source>
        <extracomment>Words::next() — « Suivant » — the way on from the first step and from the second.</extracomment>
        <translation>Avançar</translation>
    </message>
    <message>
        <source>Précédent</source>
        <extracomment>Words::previous() — « Précédent » — the way back from the second step and from the third.</extracomment>
        <translation>Anterior</translation>
    </message>
    <message>
        <source>Vérification</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Verificação</translation>
    </message>
    <message>
        <source>À vous de dire</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Sua decisão</translation>
    </message>
    <message>
        <source>Prêt</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Pronto</translation>
    </message>
    <message>
        <source>Envoi en cours</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Enviando</translation>
    </message>
    <message>
        <source>Rangement</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Organizando</translation>
    </message>
    <message>
        <source>Envoyé</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Enviado</translation>
    </message>
    <message>
        <source>En pause</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>Pausada</translation>
    </message>
    <message>
        <source>Échec</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
----------
Words::failedChip() — « Échec » — the chip of a card refused, on its line, in place of how its values were said: a card that will never go has no values worth weighing.</extracomment>
        <translation>Falha</translation>
    </message>
    <message>
        <source>À vérifier</source>
        <extracomment>Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.</extracomment>
        <translation>A verificar</translation>
    </message>
    <message>
        <source>%1 sur %2</source>
        <extracomment>Words::howFar() — « 12,0 Mio sur 128,0 Mio » — how far one file has got, in `size`&apos;s own units rather than a vocabulary of its own.
----------
Words::heldOutOf() — « 29 sur 30 » — what this library holds of what the edition runs to.</extracomment>
        <translation>%1 de %2</translation>
    </message>
    <message>
        <source>Nouvelle tentative dans %1 s</source>
        <extracomment>Words::tryingAgainIn() — « Nouvelle tentative dans 8 s » — said, because a queue that retries in silence is a queue that looks stuck.</extracomment>
        <translation>Nova tentativa em %1 s</translation>
    </message>
    <message>
        <source>Aucune série ne correspond. Un fichier seul rejoint une série existante&#xa0;; pour en créer une, déposez le dossier.</source>
        <extracomment>Words::noSeriesForThisFile() — « Aucune série ne correspond. Un fichier seul rejoint une série existante ; pour en créer une, déposez le dossier. » The honest answer, and the one that teaches the model rather than pretending a single file can create anything.</extracomment>
        <translation>Nenhuma série corresponde. Um arquivo avulso entra em uma série existente; para criar uma, solte a pasta.</translation>
    </message>
    <message>
        <source>Pause</source>
        <extracomment>Words::pauseIt() — « Pause », « Reprendre », « Abandonner » — the three things a row can be told. The third is worded apart on purpose: it is the only one that throws something away.</extracomment>
        <translation>Pausar</translation>
    </message>
    <message>
        <source>Abandonner</source>
        <extracomment>Words::abandonIt()</extracomment>
        <translation>Abandonar</translation>
    </message>
    <message>
        <source>une décision</source>
        <extracomment>Words::decisionsWaiting() — « 3 décisions » / « une décision » — what the bar&apos;s button says while the dialog is shut. A transfer that finished and a question nobody saw look the same from there.</extracomment>
        <translation>uma decisão</translation>
    </message>
    <message>
        <source>%1 décisions</source>
        <translation>%1 decisões</translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s) envoyé(s)</source>
        <extracomment>Words::whatLanded() — The first fact about what an upload put on the server: « 12 tomes envoyés ». %n is the number of volumes.</extracomment>
        <translation>
            <numerusform>%n volume enviado</numerusform>
            <numerusform>%n volumes enviados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n encore à venir</source>
        <extracomment>Words::whatLanded() — « 38 tomes envoyés · 2 encore à venir · 1 mal arrivé » — what a commit did, and what it could not. Said even when everything went home, because « rien à signaler » and a row that simply stopped saying anything look the same.</extracomment>
        <translation>
            <numerusform>%n ainda por vir</numerusform>
            <numerusform>%n ainda por vir</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n mal arrivé(s)</source>
        <extracomment>Words::whatLanded() — « 38 tomes envoyés · 2 encore à venir · 1 mal arrivé » — what a commit did, and what it could not. Said even when everything went home, because « rien à signaler » and a row that simply stopped saying anything look the same.</extracomment>
        <translation>
            <numerusform>%n chegou com problema</numerusform>
            <numerusform>%n chegaram com problema</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n déjà là et non annoncé(s)</source>
        <extracomment>Words::whatLanded() — « 38 tomes envoyés · 2 encore à venir · 1 mal arrivé » — what a commit did, and what it could not. Said even when everything went home, because « rien à signaler » and a row that simply stopped saying anything look the same.</extracomment>
        <translation>
            <numerusform>%n já estava lá e não foi anunciado</numerusform>
            <numerusform>%n já estavam lá e não foram anunciados</numerusform>
        </translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» n’a pas pu être lu.</source>
        <extracomment>Words::couldNotBeRead() — « « Tome 7.cbz » n&apos;a pas pu être lu. » — the local file went away, or turned unreadable, between the moment it was chosen and the moment its bytes were wanted.</extracomment>
        <translation>“%1” não pôde ser lido.</translation>
    </message>
    <message>
        <source>Le nettoyage de %1 a échoué&#xa0;: ses octets restent sur le serveur.</source>
        <extracomment>Words::couldNotCleanUp() — « Le nettoyage de Koro a échoué : ses octets restent sur le serveur. » — `abandon()`&apos;s own `Row::trouble`, on the rare occasion its `DELETE` got a refusal rather than the 204 the contract otherwise promises. The row is reinserted, …</extracomment>
        <translation>A limpeza de %1 falhou: os bytes dele continuam no servidor.</translation>
    </message>
    <message>
        <source>Accepter</source>
        <extracomment>Words::acceptCreations() — « Accepter » — the answer to the list of what an import would create.</extracomment>
        <translation>Aceitar</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est déjà dans la bibliothèque — le ranger ici l’y déplacera.</source>
        <extracomment>Words::alreadyElsewhere() — « « Elfes » est déjà dans « Mangas » — le ranger ici l&apos;y déplacera » — the sixth case of an import, said in full because every part of it matters: what is already there, where it is, and what ticking the box would do to it. The folder is …</extracomment>
        <translation>“%1” já está na biblioteca — guardá-lo aqui o moverá para cá.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est déjà dans «&#xa0;%2&#xa0;» — le ranger ici l’y déplacera.</source>
        <extracomment>Words::alreadyElsewhere() — « « Elfes » est déjà dans « Mangas » — le ranger ici l&apos;y déplacera » — the sixth case of an import, said in full because every part of it matters: what is already there, where it is, and what ticking the box would do to it. The folder is …</extracomment>
        <translation>“%1” já está em “%2” — guardá-lo aqui o moverá para cá.</translation>
    </message>
    <message>
        <source>Vérifier que chaque tome arrive intact</source>
        <extracomment>Words::verifyEachFile() — « Vérifier que chaque tome arrive intact », and what that means in full. The label said « Vérifier chaque fichier », which does not say **against what** — and the person who asked for the option had to ask what it did. A checkbox whose own …</extracomment>
        <translation>Verificar se cada volume chega intacto</translation>
    </message>
    <message>
        <source>Calcule l’empreinte de chaque page avant l’envoi et la recompare à l’arrivée, y compris après les modifications de la phase 2. Plus long à préparer.</source>
        <extracomment>Words::verifyingMeans()</extracomment>
        <translation>Calcula a impressão digital de cada página antes do envio e a compara de novo na chegada, inclusive após as alterações da fase 2. Mais demorado para preparar.</translation>
    </message>
    <message>
        <source>ou choisir</source>
        <extracomment>Words::chooseLead() — « ou choisir » — the verb, said once and in faint ink, for the two pickers under it. Two buttons each carrying their own verb read as two unrelated commands competing under the invitation to drop. One verb and two objects read as one idea …</extracomment>
        <translation>ou escolher</translation>
    </message>
    <message>
        <source>Choisir des fichiers…</source>
        <extracomment>Words::chooseFiles() — « Des fichiers » — the other way in, for a reader who does not drag. The title is the picker window&apos;s own, which on this desktop is the only place it shows.</extracomment>
        <translation>Escolher arquivos…</translation>
    </message>
    <message>
        <source>Fichiers à importer</source>
        <extracomment>Words::chooseFilesTitle()</extracomment>
        <translation>Arquivos a importar</translation>
    </message>
    <message>
        <source>Choisir un dossier…</source>
        <extracomment>Words::chooseFolder() — And the folder, which is a second picker and not a mode of the first: the desktop offers one window for files and one for a folder, and a single button would quietly do half the job. Dropping does both at once, which is why it is what the …</extracomment>
        <translation>Escolher uma pasta…</translation>
    </message>
    <message>
        <source>Dossier à importer</source>
        <extracomment>Words::chooseFolderTitle()</extracomment>
        <translation>Pasta a importar</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» arriverait au même endroit que «&#xa0;%2&#xa0;». Déposez-les séparément.</source>
        <extracomment>Words::sameDestination() — Two things dropped would be filed at the same place. %1 and %2 are their names, between quotation marks.</extracomment>
        <translation>“%1” chegaria ao mesmo lugar que “%2”. Solte-os separadamente.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est dit par %2 là où il ne peut pas être. %3 Corrigez ce fichier, puis déposez le dossier à nouveau.</source>
        <extracomment>Words::declaredOutOfPlace() — A file declares something at a level where it cannot be. %1 is the name declared, between quotation marks; %2 is the file that declares it; %3 is a sentence saying why it cannot be there.</extracomment>
        <translation>“%1” é declarado por %2 onde não pode estar. %3 Corrija este arquivo e solte a pasta de novo.</translation>
    </message>
    <message>
        <source>univers</source>
        <extracomment>Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …</extracomment>
        <translation>universo</translation>
    </message>
    <message>
        <source>série</source>
        <extracomment>Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …</extracomment>
        <translation>série</translation>
    </message>
    <message>
        <source>édition</source>
        <extracomment>Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …</extracomment>
        <translation>edição</translation>
    </message>
    <message>
        <source>chapitre</source>
        <extracomment>Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …</extracomment>
        <translation>capítulo</translation>
    </message>
    <message>
        <source>livre</source>
        <extracomment>Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …</extracomment>
        <translation>livro</translation>
    </message>
    <message>
        <source>Édition</source>
        <extracomment>Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
----------
Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.
----------
Words::stepEdition()</extracomment>
        <translation>Edição</translation>
    </message>
    <message>
        <source>Chapitre</source>
        <extracomment>Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …</extracomment>
        <translation>Capítulo</translation>
    </message>
    <message>
        <source>Tome</source>
        <extracomment>Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
----------
Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.</extracomment>
        <translation>Volume</translation>
    </message>
    <message>
        <source>Livre</source>
        <extracomment>Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
----------
Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.</extracomment>
        <translation>Livro</translation>
    </message>
    <message>
        <source>public</source>
        <extracomment>Words::levelIcon() — The file&apos;s own name, without `.svg` or a path — `LevelMark.qml` composes the two.</extracomment>
        <translation>public</translation>
    </message>
    <message>
        <source>collections_bookmark</source>
        <extracomment>Words::levelIcon() — The file&apos;s own name, without `.svg` or a path — `LevelMark.qml` composes the two.</extracomment>
        <translation>collections_bookmark</translation>
    </message>
    <message>
        <source>book_2</source>
        <extracomment>Words::levelIcon() — The file&apos;s own name, without `.svg` or a path — `LevelMark.qml` composes the two.</extracomment>
        <translation>book_2</translation>
    </message>
    <message>
        <source>bookmark</source>
        <extracomment>Words::levelIcon() — The file&apos;s own name, without `.svg` or a path — `LevelMark.qml` composes the two.</extracomment>
        <translation>bookmark</translation>
    </message>
    <message>
        <source>book</source>
        <extracomment>Words::levelIcon() — The file&apos;s own name, without `.svg` or a path — `LevelMark.qml` composes the two.</extracomment>
        <translation>book</translation>
    </message>
    <message>
        <source>menu_book</source>
        <extracomment>Words::levelIcon() — The file&apos;s own name, without `.svg` or a path — `LevelMark.qml` composes the two.</extracomment>
        <translation>menu_book</translation>
    </message>
    <message>
        <source>sera créée</source>
        <extracomment>Words::willBeCreated() — What becomes of one node of an import&apos;s tree, in seven sentences and not one more. A tree of sixty lines each carrying a different wording is a tree nobody reads: the same thing has to be said with the same word wherever it happens. They …</extracomment>
        <translation>será criada</translation>
    </message>
    <message>
        <source>sera créé</source>
        <translation>será criado</translation>
    </message>
    <message>
        <source>sera déplacée</source>
        <extracomment>Words::willBeMoved()</extracomment>
        <translation>será movida</translation>
    </message>
    <message>
        <source>sera déplacé</source>
        <translation>será movido</translation>
    </message>
    <message>
        <source>déjà là</source>
        <extracomment>Words::alreadyInTheLibrary()</extracomment>
        <translation>já existe</translation>
    </message>
    <message>
        <source>à envoyer</source>
        <extracomment>Words::willBeSent()</extracomment>
        <translation>a enviar</translation>
    </message>
    <message>
        <source>envoi</source>
        <extracomment>Words::beingSent()</extracomment>
        <translation>enviando</translation>
    </message>
    <message>
        <source>envoyée</source>
        <extracomment>Words::wasFiled()
----------
Words::wasSent()</extracomment>
        <translation>enviada</translation>
    </message>
    <message>
        <source>envoyé</source>
        <translation>enviado</translation>
    </message>
    <message>
        <source>échec</source>
        <extracomment>Words::failedToSend() — « échec » — the volume the queue tried to send and could not. Without a word for it, the node kept saying « à envoyer » at the exact moment somebody looked at it to see what had gone wrong; the row&apos;s own `trouble` says why, but the node …</extracomment>
        <translation>falha</translation>
    </message>
    <message>
        <source>créée</source>
        <extracomment>Words::wasCreated() — What a container says once its card is done: « créée », « déplacée », « envoyée ». The tree kept saying « sera créé » under a card whose badge already read « Envoyé » — seventy-six volumes in the library and a line still promising they …</extracomment>
        <translation>criada</translation>
    </message>
    <message>
        <source>créé</source>
        <translation>criado</translation>
    </message>
    <message>
        <source>déplacée</source>
        <extracomment>Words::wasMoved()</extracomment>
        <translation>movida</translation>
    </message>
    <message>
        <source>déplacé</source>
        <translation>movido</translation>
    </message>
    <message>
        <source>sera remplacée</source>
        <extracomment>Words::willBeReplaced() — « sera remplacé » — the volume the library already holds under this path, which the arriving one does not match. It agrees with its level for the reason the three above it do. A commit installs by renaming, and a rename onto an existing …</extracomment>
        <translation>será substituída</translation>
    </message>
    <message>
        <source>sera remplacé</source>
        <translation>será substituído</translation>
    </message>
    <message>
        <source>1 tome remplaçable</source>
        <extracomment>Words::holdsReplacements() — What a container says instead of « déjà là » when something under it would be overwritten — and whether that is still a question or already an answer. « 1 tome remplaçable » while nobody has ticked it, « 1 tome sera remplacé » once …</extracomment>
        <translation>1 volume substituível</translation>
    </message>
    <message>
        <source>%1 tomes remplaçables</source>
        <translation>%1 volumes substituíveis</translation>
    </message>
    <message>
        <source>1 tome sera remplacé</source>
        <extracomment>Words::holdsReplacements() — What a container says instead of « déjà là » when something under it would be overwritten — and whether that is still a question or already an answer. « 1 tome remplaçable » while nobody has ticked it, « 1 tome sera remplacé » once …</extracomment>
        <translation>1 volume será substituído</translation>
    </message>
    <message>
        <source>%1 tomes seront remplacés</source>
        <translation>%1 volumes serão substituídos</translation>
    </message>
    <message>
        <source>la déclaration déjà là</source>
        <extracomment>Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …</extracomment>
        <translation>a declaração já existente</translation>
    </message>
    <message>
        <source>la déclaration de «&#xa0;%1&#xa0;»</source>
        <translation>a declaração de “%1”</translation>
    </message>
    <message>
        <source>%1 diffère</source>
        <extracomment>Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …</extracomment>
        <translation>%1 difere</translation>
    </message>
    <message>
        <source>%1 diffère · %2</source>
        <extracomment>Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …</extracomment>
        <translation>%1 difere · %2</translation>
    </message>
    <message>
        <source>non relu</source>
        <extracomment>Words::insteadOf() — « à la place de « Assassinat » · 102,2 Mio » — what the library already holds where this volume would land. The one sentence that turns « sera remplacé » from a warning into a decision somebody can take. Measured on a real library: two …</extracomment>
        <translation>não relido</translation>
    </message>
    <message>
        <source>à la place de %1</source>
        <extracomment>Words::insteadOf() — « à la place de « Assassinat » · 102,2 Mio » — what the library already holds where this volume would land. The one sentence that turns « sera remplacé » from a warning into a decision somebody can take. Measured on a real library: two …</extracomment>
        <translation>no lugar de %1</translation>
    </message>
    <message>
        <source>%1 o</source>
        <extracomment>Words::size() — A size under a kibibyte, in bytes: « 512 o ». %1 is the count; the unit is the language&apos;s own symbol for the byte.</extracomment>
        <translation>%1 B</translation>
    </message>
    <message>
        <source>%1 Kio</source>
        <extracomment>Words::size() — « 4,1 Gio » — sizes, in binary units correctly named. The only formatter before this one was a lambda inside `howFar` dividing by 1024² and writing « Mo » — wrong by five percent, and the import tree would have said « Gio » right beside it.</extracomment>
        <translation>%1 KiB</translation>
    </message>
    <message>
        <source>%1 Mio</source>
        <extracomment>Words::size() — A size in mebibytes, one decimal: « 4,1 Mio ». %1 is the number, already written with the language&apos;s decimal mark.</extracomment>
        <translation>%1 MiB</translation>
    </message>
    <message>
        <source>%1 Gio</source>
        <extracomment>Words::size() — A size in gibibytes, one decimal: « 4,1 Gio ». %1 is the number, already written with the language&apos;s decimal mark.</extracomment>
        <translation>%1 GiB</translation>
    </message>
    <message>
        <source>%1 Tio</source>
        <extracomment>Words::size() — A size in tebibytes, one decimal: « 4,1 Tio ». %1 is the number, already written with the language&apos;s decimal mark.</extracomment>
        <translation>%1 TiB</translation>
    </message>
    <message>
        <source>%1 Pio</source>
        <extracomment>Words::size() — A size in pebibytes, one decimal: « 4,1 Pio ». %1 is the number, already written with the language&apos;s decimal mark.</extracomment>
        <translation>%1 PiB</translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s)&#xa0;· %1</source>
        <extracomment>Words::nodeHolds() — « 34 tomes · 4,1 Gio » — what a node holds. Empty when it holds nothing, because a line reading « 0 tome · 0 o » says nothing a reader needs. The space before « · » does not break, as in `fileDetail` beside it in the same column.</extracomment>
        <translation>
            <numerusform>%n volume&#xa0;· %1</numerusform>
            <numerusform>%n volumes&#xa0;· %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Vérification · %1/%n tome(s)</source>
        <extracomment>Words::checking() — « Vérification · 12/68 tomes ». The count is what tells a wait from a freeze: the word alone, fixed for thirty seconds, has already made the application look crashed for long enough that the desktop offered to kill it.</extracomment>
        <translation>
            <numerusform>Verificação · %1/%n volume</numerusform>
            <numerusform>Verificação · %1/%n volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture · %1/%n tome(s)</source>
        <extracomment>Words::reading() — « Lecture · 23/50 tomes » — the same count when no checksum is computed. The walk still opens every archive to read what it says about itself, which takes long enough on a real series to need a count, and is not a verification: « …</extracomment>
        <translation>
            <numerusform>Leitura · %1/%n volume</numerusform>
            <numerusform>Leitura · %1/%n volumes</numerusform>
        </translation>
    </message>
    <message>
        <source>En attente</source>
        <extracomment>Words::waitingToBeChecked() — « En attente » — a folder at `Stage::Asking` that is not the one the pool is actually walking: still queued behind another one (`describeNext` reads a single folder at a time). « Vérification » and « Lecture » name a walk in progress, and …</extracomment>
        <translation>Na fila</translation>
    </message>
    <message>
        <source>Rien à envoyer</source>
        <extracomment>Words::nothingToSend() — « Rien à envoyer » — a folder the library already holds whole, with nothing ticked. Said rather than left reading « Prêt », which promised a transfer that would move no byte. A card in this state goes when « Importer » is pressed: it has …</extracomment>
        <translation>Nada a enviar</translation>
    </message>
    <message>
        <source>Vérifié…</source>
        <extracomment>Words::announcing() — « Vérifié… » — the folder has been read to the last byte and the server is being told what is in it. Named after what just ended rather than after what is running, because the end of the verification is what a reader is watching for. The …</extracomment>
        <translation>Verificado…</translation>
    </message>
    <message>
        <source>Ce fichier n’a pas pu être ouvert.</source>
        <extracomment>Words::couldNotBeOpened() — The archive would not open at all — a permission, a vanished file, a device gone.</extracomment>
        <translation>Não foi possível abrir este arquivo.</translation>
    </message>
    <message>
        <source>Ce fichier n’est pas une archive.</source>
        <extracomment>Words::notAnArchive() — It opened, and there is no zip in it. A `.cbz` that is a renamed `.rar` reaches here.</extracomment>
        <translation>Este não é um arquivo compactado.</translation>
    </message>
    <message>
        <source>Cette archive est trop grande pour être lue ici.</source>
        <extracomment>Words::archiveTooBig() — Bigger than this client reads in one go. Said rather than attempted, because attempting it is what fills a laptop&apos;s memory.</extracomment>
        <translation>Este arquivo compactado é grande demais para ser lido aqui.</translation>
    </message>
    <message>
        <source>Cette archive annonce un catalogue qui n’y est pas.</source>
        <extracomment>Words::catalogueMissing() — A zip whose central directory points past its own end: written by something that stopped halfway, or truncated in transit.</extracomment>
        <translation>Este arquivo compactado anuncia um índice que não existe.</translation>
    </message>
    <message>
        <source>Le fichier de métadonnées de cette archive est trop gros pour en être un.</source>
        <extracomment>Words::sidecarTooBig() — The declaration inside the archive is too large to be one. A sidecar is a few hundred bytes; anything else is a file that happens to share its name.</extracomment>
        <translation>O arquivo de metadados deste arquivo compactado é grande demais para ser um.</translation>
    </message>
    <message>
        <source>Le fichier de métadonnées de cette archive est compressé d’une façon inconnue.</source>
        <extracomment>Words::sidecarCompressedInAnUnknownWay() — Compressed by a method this reader does not implement. Deflate and stored are what a `.cbz` uses; the rest exists and is not worth carrying.</extracomment>
        <translation>O arquivo de metadados deste arquivo compactado usa uma compressão desconhecida.</translation>
    </message>
    <message>
        <source>Un fichier de cette archive est compressé d’une façon inconnue.</source>
        <extracomment>Words::memberCompressedInAnUnknownWay() — Why a volume&apos;s members could not be hashed, as opposed to its sidecar read.</extracomment>
        <translation>Um dos itens deste arquivo compactado usa uma compressão desconhecida.</translation>
    </message>
    <message>
        <source>Un fichier de cette archive n’a pas pu être lu en entier.</source>
        <extracomment>Words::memberCouldNotBeRead()</extracomment>
        <translation>Um dos itens deste arquivo compactado não pôde ser lido por inteiro.</translation>
    </message>
    <message>
        <source>Le fichier de métadonnées de cette archive n’a pas pu être décompressé.</source>
        <extracomment>Words::sidecarCouldNotBeInflated() — Deflate said no. The archive is readable, this one member is not.</extracomment>
        <translation>O arquivo de metadados deste arquivo compactado não pôde ser descompactado.</translation>
    </message>
    <message>
        <source>Ce dossier est trop profond pour être lu — un lien qui boucle&#xa0;?</source>
        <extracomment>Words::folderTooDeep() — The walk stopped: a folder deeper than the model goes, which on a real disk means a symbolic link pointing back at a parent.</extracomment>
        <translation>Esta pasta é funda demais para ser lida — um link que dá voltas?</translation>
    </message>
    <message>
        <source>Ce n’est pas un dossier.</source>
        <extracomment>Words::notAFolder() — Asked of something that is not a folder at all.</extracomment>
        <translation>Isto não é uma pasta.</translation>
    </message>
    <message>
        <source>Description</source>
        <extracomment>Words::tab()</extracomment>
        <translation>Descrição</translation>
    </message>
    <message>
        <source>Voir aussi</source>
        <extracomment>Words::tab()</extracomment>
        <translation>Veja também</translation>
    </message>
    <message>
        <source>albums</source>
        <extracomment>Words::creditDefault() — Under a series&apos; credit in its window: « Pour les albums ne précisant pas de scénariste ». What the field holds is the default its volumes draw on, not the union of what they name, and nothing else on the window said so. `drawing` for « …</extracomment>
        <translation>álbuns</translation>
    </message>
    <message>
        <source>tomes</source>
        <translation>volumes</translation>
    </message>
    <message>
        <source>Pour les %1 ne précisant pas de %2</source>
        <extracomment>Words::creditDefault() — Under a series&apos; credit in its window: « Pour les chapitres ne précisant pas de scénariste ». %1 is what the series holds, %2 the role.
----------
Words::creditDefault() — Under a series&apos; credit in its window: « Pour les albums ne précisant pas de scénariste ». What the field holds is the default its volumes draw on, not the union of what they name, and nothing else on the window said so. `drawing` for « …</extracomment>
        <translation>Para os %1 que não especificam %2</translation>
    </message>
    <message>
        <source>Le chapitre</source>
        <extracomment>The noun of a chapter with its article, opening a sentence: « Le chapitre ».</extracomment>
        <translation>O capítulo</translation>
    </message>
    <message>
        <source>L’album</source>
        <extracomment>The noun of an album of a BD with its article, opening a sentence: « L’album ».</extracomment>
        <translation>O álbum</translation>
    </message>
    <message>
        <source>L’élément</source>
        <extracomment>The generic noun for a volume or a chapter with its article, opening a sentence: « L’élément ».</extracomment>
        <translation>O item</translation>
    </message>
    <message>
        <source>Livre d’art</source>
        <extracomment>Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.</extracomment>
        <translation>Livro de arte</translation>
    </message>
    <message numerus="yes">
        <source>%n élément(s)</source>
        <extracomment>Words::counted() — A count of what is a mixture of volumes and chapters, or not known yet: « 9 éléments ». %n is the number.
----------
Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
----------
Words::seriesHolds() — A series of volumes and chapters in a list: « 2 éditions · 14 éléments · 1,2 Gio ».</extracomment>
        <translation>
            <numerusform>%n item</numerusform>
            <numerusform>%n itens</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n élément(s) relu(s)</source>
        <extracomment>Words::reanalysed() — « 12 éléments relus » — how many files, volumes or chapters, the scan read again because they changed. %n is the number.</extracomment>
        <translation>
            <numerusform>%n item relido</numerusform>
            <numerusform>%n itens relidos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%1&#xa0;· %n chapitre(s) annoncé(s)</source>
        <extracomment>Words::runAnnounced() — The same line for a series made of chapters: « En parution · 120 chapitres annoncés ». %1 is the state, %n the number of chapters.</extracomment>
        <translation>
            <numerusform>%1 · %n capítulo anunciado</numerusform>
            <numerusform>%1 · %n capítulos anunciados</numerusform>
        </translation>
    </message>
    <message>
        <source>Nombre d’éléments</source>
        <extracomment>Words::sortOrder() — « Nom », « Ajout », « Nombre d’éléments », « Dernière lecture » — the four the bar offers, and the only place they are worded. The server counts every file of an edition, volume or chapter, so the word is the generic one.</extracomment>
        <translation>Número de itens</translation>
    </message>
    <message>
        <source>Éléments · moins → plus</source>
        <extracomment>Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.</extracomment>
        <translation>Itens · menos → mais</translation>
    </message>
    <message>
        <source>Éléments · plus → moins</source>
        <translation>Itens · mais → menos</translation>
    </message>
    <message>
        <source>Tome suivant</source>
        <translation>Próximo volume</translation>
    </message>
    <message>
        <source>Fermer la suite proposée</source>
        <extracomment>Words::closeNextOffer() — What the cross of the card offering the next chapter does, for whoever reads the screen aloud. Never drawn.</extracomment>
        <translation>Fechar a sugestão do próximo</translation>
    </message>
    <message>
        <source>Lire</source>
        <extracomment>Words::readOnNamed() — The button of the end card when the next file has neither number nor name: « Lire ».</extracomment>
        <translation>Ler</translation>
    </message>
    <message>
        <source>Lire «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::readOnNamed() — The button of the end card when the next file has no number: « Lire « Hors-série » ». The quotes hold a non-breaking space each. %1 is its name.</extracomment>
        <translation>Ler “%1”</translation>
    </message>
    <message>
        <source>fin du chapitre</source>
        <extracomment>Words::readerVolumeEnd() — The same end for a file that is a chapter on its own: « Chap.107 · fin du chapitre ».</extracomment>
        <translation>fim do capítulo</translation>
    </message>
    <message>
        <source>fin de l’album</source>
        <extracomment>Words::readerVolumeEnd() — The same end for an album of a BD: « Chap.107 · fin de l’album ».</extracomment>
        <translation>fim do álbum</translation>
    </message>
    <message>
        <source>Nombre d’albums</source>
        <extracomment>Words::editedCount() — Label of the field holding how many albums the publisher announces, on the edit window of a BD.</extracomment>
        <translation>Número de álbuns</translation>
    </message>
    <message>
        <source>Nombre de chapitres</source>
        <extracomment>Words::editedCount() — Label of the field holding how many chapters the publisher announces, on the edit window of a series that holds chapters and no volume.</extracomment>
        <translation>Número de capítulos</translation>
    </message>
    <message>
        <source>Les infos du chapitre</source>
        <extracomment>Words::shortcutDoes() — The key that opens the panel of the file being read, when it is a chapter.</extracomment>
        <translation>As informações do capítulo</translation>
    </message>
    <message>
        <source>Les infos de l’album</source>
        <extracomment>Words::shortcutDoes() — The key that opens the panel of the file being read, when it is an album of a BD.</extracomment>
        <translation>As informações do álbum</translation>
    </message>
    <message numerus="yes">
        <source>Prêt à envoyer&#xa0;: %n chapitre(s)</source>
        <extracomment>Words::recapTitle() — Title of the recap before sending, when everything that goes is chapters: « Prêt à envoyer : 120 chapitres ». %n is the number of chapters.</extracomment>
        <translation>
            <numerusform>Pronto para enviar: %n capítulo</numerusform>
            <numerusform>Pronto para enviar: %n capítulos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Prêt à envoyer&#xa0;: %n élément(s)</source>
        <extracomment>Words::recapTitle() — The same title when what goes is a mixture of volumes and chapters, or not yet known: « Prêt à envoyer : 12 éléments ». %n is the number of entries.</extracomment>
        <translation>
            <numerusform>Pronto para enviar: %n item</numerusform>
            <numerusform>Pronto para enviar: %n itens</numerusform>
        </translation>
    </message>
    <message>
        <source>Éléments</source>
        <extracomment>Words::recapVolumes() — The same header when what is sent is a mixture of volumes and chapters, or not yet known.
----------
Words::tab() — The first tab of a series page that holds volumes and chapters together, or nothing yet.</extracomment>
        <translation>Itens</translation>
    </message>
    <message>
        <source>Choisi à l’étape 1. Chaque page est comparée à l’arrivée, modifications de l’étape 2 comprises&#xa0;; un chapitre qui diffère n’est pas installé. Plus long, plus sûr.</source>
        <extracomment>Words::recapVerifies() — The same sentence when everything that goes is chapters.</extracomment>
        <translation>Escolhido na etapa 1. Cada página é comparada na chegada, inclusive as alterações da etapa 2; um capítulo que diferir não é instalado. Mais demorado, mais seguro.</translation>
    </message>
    <message>
        <source>Choisi à l’étape 1. Chaque page est comparée à l’arrivée, modifications de l’étape 2 comprises&#xa0;; un élément qui diffère n’est pas installé. Plus long, plus sûr.</source>
        <extracomment>Words::recapVerifies() — The same sentence when what goes is a mixture of volumes and chapters, or not yet known.</extracomment>
        <translation>Escolhido na etapa 1. Cada página é comparada na chegada, inclusive as alterações da etapa 2; um item que diferir não é instalado. Mais demorado, mais seguro.</translation>
    </message>
    <message>
        <source>Finalisation…</source>
        <extracomment>Words::finalisingTitle() — Banner title once every file has been sent and the server is still putting them away (re-reading, checking, filing): several seconds with nothing else to say. Ends with an ellipsis.</extracomment>
        <translation>Finalizando…</translation>
    </message>
    <message numerus="yes">
        <source>Envoi en cours&#xa0;: %n chapitre(s) sur %1</source>
        <extracomment>Words::sendingTitle() — Title while the import uploads chapters: « Envoi en cours : 4 chapitres sur 12 ». %n is the chapters done, %1 the chapters in all.</extracomment>
        <translation>
            <numerusform>Enviando: %n capítulo de %1</numerusform>
            <numerusform>Enviando: %n capítulos de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Envoi en cours&#xa0;: %n élément(s) sur %1</source>
        <extracomment>Words::sendingTitle() — Title while the import uploads a mixture of volumes and chapters: « Envoi en cours : 4 éléments sur 12 ». %n is the entries done, %1 the entries in all.</extracomment>
        <translation>
            <numerusform>Enviando: %n item de %1</numerusform>
            <numerusform>Enviando: %n itens de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Envoi terminé&#xa0;: %n chapitre(s)</source>
        <extracomment>Words::sentTitle() — Title of an upload that arrived whole: « Envoi terminé : 120 chapitres ». %n is the number of chapters.</extracomment>
        <translation>
            <numerusform>Envio concluído: %n capítulo</numerusform>
            <numerusform>Envio concluído: %n capítulos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Envoi terminé&#xa0;: %n élément(s)</source>
        <extracomment>Words::sentTitle() — The same title for a mixture of volumes and chapters: « Envoi terminé : 12 éléments ». %n is the number of entries.</extracomment>
        <translation>
            <numerusform>Envio concluído: %n item</numerusform>
            <numerusform>Envio concluído: %n itens</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Envoi interrompu&#xa0;: %n chapitre(s) sur %1</source>
        <extracomment>Words::sentTitle() — Title of an upload of chapters that stopped before the end: « Envoi interrompu : 4 chapitres sur 12 ». %n is the chapters done, %1 the chapters in all.</extracomment>
        <translation>
            <numerusform>Envio interrompido: %n capítulo de %1</numerusform>
            <numerusform>Envio interrompido: %n capítulos de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Envoi interrompu&#xa0;: %n élément(s) sur %1</source>
        <extracomment>Words::sentTitle() — The same title for a mixture of volumes and chapters: « Envoi interrompu : 4 éléments sur 12 ». %n is the entries done, %1 the entries in all.</extracomment>
        <translation>
            <numerusform>Envio interrompido: %n item de %1</numerusform>
            <numerusform>Envio interrompido: %n itens de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%1 existe déjà dans la bibliothèque&#xa0;: %n chapitre(s) sur %2. Cet apport sera traité comme un réimport.</source>
        <extracomment>Words::heldNamed() — The same sentence when the drop is chapters: « Cohabitation Forcée existe déjà dans la bibliothèque : 3 chapitres sur 14. … » %1 is the series&apos; name, %n the chapters the library already holds, %2 the chapters the drop holds.</extracomment>
        <translation>
            <numerusform>%1 já existe na biblioteca: %n capítulo de %2. Este envio será tratado como uma reimportação.</numerusform>
            <numerusform>%1 já existe na biblioteca: %n capítulos de %2. Este envio será tratado como uma reimportação.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%1 existe déjà dans la bibliothèque&#xa0;: %n élément(s) sur %2. Cet apport sera traité comme un réimport.</source>
        <extracomment>Words::heldNamed() — The same sentence when the drop is a mixture of volumes and chapters: « … : 3 éléments sur 14. … » %1 is the series&apos; name, %n the entries the library already holds, %2 the entries the drop holds.</extracomment>
        <translation>
            <numerusform>%1 já existe na biblioteca: %n item de %2. Este envio será tratado como uma reimportação.</numerusform>
            <numerusform>%1 já existe na biblioteca: %n itens de %2. Este envio será tratado como uma reimportação.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Vérification&#xa0;: %n chapitre(s) sur %1</source>
        <extracomment>Words::checkingAll() — « Vérification : 37 chapitres sur 120 » over a whole drop of chapters. %n is the chapters checked, %1 the chapters in all.</extracomment>
        <translation>
            <numerusform>Verificação: %n capítulo de %1</numerusform>
            <numerusform>Verificação: %n capítulos de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Vérification&#xa0;: %n élément(s) sur %1</source>
        <extracomment>Words::checkingAll() — The same line for a mixture of volumes and chapters, or while it is not known yet: « Vérification : 37 éléments sur 120 ». %n is the entries checked, %1 the entries in all.</extracomment>
        <translation>
            <numerusform>Verificação: %n item de %1</numerusform>
            <numerusform>Verificação: %n itens de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture&#xa0;: %n chapitre(s) sur %1</source>
        <extracomment>Words::checkingAll() — « Lecture : 37 chapitres sur 120 » over a whole drop of chapters when nothing is verified by fingerprint. %n is the chapters read, %1 the chapters in all.</extracomment>
        <translation>
            <numerusform>Leitura: %n capítulo de %1</numerusform>
            <numerusform>Leitura: %n capítulos de %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture&#xa0;: %n élément(s) sur %1</source>
        <extracomment>Words::checkingAll() — The same line for a mixture of volumes and chapters, or while it is not known yet: « Lecture : 37 éléments sur 120 ». %n is the entries read, %1 the entries in all.</extracomment>
        <translation>
            <numerusform>Leitura: %n item de %1</numerusform>
            <numerusform>Leitura: %n itens de %1</numerusform>
        </translation>
    </message>
    <message>
        <source>Plusieurs univers, séries ou tomes à la fois. Leaf lit ce qu’ils disent déjà, que ce soit du JSON Leaf ou un fichier ComicInfo.</source>
        <extracomment>Words::dropWhat() — The drop zone&apos;s one sentence under its title: what may be dropped, and what is read of it.</extracomment>
        <translation>Vários universos, séries ou volumes de uma vez. O Leaf lê o que eles já dizem, seja em JSON do Leaf ou em um arquivo ComicInfo.</translation>
    </message>
    <message numerus="yes">
        <source>%n chapitre(s) envoyé(s)</source>
        <extracomment>Words::whatLanded() — The first fact about what an upload of chapters put on the server: « 120 chapitres envoyés ». %n is the number of chapters.</extracomment>
        <translation>
            <numerusform>%n capítulo enviado</numerusform>
            <numerusform>%n capítulos enviados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n élément(s) envoyé(s)</source>
        <extracomment>Words::whatLanded() — The first fact about what an upload of volumes and chapters put on the server: « 12 éléments envoyés ». %n is the number of entries.</extracomment>
        <translation>
            <numerusform>%n item enviado</numerusform>
            <numerusform>%n itens enviados</numerusform>
        </translation>
    </message>
    <message>
        <source>Vérifier que chaque chapitre arrive intact</source>
        <extracomment>Words::verifyEachFile() — The same label when everything dropped is chapters.</extracomment>
        <translation>Verificar se cada capítulo chega intacto</translation>
    </message>
    <message>
        <source>Vérifier que chaque élément arrive intact</source>
        <extracomment>Words::verifyEachFile() — The same label when what is dropped is a mixture of volumes and chapters, or not yet known.</extracomment>
        <translation>Verificar se cada item chega intacto</translation>
    </message>
    <message>
        <source>1 chapitre remplaçable</source>
        <extracomment>Words::holdsReplacements() — What a container of chapters says instead of « déjà là » when something under it would be overwritten, while nobody has ticked it: « 1 chapitre remplaçable ».</extracomment>
        <translation>1 capítulo substituível</translation>
    </message>
    <message>
        <source>1 élément remplaçable</source>
        <translation>1 item substituível</translation>
    </message>
    <message>
        <source>%1 chapitres remplaçables</source>
        <extracomment>Words::holdsReplacements() — « 6 chapitres remplaçables ». %1 is the number of chapters.</extracomment>
        <translation>%1 capítulos substituíveis</translation>
    </message>
    <message>
        <source>%1 éléments remplaçables</source>
        <extracomment>Words::holdsReplacements() — « 6 éléments remplaçables ». %1 is the number of entries.</extracomment>
        <translation>%1 itens substituíveis</translation>
    </message>
    <message>
        <source>1 chapitre sera remplacé</source>
        <extracomment>Words::holdsReplacements() — Once one is ticked: « 1 chapitre sera remplacé ».</extracomment>
        <translation>1 capítulo será substituído</translation>
    </message>
    <message>
        <source>1 élément sera remplacé</source>
        <translation>1 item será substituído</translation>
    </message>
    <message>
        <source>%1 chapitres seront remplacés</source>
        <extracomment>Words::holdsReplacements() — Once several are ticked: « 2 chapitres seront remplacés ». %1 is the number of chapters ticked.</extracomment>
        <translation>%1 capítulos serão substituídos</translation>
    </message>
    <message>
        <source>%1 éléments seront remplacés</source>
        <extracomment>Words::holdsReplacements() — Once several are ticked, for a mixture of volumes and chapters: « 2 éléments seront remplacés ». %1 is the number of entries ticked.</extracomment>
        <translation>%1 itens serão substituídos</translation>
    </message>
    <message numerus="yes">
        <source>%n chapitre(s)&#xa0;· %1</source>
        <extracomment>Words::nodeHolds() — « 120 chapitres · 1,2 Gio » — what a node holds when everything under it is chapters. %n is the number of chapters, %1 their size.</extracomment>
        <translation>
            <numerusform>%n capítulo · %1</numerusform>
            <numerusform>%n capítulos · %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n élément(s)&#xa0;· %1</source>
        <extracomment>Words::nodeHolds() — « 14 éléments · 1,2 Gio » — what a node holds when volumes and chapters are mixed under it, or when it is not known which. %n is the number of entries, %1 their size.</extracomment>
        <translation>
            <numerusform>%n item · %1</numerusform>
            <numerusform>%n itens · %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Vérification · %1/%n chapitre(s)</source>
        <extracomment>Words::checking() — « Vérification · 12/68 chapitres » — the same count over chapters. %n is the number of chapters in all, %1 the number checked.</extracomment>
        <translation>
            <numerusform>Verificação · %1/%n capítulo</numerusform>
            <numerusform>Verificação · %1/%n capítulos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Vérification · %1/%n élément(s)</source>
        <extracomment>Words::checking() — « Vérification · 12/68 éléments » — the same count over a mixture of volumes and chapters, or while it is not known which. %n is the number of entries in all, %1 the number checked.</extracomment>
        <translation>
            <numerusform>Verificação · %1/%n item</numerusform>
            <numerusform>Verificação · %1/%n itens</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture · %1/%n chapitre(s)</source>
        <extracomment>Words::reading() — « Lecture · 23/50 chapitres » — the same count over chapters. %n is the number of chapters in all, %1 the number read.</extracomment>
        <translation>
            <numerusform>Leitura · %1/%n capítulo</numerusform>
            <numerusform>Leitura · %1/%n capítulos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Lecture · %1/%n élément(s)</source>
        <extracomment>Words::reading() — « Lecture · 23/50 éléments » — the same count over a mixture of volumes and chapters, or while it is not known which. %n is the number of entries in all, %1 the number read.</extracomment>
        <translation>
            <numerusform>Leitura · %1/%n item</numerusform>
            <numerusform>Leitura · %1/%n itens</numerusform>
        </translation>
    </message>
    <message>
        <source>Albums</source>
        <extracomment>Words::tab() — The first tab of the page of a BD, whose volumes are albums.</extracomment>
        <translation>Álbuns</translation>
    </message>
    <message>
        <source>chapitres</source>
        <extracomment>Words::creditDefault() — « Pour les chapitres ne précisant pas de scénariste », over a series of chapters. The same sentence says « éléments » over volumes and chapters together.</extracomment>
        <translation>capítulos</translation>
    </message>
    <message>
        <source>éléments</source>
        <translation>itens</translation>
    </message>
    <message>
        <source>dessinateur</source>
        <extracomment>Words::creditDefault() — Under a series&apos; credit in its window: « Pour les albums ne précisant pas de scénariste ». What the field holds is the default its volumes draw on, not the union of what they name, and nothing else on the window said so. `drawing` for « …</extracomment>
        <translation>desenhista</translation>
    </message>
    <message>
        <source>scénariste</source>
        <translation>roteirista</translation>
    </message>
    <message>
        <source>Auteurs</source>
        <extracomment>Words::creditLines() — The label of the line of people who wrote and drew a work: « Auteur » for one, « Auteurs » for several. A comic&apos;s author does both.</extracomment>
        <translation>Autores</translation>
    </message>
    <message numerus="yes">
        <source>et %n autre(s)</source>
        <extracomment>Words::andOthers() — « et 9 autres » — the people a line does not name. %n is how many.</extracomment>
        <translation>
            <numerusform>e %n outro</numerusform>
            <numerusform>e %n outros</numerusform>
        </translation>
    </message>
    <message>
        <source>&lt;a href=&quot;%1&quot;&gt;%2&lt;/a&gt;</source>
        <extracomment>Words::namesWithin() — `most` names and « et N autres » — two in the header, three a line of the description — but never « et 1 autre », since the name it would hide takes no more room than the words hiding it. With a `link`, written for a rich text and the …</extracomment>
        <translation>&lt;a href=&quot;%1&quot;&gt;%2&lt;/a&gt;</translation>
    </message>
    <message>
        <source>Les auteurs d’%1</source>
        <extracomment>Words::peopleTitle() — The heading over the list of the people of one work: « Les auteurs de Blue Period ». %1 is the name of the work. French writes « d’ » before a vowel, so the source has both; a language that does not elide gives them the same translation.</extracomment>
        <translation>Autores de %1</translation>
    </message>
    <message>
        <source>Les auteurs de %1</source>
        <extracomment>Words::peopleTitle() — The same heading before a name that does not open on a vowel: « Les auteurs de Blue Period ». %1 is the name of the work.</extracomment>
        <translation>Autores de %1</translation>
    </message>
    <message numerus="yes">
        <source>%n personne(s) · rangées par nombre de chapitres</source>
        <extracomment>Words::peopleCount() — « 3 personnes · rangées par nombre de chapitres » over a series of chapters.</extracomment>
        <translation>
            <numerusform>%n pessoa · ordenada por número de capítulos</numerusform>
            <numerusform>%n pessoas · ordenadas por número de capítulos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n personne(s) · rangées par nombre d’éléments</source>
        <extracomment>Words::peopleCount() — « 3 personnes · rangées par nombre d’éléments » over a series of volumes and chapters together.</extracomment>
        <translation>
            <numerusform>%n pessoa · ordenada por número de itens</numerusform>
            <numerusform>%n pessoas · ordenadas por número de itens</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n personne(s)&#xa0;· rangées par nombre d’albums</source>
        <extracomment>Words::peopleCount()</extracomment>
        <translation>
            <numerusform>%n pessoa&#xa0;· ordenadas por número de álbuns</numerusform>
            <numerusform>%n pessoas&#xa0;· ordenadas por número de álbuns</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n personne(s)&#xa0;· rangées par nombre de tomes</source>
        <translation>
            <numerusform>%n pessoa&#xa0;· ordenadas por número de volumes</numerusform>
            <numerusform>%n pessoas&#xa0;· ordenadas por número de volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n arc(s)</source>
        <extracomment>Words::arcs() — « 5 arcs », and nothing at all at nought.
----------
Words::arcsCount() — « 3 sagas · 9 arcs » beside the window&apos;s title; the sagas left out when there are none.</extracomment>
        <translation>
            <numerusform>%n arco</numerusform>
            <numerusform>%n arcos</numerusform>
        </translation>
    </message>
    <message>
        <source>Non lu</source>
        <extracomment>Words::neverRead() — « Non lu ». Written in full on a line, where an empty cell reads as an information that is missing rather than as a state, and under a cover in the grid, in the line of its size — never over the picture, where thirty of them would be thirty stains.</extracomment>
        <translation>Não lido</translation>
    </message>
    <message>
        <source>Chapitre manquant</source>
        <extracomment>Words::missingLabel() — « Chapitre manquant » · « Chapitres manquants » — the gaps in the chapters of a series of chapters. The label agrees, and the value below enumerates.</extracomment>
        <translation>Capítulo ausente</translation>
    </message>
    <message>
        <source>Chapitres manquants</source>
        <translation>Capítulos ausentes</translation>
    </message>
    <message>
        <source>Manquant</source>
        <extracomment>Words::missingLabel() — « Manquant » · « Manquants ». The label agrees, and the value below enumerates.
----------
Words::missing() — « Manquant » — what a required field nobody gave reads, and a line lacking several.</extracomment>
        <translation>Faltante</translation>
    </message>
    <message>
        <source>Manquants</source>
        <translation>Faltantes</translation>
    </message>
    <message>
        <source>Album %1</source>
        <extracomment>Words::missingVolumes() — « Album 7 », « Albums 7, 9, 12 » — the gaps in the albums of a BD, as a list of identifiers and not a sentence.</extracomment>
        <translation>Álbum %1</translation>
    </message>
    <message>
        <source>Albums %1</source>
        <translation>Álbuns %1</translation>
    </message>
    <message>
        <source>Tomes %1</source>
        <translation>Volumes %1</translation>
    </message>
    <message>
        <source>Chapitres détenus</source>
        <extracomment>Words::heldLabel() — The label of what the library holds of a series made of chapters.</extracomment>
        <translation>Capítulos que você tem</translation>
    </message>
    <message>
        <source>Albums détenus</source>
        <extracomment>Words::heldLabel() — The label of what the library holds of a BD, whose volumes are albums.</extracomment>
        <translation>Álbuns que você tem</translation>
    </message>
    <message>
        <source>Éléments détenus</source>
        <extracomment>Words::heldLabel() — The label of what the library holds of a series of volumes and chapters together.</extracomment>
        <translation>Itens que você tem</translation>
    </message>
    <message>
        <source>Dans cette bibliothèque</source>
        <extracomment>Words::inThisLibrary() — « Dans cette bibliothèque » — the heading over the only block that speaks about you rather than about the work.</extracomment>
        <translation>Nesta biblioteca</translation>
    </message>
    <message>
        <source>Lecture</source>
        <comment>reading direction</comment>
        <extracomment>Words::fact()</extracomment>
        <translation>Sentido de leitura</translation>
    </message>
    <message>
        <source>Couleur</source>
        <extracomment>Words::fact()
----------
Words::colour() — « Couleur » · « Noir et blanc » — positive form on both sides, never « pas en couleur ».
----------
Words::profileColour() — Label of the colour field.
----------
Words::colourHeading() — Heading of the row of colours the personal library may wear.</extracomment>
        <translation>Cor</translation>
    </message>
    <message>
        <source>Tomes détenus</source>
        <extracomment>Words::fact()</extracomment>
        <translation>Volumes que você tem</translation>
    </message>
    <message>
        <source>Lus</source>
        <extracomment>Words::fact()</extracomment>
        <translation>Lidos</translation>
    </message>
    <message>
        <source>Premier reçu</source>
        <extracomment>Words::fact()</extracomment>
        <translation>Primeiro recebido</translation>
    </message>
    <message>
        <source>Dernier reçu</source>
        <extracomment>Words::fact()</extracomment>
        <translation>Último recebido</translation>
    </message>
    <message>
        <source>Gauche à droite</source>
        <extracomment>Words::readingDirection() — « Gauche à droite », « Droite à gauche », « Verticale ».</extracomment>
        <translation>Esquerda para direita</translation>
    </message>
    <message>
        <source>Droite à gauche</source>
        <extracomment>Words::readingDirection() — « Gauche à droite », « Droite à gauche », « Verticale ».</extracomment>
        <translation>Direita para esquerda</translation>
    </message>
    <message>
        <source>Verticale</source>
        <extracomment>Words::readingDirection() — « Gauche à droite », « Droite à gauche », « Verticale ».</extracomment>
        <translation>Vertical</translation>
    </message>
    <message>
        <source>Noir et blanc</source>
        <translation>Preto e branco</translation>
    </message>
    <message>
        <source>%1 · le %2 en cours</source>
        <extracomment>Words::readEntries() — « 4 · le 5ᵉ en cours » — how many of an edition are finished, and whether one is open. The ordinal is worth the trouble: « le 5 en cours » reads as a quantity.</extracomment>
        <translation>%1 · o %2 em leitura</translation>
    </message>
    <message>
        <source>chapitre %1</source>
        <translation>capítulo %1</translation>
    </message>
    <message>
        <source>tomes %1 à %2</source>
        <extracomment>Words::arcRange() — What an arc or a reading step covers when it is a run of volumes or of chapters: « tomes 7 à 12 » or « chapitres 98 à 110 ». %1 is the first number, %2 the last.</extracomment>
        <translation>volumes %1 a %2</translation>
    </message>
    <message>
        <source>chapitres %1 à %2</source>
        <translation>capítulos %1 a %2</translation>
    </message>
    <message>
        <source>à partir du chapitre %1</source>
        <extracomment>Words::fromChapter() — « à partir du chapitre 69 » — the same, for the last volume of an edition, which has no neighbour to give it an upper bound. Open, the way the format writes its ranges open.</extracomment>
        <translation>a partir do capítulo %1</translation>
    </message>
    <message>
        <source>En liste</source>
        <extracomment>Words::viewAsList() — « En liste » and « En grille » — the two ways of looking at the volumes of an edition. Each button says what it *does*, not what it acts on: two buttons side by side both labelled « Tomes » tell a reader nothing about which is which.</extracomment>
        <translation>Em lista</translation>
    </message>
    <message>
        <source>En grille</source>
        <extracomment>Words::viewAsGrid()</extracomment>
        <translation>Em grade</translation>
    </message>
    <message>
        <source>les chapitres</source>
        <extracomment>Words::volumesAxis() — « les chapitres » — the same axis when the page holds chapters only.</extracomment>
        <translation>capítulos</translation>
    </message>
    <message>
        <source>les albums</source>
        <extracomment>Words::volumesAxis() — « les albums » — the same axis on the page of a BD.</extracomment>
        <translation>álbuns</translation>
    </message>
    <message>
        <source>les éléments</source>
        <extracomment>Words::volumesAxis() — « les éléments » — the same axis when the page holds volumes and chapters together.</extracomment>
        <translation>itens</translation>
    </message>
    <message>
        <source>les tomes</source>
        <extracomment>Words::volumesAxis() — « les tomes » — the axis the field of a series page narrows, handed to `searchWithin` rather than spelled into a sentence of its own. One rule writes « Chercher dans … », and a second copy of it would be a second thing to keep in step.</extracomment>
        <translation>volumes</translation>
    </message>
    <message>
        <source>Aucun chapitre ne porte ce nom.</source>
        <extracomment>Words::noVolumeByThatName() — « Aucun chapitre ne porte ce nom. » — under an emptied list of chapters.</extracomment>
        <translation>Nenhum capítulo tem esse nome.</translation>
    </message>
    <message>
        <source>Aucun album ne porte ce nom.</source>
        <extracomment>Words::noVolumeByThatName() — « Aucun album ne porte ce nom. » — under an emptied list of the albums of a BD.</extracomment>
        <translation>Nenhum álbum tem esse nome.</translation>
    </message>
    <message>
        <source>Aucun élément ne porte ce nom.</source>
        <extracomment>Words::noVolumeByThatName() — « Aucun élément ne porte ce nom. » — under an emptied list of volumes and chapters together.</extracomment>
        <translation>Nenhum item tem esse nome.</translation>
    </message>
    <message>
        <source>Aucun tome ne porte ce nom.</source>
        <extracomment>Words::noVolumeByThatName() — « Aucun tome ne porte ce nom. » — said under an emptied list rather than leaving a blank, the way the shelf says it of a search that found nothing.</extracomment>
        <translation>Nenhum volume tem esse nome.</translation>
    </message>
    <message>
        <source>La même œuvre, autrement</source>
        <extracomment>Words::sameWorkOtherwise() — « La même œuvre, autrement » and « Dans l&apos;univers » — the two blocks of the last tab, titled apart because they are not the same intention: changing edition is this book in another binding, walking the universe is other books.</extracomment>
        <translation>A mesma obra, de outro jeito</translation>
    </message>
    <message>
        <source>Dans l’univers</source>
        <extracomment>Words::inTheUniverse()</extracomment>
        <translation>No universo</translation>
    </message>
    <message numerus="yes">
        <source>%n autre(s)</source>
        <extracomment>Words::universeLine() — « Terres d&apos;Arran · 3 autres » — the universe a series belongs to and how many other series it holds, on one line. The count drops with its separator when a way through is walked: that walk names its own steps, and a count beside them would …
----------
Words::moreBubbles() — « 4 autres » — what is said in place of the fourth bubble and everything after it. Forty volumes that fail do not make forty bubbles.</extracomment>
        <translation>
            <numerusform>%n outro</numerusform>
            <numerusform>%n outros</numerusform>
        </translation>
    </message>
    <message>
        <source>Hors parcours</source>
        <extracomment>Words::outsideTheOrder() — « Hors parcours » and « 2 séries » — what a chosen way through does not name. Under its own heading rather than slipped onto the end, where it would read as the end of the walk.</extracomment>
        <translation>Fora do percurso</translation>
    </message>
    <message>
        <source>Réimporter ce chapitre…</source>
        <extracomment>Words::command() — Menu of a file: « Réimporter ce chapitre… ».</extracomment>
        <translation>Reimportar este capítulo…</translation>
    </message>
    <message>
        <source>Réimporter cet album…</source>
        <extracomment>Words::command() — Menu of an album of a BD: « Réimporter cet album… ».</extracomment>
        <translation>Reimportar este álbum…</translation>
    </message>
    <message>
        <source>Réimporter cet élément…</source>
        <extracomment>Words::command() — Menu of a file that is neither a volume nor a chapter: « Réimporter cet élément… ».</extracomment>
        <translation>Reimportar este item…</translation>
    </message>
    <message>
        <source>Supprimer le chapitre…</source>
        <extracomment>Words::command() — Menu of a file: « Supprimer le chapitre… ».</extracomment>
        <translation>Excluir o capítulo…</translation>
    </message>
    <message>
        <source>Supprimer l’album…</source>
        <extracomment>Words::command() — Menu of an album of a BD: « Supprimer l’album… ».</extracomment>
        <translation>Excluir o álbum…</translation>
    </message>
    <message>
        <source>Supprimer l’élément…</source>
        <extracomment>Words::command() — Menu of a file that is neither a volume nor a chapter: « Supprimer l’élément… ».</extracomment>
        <translation>Excluir o item…</translation>
    </message>
    <message>
        <source>Modifier le chapitre…</source>
        <extracomment>Words::command() — Menu of a file: « Modifier le chapitre… ».</extracomment>
        <translation>Editar o capítulo…</translation>
    </message>
    <message>
        <source>Modifier l’album…</source>
        <extracomment>Words::command() — Menu of an album of a BD: « Modifier l’album… ».</extracomment>
        <translation>Editar o álbum…</translation>
    </message>
    <message>
        <source>Modifier l’élément…</source>
        <extracomment>Words::command() — Menu of a file that is neither a volume nor a chapter: « Modifier l’élément… ».</extracomment>
        <translation>Editar o item…</translation>
    </message>
    <message>
        <source>Marquer toute la série comme lue</source>
        <extracomment>Words::command()</extracomment>
        <translation>Marcar a série inteira como lida</translation>
    </message>
    <message>
        <source>Marquer toute la série comme non lue</source>
        <extracomment>Words::command()</extracomment>
        <translation>Marcar a série inteira como não lida</translation>
    </message>
    <message>
        <source>Réimporter…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Reimportar…</translation>
    </message>
    <message>
        <source>Ajouter des éditions…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Adicionar edições…</translation>
    </message>
    <message>
        <source>Supprimer la série…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Excluir a série…</translation>
    </message>
    <message>
        <source>Marquer comme lu</source>
        <extracomment>Words::command()</extracomment>
        <translation>Marcar como lido</translation>
    </message>
    <message>
        <source>Marquer comme non lu</source>
        <extracomment>Words::command()</extracomment>
        <translation>Marcar como não lido</translation>
    </message>
    <message>
        <source>Réimporter ce tome…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Reimportar este volume…</translation>
    </message>
    <message>
        <source>Enregistrer une copie…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Salvar uma cópia…</translation>
    </message>
    <message>
        <source>Supprimer le tome…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Excluir o volume…</translation>
    </message>
    <message>
        <source>Informations</source>
        <extracomment>Words::command()</extracomment>
        <translation>Informações</translation>
    </message>
    <message>
        <source>Sens de lecture…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Sentido de leitura…</translation>
    </message>
    <message>
        <source>Modifier la série…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Editar a série…</translation>
    </message>
    <message>
        <source>Modifier le tome…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Editar o volume…</translation>
    </message>
    <message>
        <source>Actualiser</source>
        <extracomment>Words::command()</extracomment>
        <translation>Atualizar</translation>
    </message>
    <message>
        <source>Remplacer un chapitre…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Substituir um capítulo…</translation>
    </message>
    <message>
        <source>Supprimer l’édition…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Excluir a edição…</translation>
    </message>
    <message>
        <source>Modifier l’édition…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Editar a edição…</translation>
    </message>
    <message>
        <source>Exporter…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Exportar…</translation>
    </message>
    <message>
        <source>Exporter l’œuvre…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Exportar a obra…</translation>
    </message>
    <message>
        <source>Exporter l’univers…</source>
        <extracomment>Words::command()</extracomment>
        <translation>Exportar o universo…</translation>
    </message>
    <message>
        <source>Modifier le chapitre</source>
        <extracomment>Words::editEntryTitle() — Window title of the form that edits a file that is a chapter.</extracomment>
        <translation>Editar capítulo</translation>
    </message>
    <message>
        <source>Modifier l’album</source>
        <extracomment>Words::editEntryTitle() — Window title of the form that edits an album of a BD.</extracomment>
        <translation>Editar álbum</translation>
    </message>
    <message>
        <source>Modifier l’élément</source>
        <extracomment>Words::editEntryTitle() — Window title of the form that edits a file that is neither a volume nor a chapter.</extracomment>
        <translation>Editar item</translation>
    </message>
    <message>
        <source>Revenir au chapitre 1</source>
        <extracomment>Words::coverBackTo() — Menu entry that takes back the cover chosen for a series of chapters.</extracomment>
        <translation>Voltar ao capítulo 1</translation>
    </message>
    <message>
        <source>Revenir à l’album 1</source>
        <extracomment>Words::coverBackTo() — Menu entry that takes back the cover chosen for a BD.</extracomment>
        <translation>Voltar ao álbum 1</translation>
    </message>
    <message>
        <source>Revenir au premier élément</source>
        <extracomment>Words::coverBackTo() — Menu entry that takes back the cover chosen for a series of volumes and chapters together.</extracomment>
        <translation>Voltar ao primeiro item</translation>
    </message>
    <message>
        <source>Couverture du chapitre 1</source>
        <extracomment>Words::coverIsFirst() — Status under the cover of a series of chapters whose cover is its first one.</extracomment>
        <translation>Capa do capítulo 1</translation>
    </message>
    <message>
        <source>Couverture de l’album 1</source>
        <extracomment>Words::coverIsFirst() — Status under the cover of a BD whose cover is its first album.</extracomment>
        <translation>Capa do álbum 1</translation>
    </message>
    <message>
        <source>Couverture du premier élément</source>
        <extracomment>Words::coverIsFirst() — Status under the cover of a series of volumes and chapters together.</extracomment>
        <translation>Capa do primeiro item</translation>
    </message>
    <message numerus="yes">
        <source>%n chapitre(s) sélectionné(s)</source>
        <extracomment>Words::selectionCount() — What the selection bar says of the chapters ticked in a series of chapters: « 3 chapitres sélectionnés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n capítulo selecionado</numerusform>
            <numerusform>%n capítulos selecionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n album(s) sélectionné(s)</source>
        <extracomment>Words::selectionCount() — What the selection bar says of the albums ticked in the series of a BD: « 3 albums sélectionnés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n álbum selecionado</numerusform>
            <numerusform>%n álbuns selecionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n élément(s) sélectionné(s)</source>
        <extracomment>Words::selectionCount() — What the selection bar says of what is ticked in a series that holds volumes and chapters together: « 3 éléments sélectionnés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n item selecionado</numerusform>
            <numerusform>%n itens selecionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s) sélectionné(s)</source>
        <extracomment>Words::selectionCount() — What the selection bar says of the volumes ticked in a series: « 3 tomes sélectionnés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n volume selecionado</numerusform>
            <numerusform>%n volumes selecionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n série(s) sélectionnée(s)</source>
        <extracomment>Words::selectionCount() — What the selection bar says of the series ticked on the shelf: « 3 séries sélectionnées ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n série selecionada</numerusform>
            <numerusform>%n séries selecionadas</numerusform>
        </translation>
    </message>
    <message>
        <source>Marquer la sélection comme lue</source>
        <extracomment>Words::markSelection() — « Marquer la sélection comme lue » / « …comme non lue » — one sentence for series and for volumes, since « sélection » is the same word for both and the bar says which it holds.</extracomment>
        <translation>Marcar a seleção como lida</translation>
    </message>
    <message>
        <source>Marquer la sélection comme non lue</source>
        <translation>Marcar a seleção como não lida</translation>
    </message>
    <message>
        <source>Désélectionner</source>
        <extracomment>Words::clearSelection() — « Désélectionner » — empties the selection, and is the word of the bar&apos;s last button.</extracomment>
        <translation>Desmarcar</translation>
    </message>
    <message>
        <source>Supprimer le chapitre %1&#xa0;?</source>
        <extracomment>Words::eraseEntryQuestion() — « Supprimer le chapitre 23 ? » — the question a deletion asks of a chapter.</extracomment>
        <translation>Excluir o capítulo %1?</translation>
    </message>
    <message>
        <source>Supprimer l’album %1&#xa0;?</source>
        <extracomment>Words::eraseEntryQuestion() — « Supprimer l’album 23 ? » — the question a deletion asks of an album of a BD.</extracomment>
        <translation>Excluir o álbum %1?</translation>
    </message>
    <message>
        <source>Supprimer l’élément %1&#xa0;?</source>
        <extracomment>Words::eraseEntryQuestion() — « Supprimer l’élément 23 ? » — the question a deletion asks of a file that is neither.</extracomment>
        <translation>Excluir o item %1?</translation>
    </message>
    <message>
        <source>Supprimer le tome %1&#xa0;?</source>
        <extracomment>Words::eraseEntryQuestion() — « Supprimer le tome 23 ? » — the question a deletion asks, naming the one thing that goes.</extracomment>
        <translation>Excluir o volume %1?</translation>
    </message>
    <message>
        <source>Supprimer «&#xa0;%1&#xa0;»&#xa0;?</source>
        <extracomment>Words::eraseSeriesQuestion() — « Supprimer « Elfes » ? » — with its guillemets, because an edition&apos;s name is a name and « Supprimer Elfes ? » reads as a sentence about elves.</extracomment>
        <translation>Excluir “%1”?</translation>
    </message>
    <message>
        <source>%1 pages, %2</source>
        <translation>%1 páginas, %2</translation>
    </message>
    <message>
        <source>Fichier&#xa0;: %1</source>
        <extracomment>Words::whichFile() — « Fichier : Elfes - Tome 23.cbz » — the name alone. `Entry.file` is « the file name alone, never a path », so the modal says the name and does not invent the place.</extracomment>
        <translation>Arquivo: %1</translation>
    </message>
    <message>
        <source>La numérotation ne bouge pas&#xa0;: le %1 reste le %1.</source>
        <extracomment>Words::whatWouldRemain() — The second sentence, when the volume after the erased one keeps its number: « La numérotation ne bouge pas : le 24 reste le 24. » %1 is that number.</extracomment>
        <translation>A numeração não muda: o %1 continua sendo o %1.</translation>
    </message>
    <message numerus="yes">
        <source>%n fichier(s), %1.</source>
        <extracomment>Words::whatAWholeEditionTakes() — « 29 fichiers, 1,4 Gio. Les 4 tomes lus et la position dans le 5ᵉ seront oubliés avec eux. » — what a whole edition takes with it. A deletion that speaks only of files hides half of what it carries away. This is the first sentence: %n is the number of files, %1 their size.</extracomment>
        <translation>
            <numerusform>%n arquivo, %1.</numerusform>
            <numerusform>%n arquivos, %1.</numerusform>
        </translation>
    </message>
    <message>
        <source>La position dans le %1 sera oubliée avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion also loses the reader&apos;s place in an open volume: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open volume (« 5ᵉ »). « eux » is the files of the first sentence.</extracomment>
        <translation>A posição no %1 será esquecida junto com eles.</translation>
    </message>
    <message>
        <source>Le tome lu sera oublié avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one volume that was read: « Le tome lu sera oublié avec eux. » « eux » is the files of the first sentence.</extracomment>
        <translation>O volume lido será esquecido junto com eles.</translation>
    </message>
    <message>
        <source>Le tome lu et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one volume that was read and the reader&apos;s place in an open one: « Le tome lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open volume.</extracomment>
        <translation>O volume lido e a posição no %1 serão esquecidos junto com eles.</translation>
    </message>
    <message>
        <source>Les fichiers sont supprimés du disque. Leaf n’a pas de corbeille — un scan ne les ramènera pas.</source>
        <extracomment>Words::noTrash() — « Le fichier est supprimé du disque. Leaf n’a pas de corbeille — un scan ne le ramènera pas. » Plural when a whole edition goes, because thirty files are not a file.</extracomment>
        <translation>Os arquivos são apagados do disco. O Leaf não tem lixeira — uma varredura não os trará de volta.</translation>
    </message>
    <message>
        <source>Le fichier est supprimé du disque. Leaf n’a pas de corbeille — un scan ne le ramènera pas.</source>
        <translation>O arquivo é apagado do disco. O Leaf não tem lixeira — uma varredura não o trará de volta.</translation>
    </message>
    <message>
        <source>L’édition %1 de la même œuvre n’est pas touchée.</source>
        <extracomment>Words::otherEditionUntouched() — « L&apos;édition Intégrale de la même œuvre n&apos;est pas touchée. » — said only when there is one. « Supprimer Elfes » is ambiguous the day two editions carry that name, and that is exactly the day one must not be wrong.</extracomment>
        <translation>A edição %1 da mesma obra não é afetada.</translation>
    </message>
    <message>
        <source>Tapez «&#xa0;%1&#xa0;» pour confirmer</source>
        <extracomment>Words::typeToConfirm() — « Tapez « Supprimer » pour confirmer » — the only protection that works against a reflex, and it is worth its weight on thirty files where it would be ceremony on one. The word is the button&apos;s own, so what is typed is what is pressed.</extracomment>
        <translation>Digite “%1” para confirmar</translation>
    </message>
    <message>
        <source>Supprimer</source>
        <extracomment>Words::eraseButton() — « Supprimer » — the button that does it, and the one word on the screen painted in the alert colour.
----------
Words::mayErase() — Right to delete.
----------
Words::deleteAction() — The button that erases the personal library.</extracomment>
        <translation>Excluir</translation>
    </message>
    <message>
        <source>L’envoi n’a pas abouti</source>
        <extracomment>Words::couldNotSend() — The headline of each thing that warns. The second line is the work&apos;s own words — an import says `whatLanded` and a refusal says what the server said — so only the first line is written here, and it names what happened rather than repeating …</extracomment>
        <translation>O envio não foi concluído</translation>
    </message>
    <message>
        <source>%1 n’a pas pu être envoyé</source>
        <translation>%1 não pôde ser enviado</translation>
    </message>
    <message>
        <source>Scan terminé</source>
        <extracomment>Words::scanEnded()</extracomment>
        <translation>Varredura concluída</translation>
    </message>
    <message>
        <source>Le scan s’est arrêté</source>
        <extracomment>Words::scanStopped()</extracomment>
        <translation>A varredura parou</translation>
    </message>
    <message>
        <source>Copie enregistrée</source>
        <extracomment>Words::copyKept()</extracomment>
        <translation>Cópia salva</translation>
    </message>
    <message>
        <source>Cet appareil est déjà relié à une bibliothèque&#xa0;: déliez-le d’abord pour en changer.</source>
        <extracomment>Words::alreadyLinked() — « Cet appareil est déjà relié à une bibliothèque : déliez-le d’abord pour en changer. » — what a clicked link is answered when there is already a library, which it never replaces.</extracomment>
        <translation>Este dispositivo já está vinculado a uma biblioteca: desvincule-o antes para trocar.</translation>
    </message>
    <message>
        <source>L’action n’a pas abouti</source>
        <extracomment>Words::commandRefused()</extracomment>
        <translation>A ação não foi concluída</translation>
    </message>
    <message>
        <source>ISBN copié</source>
        <extracomment>Words::isbnCopied() — « ISBN copié » — the one bubble that answers a click rather than reports on something unseen: a copy to the clipboard changes nothing on the screen, so without it the click on the volume&apos;s ISBN looked like a click on nothing.</extracomment>
        <translation>ISBN copiado</translation>
    </message>
    <message>
        <source>Il manque le module d’images WebP de Qt</source>
        <extracomment>Words::webpMissing() — « Il manque le module d’images WebP de Qt », and what to install. Said at startup when Qt cannot read WebP: every cover and every resized page is WebP, and without the plugin the desktop showed a shelf of « Format d&apos;image non supporté » …</extracomment>
        <translation>Falta o módulo de imagens WebP do Qt</translation>
    </message>
    <message>
        <source>Installez qt6-image-formats-plugins pour voir les couvertures et les pages.</source>
        <extracomment>Words::webpMissingRemedy()</extracomment>
        <translation>Instale qt6-image-formats-plugins para ver as capas e as páginas.</translation>
    </message>
    <message>
        <source>Voir</source>
        <extracomment>Words::bubbleOffer() — « Voir », « Réessayer », « Ouvrir le dossier » — the one thing a bubble may offer besides its cross. Nothing for the ones with nothing to propose: a button that only closes is the cross with a word written on it.</extracomment>
        <translation>Ver</translation>
    </message>
    <message>
        <source>Réessayer</source>
        <extracomment>Words::bubbleOffer() — « Voir », « Réessayer », « Ouvrir le dossier » — the one thing a bubble may offer besides its cross. Nothing for the ones with nothing to propose: a button that only closes is the cross with a word written on it.</extracomment>
        <translation>Tentar de novo</translation>
    </message>
    <message>
        <source>Ouvrir le dossier</source>
        <extracomment>Words::bubbleOffer() — « Voir », « Réessayer », « Ouvrir le dossier » — the one thing a bubble may offer besides its cross. Nothing for the ones with nothing to propose: a button that only closes is the cross with a word written on it.</extracomment>
        <translation>Abrir a pasta</translation>
    </message>
    <message>
        <source>Imports terminés</source>
        <extracomment>Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …</extracomment>
        <translation>Importações concluídas</translation>
    </message>
    <message>
        <source>Scans terminés</source>
        <extracomment>Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …</extracomment>
        <translation>Varreduras concluídas</translation>
    </message>
    <message>
        <source>Téléchargements</source>
        <extracomment>Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …</extracomment>
        <translation>Downloads</translation>
    </message>
    <message>
        <source>Échecs</source>
        <extracomment>Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …</extracomment>
        <translation>Falhas</translation>
    </message>
    <message>
        <source>un dossier installé, un fichier rangé</source>
        <extracomment>Words::warnsAbout()</extracomment>
        <translation>uma pasta instalada, um arquivo organizado</translation>
    </message>
    <message>
        <source>et ce que le balayage a trouvé</source>
        <extracomment>Words::warnsAbout()</extracomment>
        <translation>e o que a varredura encontrou</translation>
    </message>
    <message>
        <source>une copie enregistrée sur le disque</source>
        <extracomment>Words::warnsAbout()</extracomment>
        <translation>uma cópia salva no disco</translation>
    </message>
    <message>
        <source>quel qu’en soit le sujet, même si sa ligne est éteinte</source>
        <extracomment>Words::warnsAbout()</extracomment>
        <translation>seja qual for o assunto, mesmo se a linha dele estiver desligada</translation>
    </message>
    <message>
        <source>En haut à gauche</source>
        <extracomment>Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.</extracomment>
        <translation>Canto superior esquerdo</translation>
    </message>
    <message>
        <source>En haut</source>
        <extracomment>Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.</extracomment>
        <translation>Em cima</translation>
    </message>
    <message>
        <source>En haut à droite</source>
        <extracomment>Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.</extracomment>
        <translation>Canto superior direito</translation>
    </message>
    <message>
        <source>En bas à gauche</source>
        <extracomment>Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.</extracomment>
        <translation>Canto inferior esquerdo</translation>
    </message>
    <message>
        <source>En bas</source>
        <extracomment>Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.</extracomment>
        <translation>Embaixo</translation>
    </message>
    <message>
        <source>En bas à droite</source>
        <extracomment>Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.</extracomment>
        <translation>Canto inferior direito</translation>
    </message>
    <message>
        <source>Notifications</source>
        <extracomment>Words::notificationSettings() — « Ce qui vous prévient » and « Où les bulles apparaissent » — the two cards of the third section of the settings, and the section&apos;s own name.</extracomment>
        <translation>Notificações</translation>
    </message>
    <message>
        <source>Ce qui vous prévient</source>
        <extracomment>Words::whatWarnsYou()</extracomment>
        <translation>O que avisa você</translation>
    </message>
    <message>
        <source>Où les bulles apparaissent</source>
        <extracomment>Words::whereBubblesAppear()</extracomment>
        <translation>Onde os balões aparecem</translation>
    </message>
    <message>
        <source>Événement</source>
        <extracomment>Words::eventColumn() — The three columns of the list: « Événement » over the lines themselves, then « Bulle » and « Bureau » over the two switches. The first was missing, and the two that were there made the column of names look like the one thing that needed no …</extracomment>
        <translation>Evento</translation>
    </message>
    <message>
        <source>Bulle</source>
        <extracomment>Words::bubbleColumn()</extracomment>
        <translation>Balão</translation>
    </message>
    <message>
        <source>Bureau</source>
        <extracomment>Words::desktopColumn()</extracomment>
        <translation>Área de trabalho</translation>
    </message>
    <message>
        <source>Choisir où exporter</source>
        <extracomment>Words::exportFolderTitle() — What an export says, from the question of where to the bubble that ends it. The folder is asked every time, so its title is the whole of what the picker needs to be told.</extracomment>
        <translation>Escolher onde exportar</translation>
    </message>
    <message>
        <source>Des éléments existent déjà</source>
        <extracomment>Words::exportConflictTitle()</extracomment>
        <translation>Já existem itens</translation>
    </message>
    <message numerus="yes">
        <source>%n éléments existent déjà dans ce dossier, par exemple «&#xa0;%1&#xa0;».</source>
        <extracomment>Words::exportConflict() — Shown before an export that would overwrite: « 3 éléments existent déjà dans ce dossier, par exemple « Blue Period ». » %n is how many, %1 the first of them. French agrees the verb, so a single one is its own sentence.</extracomment>
        <translation>
            <numerusform>%n item já existe nesta pasta, por exemplo “%1”.</numerusform>
            <numerusform>%n itens já existem nesta pasta, por exemplo “%1”.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n élément existe déjà dans ce dossier, par exemple «&#xa0;%1&#xa0;».</source>
        <extracomment>Words::exportConflict() — The same warning when a single item would be overwritten: « 1 élément existe déjà dans ce dossier, par exemple « Blue Period ». » %n is 1, %1 the item.</extracomment>
        <translation>
            <numerusform>%n item já existe nesta pasta, por exemplo “%1”.</numerusform>
            <numerusform>%n itens já existem nesta pasta, por exemplo “%1”.</numerusform>
        </translation>
    </message>
    <message>
        <source>Remplacer</source>
        <extracomment>Words::exportReplace()
----------
Words::aimChip()
----------
Words::chapterReplaced()</extracomment>
        <translation>Substituir</translation>
    </message>
    <message>
        <source>Compléter</source>
        <extracomment>Words::exportComplete()</extracomment>
        <translation>Completar</translation>
    </message>
    <message>
        <source>Export de «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::exportingNow() — « Export de « Dragon Ball » » — the bar&apos;s name for what is on its way.</extracomment>
        <translation>Exportação de “%1”</translation>
    </message>
    <message>
        <source>Export terminé</source>
        <extracomment>Words::exportDone() — « Export terminé », and under it the folder&apos;s name and the sidecars the disk did not have.</extracomment>
        <translation>Exportação concluída</translation>
    </message>
    <message numerus="yes">
        <source>%1 · %n fichier(s) absent(s) du disque&#xa0;: %2</source>
        <extracomment>Words::exportDoneDetail() — « Blue Period · 2 fichiers absents du disque : a.cbz, b.cbz » — an export that finished but could not copy some files, because the library lists them and the disk no longer has them. %1 is the name of what was exported, %n the number of missing files, %2 their names.</extracomment>
        <translation>
            <numerusform>%1 · %n arquivo ausente do disco: %2</numerusform>
            <numerusform>%1 · %n arquivos ausentes do disco: %2</numerusform>
        </translation>
    </message>
    <message>
        <source>L’export s’est arrêté</source>
        <extracomment>Words::exportStopped()</extracomment>
        <translation>A exportação parou</translation>
    </message>
    <message>
        <source>Il n’y a rien à exporter ici.</source>
        <extracomment>Words::nothingToExport()</extracomment>
        <translation>Não há nada para exportar aqui.</translation>
    </message>
    <message>
        <source>Il manque %1 sur ce disque&#xa0;: %2 à écrire, %3 libres.</source>
        <extracomment>Words::notEnoughRoom() — « Il manque 1,2 Gio sur ce disque : 4,1 Gio à écrire, 2,9 Gio libres. »</extracomment>
        <translation>Faltam %1 neste disco: %2 a gravar, %3 livres.</translation>
    </message>
    <message>
        <source>Le serveur a donné un chemin qui sort du dossier choisi&#xa0;: %1</source>
        <extracomment>Words::exportUnsafePath()</extracomment>
        <translation>O servidor deu um caminho que sai da pasta escolhida: %1</translation>
    </message>
    <message>
        <source>Le dossier %1 n’a pas pu être créé.</source>
        <extracomment>Words::couldNotMakeFolder()</extracomment>
        <translation>Não foi possível criar a pasta %1.</translation>
    </message>
    <message>
        <source>%1 n’a pas pu être écrit.</source>
        <extracomment>Words::couldNotWrite() — « Tome 5.cbz n&apos;a pas pu être écrit. » — a copy that did not reach the disk. Named by the file it was going to be, because that is the only part of it the reader chose.</extracomment>
        <translation>Não foi possível gravar %1.</translation>
    </message>
    <message>
        <source>Il n’y a rien à supprimer ici.</source>
        <extracomment>Words::nothingToErase() — « Il n&apos;y a rien à supprimer ici. » — said when the modal was opened about nothing at all, which is a client fault and not a server one. It is still said rather than swallowed: a confirmation that comes up empty and does nothing is worse …</extracomment>
        <translation>Não há nada para excluir aqui.</translation>
    </message>
    <message>
        <source>Un fichier n’a pas pu être supprimé&#xa0;: %1</source>
        <extracomment>Words::wouldNotGo() — « 2 fichiers n&apos;ont pas pu être supprimés : Tome 4.cbz, Tome 9.cbz » — what the server refused. Named, because « the caller is told exactly which files are still there instead of working it out from a count ».</extracomment>
        <translation>Não foi possível excluir um arquivo: %1</translation>
    </message>
    <message>
        <source>%1 fichiers n’ont pas pu être supprimés&#xa0;: %2</source>
        <extracomment>Words::wouldNotGo() — « 2 fichiers n&apos;ont pas pu être supprimés : Tome 4.cbz, Tome 9.cbz » — what the server refused. Named, because « the caller is told exactly which files are still there instead of working it out from a count ».</extracomment>
        <translation>Não foi possível excluir %1 arquivos: %2</translation>
    </message>
    <message>
        <source>ici</source>
        <extracomment>Words::hereToo() — « 29 albums · ici » — what a tile says under its name, with the mark that it is the one being read. Appended to that line rather than drawn beside it: a tile has one grey line, and a mark floating over a cover would have to be placed again …</extracomment>
        <translation>aqui</translation>
    </message>
    <message>
        <source>%1 · ici</source>
        <translation>%1 · aqui</translation>
    </message>
    <message>
        <source>Qui lit&#xa0;?</source>
        <extracomment>Words::whoReads() — « Qui lit ? » — the question, and the name of the screen that asks it.</extracomment>
        <translation>Quem está lendo?</translation>
    </message>
    <message>
        <source>Ce code n’est pas le bon.</source>
        <extracomment>Words::wrongCode() — « Ce code n’est pas le bon. » — said by every route that takes the code, and not the server&apos;s own « code », which `keyRefused` would turn into a sentence about the key.</extracomment>
        <translation>Este código não é o certo.</translation>
    </message>
    <message>
        <source>Principal</source>
        <extracomment>Words::profileNote() — What stands under a profile&apos;s name in a list: « Principal » for the first, nothing for a reader, « Jusqu’à 12 ans » for a restricted profile, and a plain « Restreint » when that profile is of a kind this client was not taught or has no age.</extracomment>
        <translation>Principal</translation>
    </message>
    <message>
        <source>Jusqu’à %1</source>
        <extracomment>Words::profileNote() — What stands under a profile&apos;s name in a list: « Principal » for the first, nothing for a reader, « Jusqu’à 12 ans » for a restricted profile, and a plain « Restreint » when that profile is of a kind this client was not taught or has no age.</extracomment>
        <translation>Até %1</translation>
    </message>
    <message>
        <source>Restreint</source>
        <extracomment>Words::profileNote() — What stands under a profile&apos;s name in a list: « Principal » for the first, nothing for a reader, « Jusqu’à 12 ans » for a restricted profile, and a plain « Restreint » when that profile is of a kind this client was not taught or has no age.
----------
Words::restrictedRole() — The second role.</extracomment>
        <translation>Restrito</translation>
    </message>
    <message>
        <source>Ajouter</source>
        <extracomment>Words::addOne() — The button that adds a profile from the « Qui lit ? » screen.
----------
Words::aimChip()
----------
Words::seriesNewChip()</extracomment>
        <translation>Adicionar</translation>
    </message>
    <message>
        <source>Retenir sur cet appareil</source>
        <extracomment>Words::keepOnThisDevice() — The switch that makes a choice outlast the session: this device opens on that profile next time.</extracomment>
        <translation>Lembrar neste dispositivo</translation>
    </message>
    <message>
        <source>Gérer les profils</source>
        <extracomment>Words::manageProfiles() — The way from « Qui lit ? » to the screen that edits the profiles.</extracomment>
        <translation>Gerenciar perfis</translation>
    </message>
    <message>
        <source>Changer de profil demande le code.</source>
        <extracomment>Words::switchNeedsCode() — Under the profile list when a restricted profile is current: leaving it is guarded.</extracomment>
        <translation>Trocar de perfil exige o código.</translation>
    </message>
    <message>
        <source>Revenir à l’étagère</source>
        <extracomment>Words::backToShelf() — Leaves « Qui lit ? » without choosing, for a profile that is already current.</extracomment>
        <translation>Voltar à estante</translation>
    </message>
    <message>
        <source>Passer à %1</source>
        <extracomment>Words::switchToProfile() — « Passer à Camille » — the name goes in the string, so a screen never concatenates one.</extracomment>
        <translation>Mudar para %1</translation>
    </message>
    <message>
        <source>Quitter votre profil demande le code.</source>
        <extracomment>Words::leaveNeedsCode() — Said when the current profile is restricted and another is picked.</extracomment>
        <translation>Sair do seu perfil exige o código.</translation>
    </message>
    <message>
        <source>Saisissez le code.</source>
        <extracomment>Words::enterCode() — Asks for the code, on every screen that takes it.</extracomment>
        <translation>Digite o código.</translation>
    </message>
    <message>
        <source>Ajouter un profil</source>
        <extracomment>Words::addAProfile() — Title of the sheet that creates a profile, and its button.</extracomment>
        <translation>Adicionar um perfil</translation>
    </message>
    <message>
        <source>L’ajout d’un profil est protégé par le code.</source>
        <extracomment>Words::addNeedsCode() — Why the code is asked before the form that adds a profile.</extracomment>
        <translation>Adicionar um perfil é protegido pelo código.</translation>
    </message>
    <message>
        <source>Code oublié&#xa0;?</source>
        <extracomment>Words::forgotCode() — The link under the code field.</extracomment>
        <translation>Esqueceu o código?</translation>
    </message>
    <message>
        <source>sudo leaf-server profile reset-code</source>
        <extracomment>Words::resetCodeCommand() — That command, as it is typed on the server: a `sudo` and not a sentence, so it is never translated, and kept here so that the screen does not spell it either.</extracomment>
        <translation>sudo leaf-server profile reset-code</translation>
    </message>
    <message>
        <source>Valider</source>
        <extracomment>Words::confirm() — Confirms a sheet that asks for the code.</extracomment>
        <translation>Confirmar</translation>
    </message>
    <message>
        <source>Nouveau profil</source>
        <extracomment>Words::newProfile() — Title of the form, as opposed to the sheet that guards it.</extracomment>
        <translation>Novo perfil</translation>
    </message>
    <message>
        <source>Votre profil</source>
        <extracomment>Words::yourProfile() — Title of the form when the profile being edited is the current one.</extracomment>
        <translation>Seu perfil</translation>
    </message>
    <message>
        <source>Modifier %1</source>
        <extracomment>Words::editProfile() — Title of the form for another profile: « Modifier Camille ».</extracomment>
        <translation>Editar %1</translation>
    </message>
    <message>
        <source>Une couleur déjà prise porte l’initiale de son profil.</source>
        <extracomment>Words::takenColourNote() — Explains the initial drawn on a taken swatch.</extracomment>
        <translation>Uma cor já usada mostra a inicial do perfil.</translation>
    </message>
    <message>
        <source>Ce que ce profil peut faire</source>
        <extracomment>Words::whatItMayDo() — Heading of the rights block.</extracomment>
        <translation>O que este perfil pode fazer</translation>
    </message>
    <message>
        <source>Lecteur</source>
        <comment>profile role</comment>
        <extracomment>Words::readerRole() — The first of the two roles a profile can be given.</extracomment>
        <translation>Leitor</translation>
    </message>
    <message>
        <source>Modifier</source>
        <extracomment>Words::mayEdit() — Right to edit.
----------
Words::seriesChangedChip()</extracomment>
        <translation>Editar</translation>
    </message>
    <message>
        <source>Ce profil lit, et fait en plus ce que vous cochez.</source>
        <extracomment>Words::readerExplained() — Under the « Lecteur » role.</extracomment>
        <translation>Este perfil lê e faz também o que você marcar.</translation>
    </message>
    <message>
        <source>Ce profil ne fait que lire, et seulement les séries dont l’âge indiqué ne dépasse pas la limite choisie. Une série sans âge indiqué lui reste cachée.</source>
        <extracomment>Words::restrictedExplained() — Under the « Restreint » role.</extracomment>
        <translation>Este perfil só lê, e apenas as séries cuja faixa etária indicada não passa do limite escolhido. Uma série sem faixa etária indicada fica oculta para ele.</translation>
    </message>
    <message>
        <source>Âge maximal</source>
        <extracomment>Words::seriesUpTo() — Label of the age picker.</extracomment>
        <translation>Idade máxima</translation>
    </message>
    <message>
        <source>Mois de naissance</source>
        <extracomment>Words::bornIn() — Label of the two fields that take a restricted profile&apos;s birth month.</extracomment>
        <translation>Mês de nascimento</translation>
    </message>
    <message>
        <source>MM</source>
        <extracomment>Words::monthHint() — What the month field is waiting for: two digits.</extracomment>
        <translation>MM</translation>
    </message>
    <message>
        <source>AAAA</source>
        <extracomment>Words::yearHint() — What the year field is waiting for: four digits.</extracomment>
        <translation>AAAA</translation>
    </message>
    <message>
        <source>L’âge se met à jour tout seul. Le profil cesse d’être restreint à 18 ans, ou plus tard si une série de la bibliothèque demande un âge plus élevé.</source>
        <extracomment>Words::ageLimitNote() — Under the birth month: the age is worked out from it, and the profile is let go at eighteen, or later if a series asks more.</extracomment>
        <translation>A idade se atualiza sozinha. O perfil deixa de ser restrito aos 18 anos, ou mais tarde se uma série da biblioteca pedir uma idade maior.</translation>
    </message>
    <message numerus="yes">
        <source>%n an(s)</source>
        <extracomment>Words::yearsOld() — An age, as the age limit of a restricted profile: « 12 ans ». %n is the age.</extracomment>
        <translation>
            <numerusform>%n ano</numerusform>
            <numerusform>%n anos</numerusform>
        </translation>
    </message>
    <message>
        <source>Le code, à créer</source>
        <extracomment>Words::codeToCreate() — Heading of the block that sets the code.</extracomment>
        <translation>O código, a criar</translation>
    </message>
    <message>
        <source>Votre code de secours</source>
        <extracomment>Words::recoveryTitle() — « Votre code de secours » — the window that shows it, and the card that draws another.</extracomment>
        <translation>Seu código de recuperação</translation>
    </message>
    <message>
        <source>Notez-le et gardez-le à part, pas sur cet appareil&#xa0;: il ne sera plus montré. Si vous oubliez le code, il permet d’en choisir un nouveau, depuis n’importe quel appareil.</source>
        <extracomment>Words::recoveryExplained() — What the window says under it: write it down, keep it apart, it is not shown again, and what it is for.</extracomment>
        <translation>Anote-o e guarde-o à parte, não neste dispositivo: ele não será mostrado de novo. Se você esquecer o código, ele permite escolher um novo, a partir de qualquer dispositivo.</translation>
    </message>
    <message>
        <source>J’ai noté mon code de secours</source>
        <extracomment>Words::recoveryNoted() — « J’ai noté mon code de secours » — the one button of that window. Not « OK »: the window cannot be reopened, and the button is where the person says they have it.</extracomment>
        <translation>Anotei meu código de recuperação</translation>
    </message>
    <message>
        <source>Si vous oubliez le code, ce code de secours permet d’en choisir un nouveau, depuis n’importe quel appareil, sans passer par le serveur. Il n’est montré qu’une fois.</source>
        <extracomment>Words::recoveryCardExplained() — What the card in the profiles tab says it is for, and the button that draws another.</extracomment>
        <translation>Se você esquecer o código, este código de recuperação permite escolher um novo, a partir de qualquer dispositivo, sem passar pelo servidor. Ele só é mostrado uma vez.</translation>
    </message>
    <message>
        <source>Créer un nouveau code de secours</source>
        <extracomment>Words::recoveryRedraw()</extracomment>
        <translation>Criar um novo código de recuperação</translation>
    </message>
    <message>
        <source>L’ancien cesse de fonctionner tout de suite.</source>
        <extracomment>Words::recoveryRedrawNote() — Under that button: the old one stops working.</extracomment>
        <translation>O antigo deixa de funcionar imediatamente.</translation>
    </message>
    <message>
        <source>Entrez votre code de secours, puis choisissez un nouveau code.</source>
        <extracomment>Words::recoverExplained() — In the window of a forgotten code: what to type, and the two fields&apos; placeholders.</extracomment>
        <translation>Digite seu código de recuperação e escolha um novo código.</translation>
    </message>
    <message>
        <source>Code de secours</source>
        <extracomment>Words::recoveryField()</extracomment>
        <translation>Código de recuperação</translation>
    </message>
    <message>
        <source>Nouveau code</source>
        <extracomment>Words::newCodeField()</extracomment>
        <translation>Novo código</translation>
    </message>
    <message>
        <source>Le code est enregistré, mais son code de secours n’a pas pu être créé&#xa0;: %1 Créez-le depuis l’onglet %2, avec «&#xa0;%3&#xa0;».</source>
        <extracomment>Words::recoveryNotDrawn() — Said when a code was saved but its recovery code could not be drawn. %1 is why (a sentence); %2 is the name of the Profiles tab and %3 the name of the button that draws a new recovery code, between quotation marks, both worded elsewhere in the application.</extracomment>
        <translation>O código foi salvo, mas o código de recuperação dele não pôde ser criado: %1 Crie-o na aba %2, com “%3”.</translation>
    </message>
    <message>
        <source>Code actuel</source>
        <extracomment>Words::currentCode() — « Code actuel » — the field that proves the code is known before it is changed or taken off, and the sentence under it. The principal&apos;s profile proves nothing of the kind: a device that keeps the principal opens on it with no code.</extracomment>
        <translation>Código atual</translation>
    </message>
    <message>
        <source>Changer le code, ou le retirer, demande celui qui est en place.</source>
        <extracomment>Words::currentCodeAsked()</extracomment>
        <translation>Alterar o código ou removê-lo exige o que está em uso.</translation>
    </message>
    <message>
        <source>Remplacer le code</source>
        <extracomment>Words::replaceCode() — « Remplacer le code » — the button of that window.</extracomment>
        <translation>Substituir o código</translation>
    </message>
    <message>
        <source>Ce code de secours n’est pas le bon.</source>
        <extracomment>Words::wrongRecovery() — « Ce code de secours n’est pas le bon. »</extracomment>
        <translation>Este código de recuperação não é o certo.</translation>
    </message>
    <message>
        <source>Pas de code de secours&#xa0;? Il ne reste que le serveur, avec cette commande&#xa0;:</source>
        <extracomment>Words::noRecoveryCommand() — Under the fields: no recovery code, so the terminal is the way, with the command below.</extracomment>
        <translation>Sem código de recuperação? Só resta o servidor, com este comando:</translation>
    </message>
    <message>
        <source>Le code</source>
        <extracomment>Words::codeFirst() — Label of the confirmation field. The placeholder of the first code field, as « Une seconde fois » is the second&apos;s: a field left blank beside one that says what it wants read as the one that was forgotten.</extracomment>
        <translation>O código</translation>
    </message>
    <message>
        <source>Une seconde fois</source>
        <extracomment>Words::codeAgain() — The second code field&apos;s placeholder.</extracomment>
        <translation>Uma segunda vez</translation>
    </message>
    <message>
        <source>Un code</source>
        <extracomment>Words::aCode() — Label of the first field.</extracomment>
        <translation>Um código</translation>
    </message>
    <message>
        <source>Il est demandé</source>
        <extracomment>Words::whenCodeAsked() — Heading of the list of moments the code is asked.</extracomment>
        <translation>Ele é pedido</translation>
    </message>
    <message>
        <source>Pour quitter un profil restreint</source>
        <extracomment>Words::toLeaveRestricted() — First of those moments.</extracomment>
        <translation>Para sair de um perfil restrito</translation>
    </message>
    <message>
        <source>Aussi pour revenir à votre profil</source>
        <extracomment>Words::alsoToComeBack() — Second of those moments.</extracomment>
        <translation>Também para voltar ao seu perfil</translation>
    </message>
    <message>
        <source>C’est le profil principal&#xa0;: vous gérez les autres profils, les appareils et la bibliothèque.</source>
        <extracomment>Words::principalExplained() — Shown on the principal profile&apos;s form, where there are no rights to tick.</extracomment>
        <translation>É o perfil principal: você gerencia os outros perfis, os dispositivos e a biblioteca.</translation>
    </message>
    <message>
        <source>Le seul code de Leaf, de 4 à 8 caractères. Facultatif tant qu’aucun profil n’est restreint&#xa0;; il devient obligatoire avec le premier.</source>
        <extracomment>Words::codeHintFree() — Under the code block while no profile is restricted.</extracomment>
        <translation>O único código do Leaf, de 4 a 8 caracteres. Opcional enquanto nenhum perfil for restrito; passa a ser obrigatório com o primeiro.</translation>
    </message>
    <message>
        <source>Le seul code de Leaf, de 4 à 8 caractères. Il ne peut pas être retiré tant qu’un profil est restreint, ici %1.</source>
        <extracomment>Words::codeHintHeld() — Under the code block once one is: it names that profile.</extracomment>
        <translation>O único código do Leaf, de 4 a 8 caracteres. Não pode ser removido enquanto um perfil for restrito, aqui %1.</translation>
    </message>
    <message>
        <source>Profil principal</source>
        <extracomment>Words::principalKind() — Kind line of the principal.</extracomment>
        <translation>Perfil principal</translation>
    </message>
    <message>
        <source>Profil lecteur</source>
        <extracomment>Words::readerKind() — Kind line of a reader.</extracomment>
        <translation>Perfil leitor</translation>
    </message>
    <message>
        <source>Profil restreint</source>
        <extracomment>Words::restrictedKind() — Kind line of a restricted profile.</extracomment>
        <translation>Perfil restrito</translation>
    </message>
    <message>
        <source>vous</source>
        <extracomment>Words::youMark() — The mark on the profile that is current here.</extracomment>
        <translation>você</translation>
    </message>
    <message>
        <source>retenu sur cet ordinateur</source>
        <extracomment>Words::retainedHere() — This device opens on this profile.</extracomment>
        <translation>lembrado neste computador</translation>
    </message>
    <message>
        <source>retenu sur %1</source>
        <extracomment>Words::retainedOn() — Another device opens on it.</extracomment>
        <translation>lembrado em %1</translation>
    </message>
    <message numerus="yes">
        <source>séries jusqu’à %n an(s)</source>
        <extracomment>Words::seriesUpToYears() — Under the age limit of a restricted profile: « séries jusqu’à 12 ans ». %n is the age.</extracomment>
        <translation>
            <numerusform>séries até %n ano</numerusform>
            <numerusform>séries até %n anos</numerusform>
        </translation>
    </message>
    <message>
        <source>Supprimer %1&#xa0;?</source>
        <extracomment>Words::eraseProfile() — « Supprimer Camille ? » — the confirmation&apos;s title.</extracomment>
        <translation>Excluir %1?</translation>
    </message>
    <message>
        <source>Les lectures en cours et les préférences de ce profil seront effacées.</source>
        <extracomment>Words::eraseConsequence() — What deleting a profile costs.</extracomment>
        <translation>As leituras em andamento e as preferências deste perfil serão apagadas.</translation>
    </message>
    <message>
        <source>Les appareils qui le retenaient demanderont qui lit. Les tomes de la bibliothèque ne bougent pas.</source>
        <extracomment>Words::eraseLeavesDevices() — And what it does not: the devices it sat on ask again, the volumes stay.</extracomment>
        <translation>Os dispositivos que o lembravam vão perguntar quem está lendo. Os volumes da biblioteca não mudam.</translation>
    </message>
    <message>
        <source>Supprimer %1</source>
        <extracomment>Words::eraseProfileButton() — The confirmation&apos;s button: « Supprimer Inès ». The name again, so that the button that cannot be undone says on whom.</extracomment>
        <translation>Excluir %1</translation>
    </message>
    <message>
        <source>Ajouter %1</source>
        <extracomment>Words::addProfileButton() — The form&apos;s button when it creates: « Ajouter Inès », or « Ajouter » before a name is typed.</extracomment>
        <translation>Adicionar %1</translation>
    </message>
    <message>
        <source>Il n’y a pas encore de code, et un profil restreint en demande un&#xa0;: c’est lui qui permet d’en sortir. De 4 à 8 caractères, à saisir deux fois. Dans votre profil, vous choisirez s’il protège aussi le retour vers le vôtre.</source>
        <extracomment>Words::firstCodeHint() — Under « Le code, à créer », when the first restricted profile is the reason for the code.</extracomment>
        <translation>Ainda não há código, e um perfil restrito exige um: é ele que permite sair. De 4 a 8 caracteres, digitados duas vezes. No seu perfil, você escolherá se ele também protege a volta ao seu.</translation>
    </message>
    <message>
        <source>Ce profil pourra changer son nom et sa couleur, comme vous. Les droits et les profils restreints, c’est le profil principal, %1, qui les gère.</source>
        <extracomment>Words::principalManages() — The form a reader opens: what the new profile will be able to do, and who decides the rest.</extracomment>
        <translation>Este perfil poderá mudar o próprio nome e a cor, como você. As permissões e os perfis restritos ficam com o perfil principal, %1.</translation>
    </message>
    <message>
        <source>Émeraude</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Esmeralda</translation>
    </message>
    <message>
        <source>Sapin</source>
        <translation>Abeto</translation>
    </message>
    <message>
        <source>Sauge</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Sálvia</translation>
    </message>
    <message>
        <source>Olive</source>
        <translation>Oliva</translation>
    </message>
    <message>
        <source>Ocre</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Ocre</translation>
    </message>
    <message>
        <source>Ambre</source>
        <translation>Âmbar</translation>
    </message>
    <message>
        <source>Corail</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Coral</translation>
    </message>
    <message>
        <source>Framboise</source>
        <translation>Framboesa</translation>
    </message>
    <message>
        <source>Rose</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Rosa</translation>
    </message>
    <message>
        <source>Prune</source>
        <translation>Ameixa</translation>
    </message>
    <message>
        <source>Violet</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Violeta</translation>
    </message>
    <message>
        <source>Indigo</source>
        <translation>Índigo</translation>
    </message>
    <message>
        <source>Bleu</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Azul</translation>
    </message>
    <message>
        <source>Azur</source>
        <translation>Celeste</translation>
    </message>
    <message>
        <source>Ardoise</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>Ardósia</translation>
    </message>
    <message>
        <source>Terre</source>
        <translation>Terra</translation>
    </message>
    <message>
        <source>%1, déjà prise par %2</source>
        <extracomment>Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.</extracomment>
        <translation>%1, já usada por %2</translation>
    </message>
    <message>
        <source>Profils</source>
        <extracomment>Words::profilesTab() — Tab of the settings screen.</extracomment>
        <translation>Perfis</translation>
    </message>
    <message>
        <source>Ce que chacun peut faire</source>
        <extracomment>Words::whatEachMayDo() — Heading of the rights summary.</extracomment>
        <translation>O que cada um pode fazer</translation>
    </message>
    <message>
        <source>Appareils</source>
        <extracomment>Words::devicesTab() — Tab.</extracomment>
        <translation>Dispositivos</translation>
    </message>
    <message>
        <source>À propos</source>
        <extracomment>Words::aboutTab() — Tab.</extracomment>
        <translation>Sobre</translation>
    </message>
    <message>
        <source>À l’ouverture</source>
        <extracomment>Words::atOpening() — Heading of what the application opens on.</extracomment>
        <translation>Ao abrir</translation>
    </message>
    <message>
        <source>Sur cet ordinateur, Leaf s’ouvre sur</source>
        <extracomment>Words::opensOnThisComputer() — Lead-in of the choice that follows it.</extracomment>
        <translation>Neste computador, o Leaf abre em</translation>
    </message>
    <message>
        <source>Demander qui lit</source>
        <extracomment>Words::askWhoReads() — The choice that makes « Qui lit ? » come first.</extracomment>
        <translation>Perguntar quem está lendo</translation>
    </message>
    <message>
        <source>Les autres appareils</source>
        <extracomment>Words::otherDevices() — Heading of the list of the other devices.</extracomment>
        <translation>Os outros dispositivos</translation>
    </message>
    <message>
        <source>Vu le %1</source>
        <extracomment>Words::deviceSeen() — « Vu le 19 octobre 2026, 14:32 »: when that device last asked the server, to the minute. Absolute, as `moment` — a device left on a shelf for a month is told by its date. Empty until the server has heard from it.</extracomment>
        <translation>Visto em %1</translation>
    </message>
    <message>
        <source>S’ouvre sur %1</source>
        <extracomment>Words::opensOn() — What one of them opens on.</extracomment>
        <translation>Abre em %1</translation>
    </message>
    <message>
        <source>Retirer cet appareil</source>
        <extracomment>Words::removeDevice() — Unlinks it.</extracomment>
        <translation>Remover este dispositivo</translation>
    </message>
    <message numerus="yes">
        <source>%n série(s) pour vous</source>
        <extracomment>Words::seriesForYou() — How many series a profile may read, in the list of profiles: « 120 séries pour vous ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n série para você</numerusform>
            <numerusform>%n séries para você</numerusform>
        </translation>
    </message>
    <message>
        <source>Raccourcis clavier</source>
        <extracomment>Words::shortcuts() — Heading of the shortcuts list.</extracomment>
        <translation>Atalhos de teclado</translation>
    </message>
    <message>
        <source>Ce client</source>
        <extracomment>Words::thisClient() — About: the application.</extracomment>
        <translation>Este aplicativo</translation>
    </message>
    <message>
        <source>Le serveur</source>
        <extracomment>Words::serverHeading() — About: the server. `theServer` is the reader&apos;s name for it, in a sentence about whether it answers.</extracomment>
        <translation>O servidor</translation>
    </message>
    <message>
        <source>Gérer les autres profils et leurs droits&#xa0;: c’est le rôle du profil principal, %1.</source>
        <extracomment>Words::managedByPrincipal() — The reader&apos;s Profils tab, under their own row: who manages the rest, by name.</extracomment>
        <translation>Gerenciar os outros perfis e suas permissões: é o papel do perfil principal, %1.</translation>
    </message>
    <message>
        <source>Le profil de %1, restreint, ne fait que lire, quoi qu’il arrive.</source>
        <extracomment>Words::onlyReads() — « Ce que chacun peut faire », in place of the boxes, for a restricted profile.</extracomment>
        <translation>O perfil de %1, restrito, só lê, aconteça o que acontecer.</translation>
    </message>
    <message>
        <source>Modifier, c’est changer les informations d’une série ou d’un tome. Vous, profil principal, pouvez tout faire&#xa0;; un nouveau profil ne fait que lire tant que rien n’est coché.</source>
        <extracomment>Words::rightsExplained() — Under the boxes: what « Modifier » covers, and what a new profile starts with.</extracomment>
        <translation>Editar é alterar as informações de uma série ou de um volume. Você, perfil principal, pode tudo; um novo perfil só lê enquanto nada estiver marcado.</translation>
    </message>
    <message>
        <source>Retirer un appareil coupe sa clé tout de suite&#xa0;: une tablette perdue ne lit plus rien. Chacun peut faire retenir son propre profil depuis «&#xa0;Qui lit&#xa0;?&#xa0;»&#xa0;; qu’un appareil s’ouvre sur un profil restreint, vous seul le décidez, ici.</source>
        <extracomment>Words::devicesExplained() — Under the other devices: what removing one does, and who decides what a device opens on.</extracomment>
        <translation>Remover um dispositivo corta a chave dele na hora: um tablet perdido não lê mais nada. Cada pessoa pode fazer o próprio perfil ser lembrado em “Quem está lendo?”; que um dispositivo abra em um perfil restrito, só você decide, aqui.</translation>
    </message>
    <message>
        <source>Supprimer un profil efface ses lectures en cours et ses préférences&#xa0;; les appareils qui le retenaient demanderont qui lit.</source>
        <extracomment>Words::eraseExplained() — Under the list of profiles: what deleting one costs, said before anyone reaches the bin.</extracomment>
        <translation>Excluir um perfil apaga as leituras em andamento e as preferências dele; os dispositivos que o lembravam vão perguntar quem está lendo.</translation>
    </message>
    <message>
        <source>Demande qui lit à l’ouverture</source>
        <extracomment>Words::asksWhoReadsThere() — Another device that keeps no profile: it asks who reads when it opens.</extracomment>
        <translation>Pergunta quem está lendo ao abrir</translation>
    </message>
    <message>
        <source>Choisir son profil</source>
        <extracomment>Words::chooseItsProfile() — The pencil beside another device: it chooses the profile that device keeps.</extracomment>
        <translation>Escolher o perfil dele</translation>
    </message>
    <message>
        <source>Retirer %1&#xa0;?</source>
        <extracomment>Words::removeDeviceQuestion() — The confirmation before a device is removed, and what it costs.</extracomment>
        <translation>Remover %1?</translation>
    </message>
    <message>
        <source>Sa clé cesse de fonctionner tout de suite. Pour qu’il lise de nouveau, il faudra le relier.</source>
        <extracomment>Words::removeDeviceConsequence()</extracomment>
        <translation>A chave dele deixa de funcionar na hora. Para ele voltar a ler, será preciso vinculá-lo de novo.</translation>
    </message>
    <message>
        <source>Chercher</source>
        <extracomment>Words::appShortcut()</extracomment>
        <translation>Buscar</translation>
    </message>
    <message>
        <source>Aller d’un élément à l’autre</source>
        <extracomment>Words::appShortcut()</extracomment>
        <translation>Ir de um item a outro</translation>
    </message>
    <message>
        <source>Ouvrir, activer</source>
        <extracomment>Words::appShortcut()</extracomment>
        <translation>Abrir, ativar</translation>
    </message>
    <message>
        <source>Le menu d’une série</source>
        <extracomment>Words::appShortcut()</extracomment>
        <translation>O menu de uma série</translation>
    </message>
    <message>
        <source>Les raccourcis du lecteur, quand un tome est ouvert</source>
        <extracomment>Words::appShortcut()</extracomment>
        <translation>Os atalhos do leitor, quando um volume está aberto</translation>
    </message>
    <message>
        <source>Ces touches valent partout, sauf dans le lecteur, qui a les siennes.</source>
        <extracomment>Words::appShortcutsScope() — Above that list: where its keys hold. Not in the reader, whose keys are others — Space and the arrows turn pages there — and whose own list is the last line of this one.</extracomment>
        <translation>Estas teclas valem em todo lugar, exceto no leitor, que tem as suas.</translation>
    </message>
    <message>
        <source>Version de Leaf</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Versão do Leaf</translation>
    </message>
    <message>
        <source>Qt, la bibliothèque graphique</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Qt, a biblioteca gráfica</translation>
    </message>
    <message>
        <source>Accès</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Acesso</translation>
    </message>
    <message>
        <source>Version de l’API</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Versão da API</translation>
    </message>
    <message>
        <source>Version du format</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Versão do formato</translation>
    </message>
    <message>
        <source>Version du serveur</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Versão do servidor</translation>
    </message>
    <message>
        <source>Mise à jour</source>
        <extracomment>Words::aboutFact()</extracomment>
        <translation>Atualização</translation>
    </message>
    <message>
        <source>Leaf %1 est sortie</source>
        <extracomment>Words::updateAvailable() — In Settings › About: a later release of Leaf exists. %1 is its version, « 1.1.0 ».</extracomment>
        <translation>O Leaf %1 foi lançado</translation>
    </message>
    <message>
        <source>Elle arrivera avec les mises à jour de Flatpak.</source>
        <extracomment>Words::updateArrives() — Under the application&apos;s notice, installed with Flatpak.</extracomment>
        <translation>Ela chegará com as atualizações do Flatpak.</translation>
    </message>
    <message>
        <source>Elle arrivera avec les mises à jour du système.</source>
        <translation>Ela chegará com as atualizações do sistema.</translation>
    </message>
    <message>
        <source>À installer sur la machine du serveur&#xa0;: par les mises à jour du système, par «&#xa0;docker compose pull&#xa0;», ou avec le nouvel installeur sous Windows.</source>
        <extracomment>Words::serverUpdateHow() — Under the server&apos;s notice: how to update it, on the machine it runs on.</extracomment>
        <translation>Para instalar na máquina do servidor: pelas atualizações do sistema, com “docker compose pull” ou com o novo instalador no Windows.</translation>
    </message>
    <message>
        <source>Installer la mise à jour</source>
        <extracomment>Words::installUpdate() — The Windows button that downloads and installs the later release.</extracomment>
        <translation>Instalar a atualização</translation>
    </message>
    <message>
        <source>La mise à jour n’a pas pu être téléchargée — %1</source>
        <extracomment>Words::updateFailed() — %1 is the network&apos;s own words for what failed, or a file&apos;s path.</extracomment>
        <translation>Não foi possível baixar a atualização — %1</translation>
    </message>
    <message>
        <source>Le fichier téléchargé n’est pas celui de la publication&#xa0;: rien n’a été installé.</source>
        <extracomment>Words::updateUnverified() — The downloaded installer is not the one the release lists: nothing was run.</extracomment>
        <translation>O arquivo baixado não é o da publicação: nada foi instalado.</translation>
    </message>
    <message>
        <source>Fermé&#xa0;: il faut une clé</source>
        <extracomment>Words::libraryAccess() — « Fermé : il faut une clé » / « Ouvert, sur cet ordinateur seulement ».</extracomment>
        <translation>Fechado: exige uma chave</translation>
    </message>
    <message>
        <source>Ouvert, sur cet ordinateur seulement</source>
        <translation>Aberto, só neste computador</translation>
    </message>
    <message>
        <source>L’API est la langue que parlent le client et le serveur&#xa0;: s’ils n’ont pas la même, ils ne se comprennent pas. Le format est celui des fichiers de la bibliothèque, lus par le serveur.</source>
        <extracomment>Words::apiExplained() — Under the server&apos;s card: what the two numbers are, since neither says so on its own.</extracomment>
        <translation>A API é a língua que o cliente e o servidor falam: se não for a mesma, eles não se entendem. O formato é o dos arquivos da biblioteca, lidos pelo servidor.</translation>
    </message>
    <message>
        <source>Un autre fichier porte aussi le numéro %1</source>
        <extracomment>Words::sameNumberTwice() — A doubt on a file of the import: another file of the same series has the same number. %1 is that number.</extracomment>
        <translation>Outro arquivo também tem o número %1</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» n’est pas un ordre de cet univers</source>
        <extracomment>Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order&apos;s declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …</extracomment>
        <translation>“%1” não é uma ordem deste universo</translation>
    </message>
    <message>
        <source>une inclusion ne porte rien d’autre&#xa0;: ni œuvre, ni unité, ni édition, ni plage</source>
        <extracomment>Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order&apos;s declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …</extracomment>
        <translation>uma inclusão não carrega mais nada: nem obra, nem unidade, nem edição, nem intervalo</translation>
    </message>
    <message>
        <source>inclure «&#xa0;%1&#xa0;» ramène à cet ordre</source>
        <extracomment>Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order&apos;s declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …</extracomment>
        <translation>incluir “%1” leva de volta a esta ordem</translation>
    </message>
    <message>
        <source>Ordre «&#xa0;%1&#xa0;», étape %2&#xa0;: %3</source>
        <extracomment>Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order&apos;s declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …</extracomment>
        <translation>Ordem “%1”, etapa %2: %3</translation>
    </message>
    <message>
        <source>Cet univers a plus d’ordres, ou d’étapes, que le serveur n’en lit&#xa0;: le reste est laissé de côté</source>
        <extracomment>Words::ordersPastTheCeiling() — « Cet univers a plus d’ordres, ou d’étapes, que le serveur n’en lit : le reste est laissé de côté » — under the orders of a universe past the ceilings. A doubt, not a refusal.</extracomment>
        <translation>Este universo tem mais ordens, ou etapas, do que o servidor lê: o resto é deixado de lado</translation>
    </message>
    <message numerus="yes">
        <source>%n étape(s)</source>
        <extracomment>Words::orderLine() — « 5 séries · 7 étapes, dont 3 recopiées » — the line under an order. `flat` is what it reads once its inclusions are read in place; `copied` is the steps that are not its own to write: read from an included order when it `includes` one (« …
----------
Words::flatSteps() — « 7 étapes », « 1 étape » — an order once flattened.</extracomment>
        <translation>
            <numerusform>%n etapa</numerusform>
            <numerusform>%n etapas</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>dont %n incluse(s)</source>
        <extracomment>Words::orderLine() — The end of the line under an order, when some of its steps are not its own to write: « …, dont 3 incluses » when the order includes another one, « …, dont 3 recopiées » when it copies the steps of one. %n is how many steps.</extracomment>
        <translation>
            <numerusform>dos quais %n incluída</numerusform>
            <numerusform>dos quais %n incluídas</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>dont %n recopiée(s)</source>
        <translation>
            <numerusform>dos quais %n copiada</numerusform>
            <numerusform>dos quais %n copiadas</numerusform>
        </translation>
    </message>
    <message>
        <source>Son numéro est tiré de son nom, et rien d’autre n’a pu y être lu.</source>
        <extracomment>Words::archiveUnreadable() — Over the sheet of an archive that did not open: `why` is the archive&apos;s own trouble, and what follows is what it costs — a number from the name, and nothing else.</extracomment>
        <translation>O número dele vem do nome, e nada mais pôde ser lido.</translation>
    </message>
    <message>
        <source>Le ComicInfo.xml de cette archive est illisible&#xa0;: il y reste, et rien n’en est repris.</source>
        <extracomment>Words::comicInfoUnreadable() — Beside a volume whose ComicInfo.xml could not be read: it stays in the archive, since nothing is removed that was not read.</extracomment>
        <translation>O ComicInfo.xml deste arquivo compactado é ilegível: ele continua lá, e nada dele é aproveitado.</translation>
    </message>
    <message>
        <source>Le oneshot.json de cette archive est illisible&#xa0;: il y reste, et elle n’est pas lue comme un livre seul.</source>
        <extracomment>Words::oneShotUnreadable() — Beside an archive whose `oneshot.json` is not a JSON object, or could not be read: it stays in the archive, and the archive is read as the server will read it — not a book.</extracomment>
        <translation>O oneshot.json deste arquivo compactado é ilegível: ele continua lá, e o arquivo não é lido como um livro único.</translation>
    </message>
    <message>
        <source>Le fichier «&#xa0;%1&#xa0;» n’est pas un objet JSON&#xa0;: il ne peut être ni lu ni complété.</source>
        <extracomment>Words::sidecarUnreadable() — A metadata file next to an archive holds something other than a JSON object. %1 is the file&apos;s name, between quotation marks.</extracomment>
        <translation>O arquivo “%1” não é um objeto JSON: não pode ser lido nem completado.</translation>
    </message>
    <message>
        <source>plusieurs sources</source>
        <extracomment>Words::sourceNamed() — Where the values of an import line came from when several sources said them: the end of the line under the title. The two named sources, « JSON Leaf » and « ComicInfo.xml », are formats and keep their names.</extracomment>
        <translation>várias fontes</translation>
    </message>
    <message numerus="yes">
        <source>%n fichier(s)</source>
        <extracomment>Words::dropSummary() — « 1 dossier · 100 fichiers · ni JSON ni ComicInfo.xml » — the line under the title while the roles are still guesses: counting universes and series would count the guesses as if they were what was dropped.</extracomment>
        <translation>
            <numerusform>%n arquivo</numerusform>
            <numerusform>%n arquivos</numerusform>
        </translation>
    </message>
    <message>
        <source>aucune information</source>
        <extracomment>Words::apportSummary() — The end of the line under the title of a drop, when no source said anything about it: « 3 séries · 40 fichiers · aucune information ».</extracomment>
        <translation>nenhuma informação</translation>
    </message>
    <message>
        <source>Sens de lecture</source>
        <extracomment>Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Sentido de leitura</translation>
    </message>
    <message>
        <source>Tomes prévus</source>
        <extracomment>Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Volumes previstos</translation>
    </message>
    <message>
        <source>Nom des chapitres</source>
        <extracomment>Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet&apos;s field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …</extracomment>
        <translation>Nome dos capítulos</translation>
    </message>
    <message>
        <source>Chapitres prévus</source>
        <extracomment>Words::fieldLabel() — The label of the announced count on a series that holds chapters and no volume: « Chapitres prévus ». The same field as « Tomes prévus ».</extracomment>
        <translation>Capítulos previstos</translation>
    </message>
    <message>
        <source>Non renseigné</source>
        <extracomment>Words::notFilledIn() — « Non renseigné » — what an empty field shows inside itself, so that a value nobody said is never a blank box that looks like one still loading.
----------
Words::notDeclared() — « Non renseigné » — a value the library&apos;s declaration does not carry.</extracomment>
        <translation>Não preenchido</translation>
    </message>
    <message>
        <source>Tout</source>
        <extracomment>Words::reviewFilter()
----------
Words::tickAll()</extracomment>
        <translation>Tudo</translation>
    </message>
    <message>
        <source>À revoir</source>
        <extracomment>Words::reviewFilter()</extracomment>
        <translation>A revisar</translation>
    </message>
    <message>
        <source>Prêtes</source>
        <extracomment>Words::reviewFilter()</extracomment>
        <translation>Prontas</translation>
    </message>
    <message>
        <source>Identiques</source>
        <extracomment>Words::reviewFilter()</extracomment>
        <translation>Idênticas</translation>
    </message>
    <message>
        <source>%1 · %2 non renvoyés</source>
        <extracomment>Words::identicalGroup() — « Identiques · 12 · 1,2 Gio non renvoyés » — the folded group says how many and what they spare, which is what tells a quick import from one that skipped something.</extracomment>
        <translation>%1 · %2 não reenviados</translation>
    </message>
    <message>
        <source>Afficher</source>
        <extracomment>Words::showIt()</extracomment>
        <translation>Mostrar</translation>
    </message>
    <message>
        <source>Masquer</source>
        <extracomment>Words::hideIt()</extracomment>
        <translation>Ocultar</translation>
    </message>
    <message>
        <source>Chercher une série, un auteur…</source>
        <extracomment>Words::searchTheDrop() — « Chercher une série, un auteur… » — what the search over the frame&apos;s list looks in.</extracomment>
        <translation>Buscar uma série, um autor…</translation>
    </message>
    <message numerus="yes">
        <source>%n identique(s)&#xa0;: %1 non renvoyés</source>
        <extracomment>Words::identicalSpared() — « 3 identiques : 340 Mio non renvoyés » — what the folded group of identical items spares the upload. %n is how many items, %1 their size.</extracomment>
        <translation>
            <numerusform>%n idêntica: %1 não reenviados</numerusform>
            <numerusform>%n idênticas: %1 não reenviados</numerusform>
        </translation>
    </message>
    <message>
        <source>Pour la série cochée</source>
        <extracomment>Words::forTicked() — The ticks of the frame&apos;s list, and what is applied to the series ticked. « cochée » agrees with the count; « Tout » ticks the lines shown, or unticks them all.</extracomment>
        <translation>Para a série marcada</translation>
    </message>
    <message>
        <source>Pour les %1 cochées</source>
        <translation>Para as %1 marcadas</translation>
    </message>
    <message>
        <source>Appliquer à la série</source>
        <extracomment>Words::applyToTicked()</extracomment>
        <translation>Aplicar à série</translation>
    </message>
    <message>
        <source>Appliquer aux %1</source>
        <translation>Aplicar às %1</translation>
    </message>
    <message>
        <source>Ne pas changer</source>
        <extracomment>Words::leaveUnchanged()</extracomment>
        <translation>Não alterar</translation>
    </message>
    <message>
        <source>actions groupées</source>
        <extracomment>Words::groupedActions()</extracomment>
        <translation>ações em grupo</translation>
    </message>
    <message>
        <source>Une valeur choisie ici est écrite dans chacune des séries cochées. Les noms et les numéros se règlent une série à la fois&#xa0;: ils ne se copient pas.</source>
        <extracomment>Words::groupedNote()</extracomment>
        <translation>Um valor escolhido aqui é gravado em cada uma das séries marcadas. Nomes e números se ajustam uma série por vez: não se copiam.</translation>
    </message>
    <message>
        <source>Prochain point à vérifier</source>
        <extracomment>Words::reviewNext() — « Revoir la suivante » — to the next series that still asks something, in the tree&apos;s order.</extracomment>
        <translation>Próximo ponto a verificar</translation>
    </message>
    <message>
        <source>Aucune série cochée</source>
        <extracomment>Words::tickedCount() — « 4 séries cochées » — what a tick box says aloud, the number it leaves ticked.</extracomment>
        <translation>Nenhuma série marcada</translation>
    </message>
    <message numerus="yes">
        <source>%n série(s) cochée(s)</source>
        <extracomment>Words::tickedCount() — « 3 séries cochées » — how many series are ticked in the checking frame. %n is the number.</extracomment>
        <translation>
            <numerusform>%n série marcada</numerusform>
            <numerusform>%n séries marcadas</numerusform>
        </translation>
    </message>
    <message>
        <source>Aucune série changée</source>
        <extracomment>Words::groupedOutcome() — What applying did: how many series changed, how many already held every value given, and how many could no longer be corrected — each said only when there is one.</extracomment>
        <translation>Nenhuma série alterada</translation>
    </message>
    <message numerus="yes">
        <source>%n série(s) changée(s)</source>
        <translation>
            <numerusform>%n série alterada</numerusform>
            <numerusform>%n séries alteradas</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n qui portaient déjà ces valeurs</source>
        <extracomment>Words::groupedOutcome() — A part of the sentence that says what a grouped edit did: « 2 qui portaient déjà ces valeurs ». French agrees the verb, so one is its own sentence. %n is how many series.</extracomment>
        <translation>
            <numerusform>%n que já tinha esses valores</numerusform>
            <numerusform>%n que já tinham esses valores</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n qui portait déjà ces valeurs</source>
        <translation>
            <numerusform>%n que já tinha esses valores</numerusform>
            <numerusform>%n que já tinham esses valores</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n qui ne peuvent plus être corrigées</source>
        <extracomment>Words::groupedOutcome() — A part of the sentence that says what a grouped edit did: « 2 qui ne peuvent plus être corrigées » — series the server refuses to change any more. French agrees the verb, so one is its own sentence. %n is how many series.</extracomment>
        <translation>
            <numerusform>%n que não pode mais ser corrigida</numerusform>
            <numerusform>%n que não podem mais ser corrigidas</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n qui ne peut plus être corrigée</source>
        <translation>
            <numerusform>%n que não pode mais ser corrigida</numerusform>
            <numerusform>%n que não podem mais ser corrigidas</numerusform>
        </translation>
    </message>
    <message>
        <source>Modifier les informations…</source>
        <extracomment>Words::editInformation() — Opens the window that corrects what the library holds of the volume or series aimed at.</extracomment>
        <translation>Editar as informações…</translation>
    </message>
    <message>
        <source>Retirer</source>
        <extracomment>Words::removeIt() — « Retirer » — what takes a refused card out of the queue, from its sheet.
----------
Words::arcsRemove()</extracomment>
        <translation>Remover</translation>
    </message>
    <message>
        <source>Apport</source>
        <extracomment>Words::apport() — The tree&apos;s caption and its two nodes that are no folder: the whole drop, and the series dropped outside any universe.
----------
Words::arrivingSide()</extracomment>
        <translation>Importação</translation>
    </message>
    <message>
        <source>Tout l’apport</source>
        <extracomment>Words::wholeApport()</extracomment>
        <translation>Toda a importação</translation>
    </message>
    <message>
        <source>Sans univers</source>
        <extracomment>Words::withoutUniverse()</extracomment>
        <translation>Sem universo</translation>
    </message>
    <message>
        <source>Séries de l’univers</source>
        <extracomment>Words::seriesOfTheUniverse() — Over the list: « Séries de l’univers », « Tomes de Blue Period ».</extracomment>
        <translation>Séries do universo</translation>
    </message>
    <message>
        <source>Chapitres d’%1</source>
        <extracomment>The heading over the list of one series&apos; chapters, « Chapitres de Blue Period » (« d’ » before a vowel). %1 is the series&apos; name.</extracomment>
        <translation>Capítulos de %1</translation>
    </message>
    <message>
        <source>Chapitres de %1</source>
        <translation>Capítulos de %1</translation>
    </message>
    <message>
        <source>Éléments d’%1</source>
        <extracomment>The heading over the list of one series&apos; volumes and chapters, « Éléments de Blue Period » (« d’ » before a vowel). %1 is the series&apos; name.</extracomment>
        <translation>Itens de %1</translation>
    </message>
    <message>
        <source>Éléments de %1</source>
        <translation>Itens de %1</translation>
    </message>
    <message>
        <source>Tomes d’%1</source>
        <extracomment>The heading over the list of one series&apos; volumes, « Tomes de Blue Period ». %1 is the series&apos; name. French writes « d’ » before a vowel and « de » before the rest, so the source has both; a language that does not elide gives them the same translation. Words::volumesOf()</extracomment>
        <translation>Volumes de %1</translation>
    </message>
    <message>
        <source>Tomes de %1</source>
        <extracomment>The same heading before a name that does not open on a vowel: « Tomes de Blue Period ».</extracomment>
        <translation>Volumes de %1</translation>
    </message>
    <message>
        <source>Les %1 nouveaux fichiers ont un ComicInfo.xml&#xa0;: il sera converti en entry.json, puis retiré.</source>
        <extracomment>Words::comicInfoConverted() — Under the tree, when ComicInfo.xml will be converted: how many of the files that travel carry one, and what becomes of it.</extracomment>
        <translation>Os %1 novos arquivos têm um ComicInfo.xml: ele será convertido em entry.json e depois removido.</translation>
    </message>
    <message>
        <source>Le nouveau fichier a un ComicInfo.xml&#xa0;: il sera converti en entry.json, puis retiré.</source>
        <extracomment>Words::comicInfoConverted() — Under the tree, when ComicInfo.xml will be converted: how many of the files that travel carry one, and what becomes of it.</extracomment>
        <translation>O novo arquivo tem um ComicInfo.xml: ele será convertido em entry.json e depois removido.</translation>
    </message>
    <message>
        <source>Univers, séries, éditions et tomes disent déjà ce qu’ils sont.</source>
        <extracomment>Words::everythingSaid() — Under the tree, when every value of the drop is said already.</extracomment>
        <translation>Universos, séries, edições e volumes já dizem o que são.</translation>
    </message>
    <message numerus="yes">
        <source>%1 existe déjà&#xa0;: %n tome(s) sur %2</source>
        <extracomment>Words::alreadyHeld() — « Blue Period existe déjà : 12 tomes sur 14 » — over the list of a series of which the library already holds some files.</extracomment>
        <translation>
            <numerusform>%1 já existe: %n volume de %2</numerusform>
            <numerusform>%1 já existe: %n volumes de %2</numerusform>
        </translation>
    </message>
    <message>
        <source>rien n’est dit</source>
        <extracomment>Words::sheetSubtitle() — Under a sheet&apos;s title: its level, and where most of its values came from — « Série · lue dans ComicInfo.xml », « Tome · deviné d’après son nom », « Édition · rien n’est dit » when `from` is empty. The participle agrees with the level.</extracomment>
        <translation>nada é dito</translation>
    </message>
    <message>
        <source>devinée d’après son nom</source>
        <extracomment>Words::sheetSubtitle() — Under a sheet&apos;s title: its level, and where most of its values came from — « Série · lue dans ComicInfo.xml », « Tome · deviné d’après son nom », « Édition · rien n’est dit » when `from` is empty. The participle agrees with the level.</extracomment>
        <translation>deduzida pelo nome</translation>
    </message>
    <message>
        <source>deviné d’après son nom</source>
        <translation>deduzido pelo nome</translation>
    </message>
    <message>
        <source>lue dans %1</source>
        <extracomment>Words::sheetSubtitle() — Under a sheet&apos;s title: its level, and where most of its values came from — « Série · lue dans ComicInfo.xml », « Tome · deviné d’après son nom », « Édition · rien n’est dit » when `from` is empty. The participle agrees with the level.</extracomment>
        <translation>lida em %1</translation>
    </message>
    <message>
        <source>lu dans %1</source>
        <translation>lido em %1</translation>
    </message>
    <message>
        <source>Le sens de lecture n’est dit nulle part. Il faut le choisir&#xa0;: une série lue à l’envers ne se remarque pas.</source>
        <extracomment>Words::readingDirectionUnsaid() — The sentence on a sheet whose reading direction nobody said. It blocks, because a series read the wrong way round is not noticed until page forty.</extracomment>
        <translation>O sentido de leitura não é dito em lugar nenhum. É preciso escolhê-lo: uma série lida ao contrário passa despercebida.</translation>
    </message>
    <message>
        <source>Système (%1)</source>
        <extracomment>Words::languageOfTheSystem() — « Système (English) » — the first choice of the language list: follow the system, and say which language that is, written in that language. %1 is its own name, which is never translated.</extracomment>
        <translation>Sistema (%1)</translation>
    </message>
    <message>
        <source>Prend effet au prochain démarrage.</source>
        <extracomment>Words::languageTakesEffectAtNextStart() — Under the language list, once a language has been chosen: the sentences already drawn are not rewritten, so it applies when Leaf is started again.</extracomment>
        <translation>Entra em vigor na próxima inicialização.</translation>
    </message>
    <message>
        <source>Langue imposée par LEAF_LANGUAGE&#xa0;: ce choix n’agit pas tant qu’elle est définie.</source>
        <extracomment>Words::languageImposed() — Under the language list when the environment variable LEAF_LANGUAGE is set, which wins over the list: the list is shown as it stands and says that it does not act.</extracomment>
        <translation>Idioma imposto por LEAF_LANGUAGE: esta escolha não tem efeito enquanto ela estiver definida.</translation>
    </message>
    <message>
        <source>La bibliothèque est fermée.</source>
        <extracomment>Words::libraryClosed() — Said in place of an answer when a request that reads a library is not sent because the library is closed (sealed and not yet opened).</extracomment>
        <translation>A biblioteca está fechada.</translation>
    </message>
    <message>
        <source>La bibliothèque s’ouvre. Un instant.</source>
        <extracomment>Words::libraryOpening() — Said in place of an answer when a request that reads the common library is not sent because the server is still building its index.</extracomment>
        <translation>A biblioteca está abrindo. Um instante.</translation>
    </message>
    <message>
        <source>Ce mot de passe n’est pas le bon.</source>
        <extracomment>Words::wrongPassword() — Under the password field of the personal library when the server refused it.</extracomment>
        <translation>Esta senha não está correta.</translation>
    </message>
    <message>
        <source>Ce n’est pas une clé de secours&#xa0;: elle compte treize groupes de quatre caractères.</source>
        <extracomment>Words::notARecoveryKey() — Under a recovery key field when what was typed cannot be a key at all: nothing is sent to the server.</extracomment>
        <translation>Isto não é uma chave de recuperação: ela tem treze grupos de quatro caracteres.</translation>
    </message>
    <message>
        <source>Cette clé n’ouvre pas cette bibliothèque.</source>
        <extracomment>Words::recoveryKeyRefused() — Under a recovery key field when the server did not accept it for this library.</extracomment>
        <translation>Esta chave não abre esta biblioteca.</translation>
    </message>
    <message>
        <source>Vous avez déjà une bibliothèque perso.</source>
        <extracomment>Words::alreadyHasAPersonalLibrary() — The server refused to make a second personal library for the same profile.</extracomment>
        <translation>Você já tem uma biblioteca pessoal.</translation>
    </message>
    <message numerus="yes">
        <source>Trop d’essais ratés. Réessayez dans %n seconde(s).</source>
        <extracomment>Words::tryAgainIn() — Under a field the server has put a brake on after wrong guesses. %n is the seconds left, counted down.</extracomment>
        <translation>
            <numerusform>Muitas tentativas erradas. Tente de novo em %n segundo.</numerusform>
            <numerusform>Muitas tentativas erradas. Tente de novo em %n segundos.</numerusform>
        </translation>
    </message>
    <message>
        <source>La bibliothèque commune est fermée</source>
        <extracomment>Words::sealedTitle() — The title of the page that stands in place of the common library while it is sealed and closed.</extracomment>
        <translation>A biblioteca comum está fechada</translation>
    </message>
    <message>
        <source>Saisissez la clé de secours pour l’ouvrir. Ensuite, cet appareil l’ouvrira seul.</source>
        <extracomment>Words::sealedForThePrincipal() — Under the title, to the principal, who can open the common library with its recovery key.</extracomment>
        <translation>Digite a chave de recuperação para abri-la. Depois disso, este dispositivo a abrirá sozinho.</translation>
    </message>
    <message>
        <source>Le principal doit l’ouvrir avec la clé de secours. Elle apparaîtra ici dès qu’elle sera ouverte.</source>
        <extracomment>Words::sealedForAReader() — Under the title, to a profile that cannot open the common library: nothing to type, only to wait for the principal.</extracomment>
        <translation>O perfil principal precisa abri-la com a chave de recuperação. Ela aparecerá aqui assim que for aberta.</translation>
    </message>
    <message>
        <source>Clé de secours</source>
        <extracomment>Words::recoveryKeyField() — The label of the field where the recovery key is typed.</extracomment>
        <translation>Chave de recuperação</translation>
    </message>
    <message>
        <source>7KM2-Q9X4-TW6Z-3DNC-…</source>
        <extracomment>Words::recoveryKeyHint() — The example shown in the empty recovery key field: groups of four letters and digits.</extracomment>
        <translation>7KM2-Q9X4-TW6Z-3DNC-…</translation>
    </message>
    <message>
        <source>Ouvrir</source>
        <extracomment>Words::trayOpen() — The menu of the icon in the notification area (Windows): bring the window to the front.
----------
Words::openTheLibrary() — The button that sends the recovery key and opens the common library.</extracomment>
        <translation>Abrir</translation>
    </message>
    <message>
        <source>Ouverture…</source>
        <extracomment>Words::openingTitle() — The title of the page shown while the server builds the index of the common library.</extracomment>
        <translation>Abrindo…</translation>
    </message>
    <message>
        <source>La bibliothèque commune se prépare. Cela peut prendre une quinzaine de secondes pour une grande bibliothèque.</source>
        <extracomment>Words::openingBody() — Under « Ouverture… »: what is happening and how long it may take.</extracomment>
        <translation>A biblioteca comum está sendo preparada. Isso pode levar cerca de quinze segundos em uma biblioteca grande.</translation>
    </message>
    <message>
        <source>Mot de passe accepté. La bibliothèque perso se prépare, ce qui prend quelques secondes, et plus longtemps la toute première fois pour une très grande bibliothèque.</source>
        <extracomment>Words::openingPersonalBody() — Under « Ouverture… » once the personal library&apos;s password was accepted: it is being prepared.</extracomment>
        <translation>Senha aceita. A biblioteca pessoal está sendo preparada, o que leva alguns segundos, e mais tempo na primeira vez em uma biblioteca muito grande.</translation>
    </message>
    <message>
        <source>Ma bibliothèque perso</source>
        <extracomment>Words::personalLabel() — The name of the personal library: the settings card, the lock button&apos;s accessible name.</extracomment>
        <translation>Minha biblioteca pessoal</translation>
    </message>
    <message>
        <source>Ma bibliothèque perso (Ctrl+Maj+L)</source>
        <extracomment>Words::personalTip() — The tooltip of the bar&apos;s padlock: the personal library and the keys that open or leave it.</extracomment>
        <translation>Minha biblioteca pessoal (Ctrl+Shift+L)</translation>
    </message>
    <message>
        <source>Ouvrir votre bibliothèque perso</source>
        <extracomment>Words::personalPasswordTitle() — Title of the window that asks the password of the personal library.</extracomment>
        <translation>Abrir sua biblioteca pessoal</translation>
    </message>
    <message>
        <source>Saisissez votre mot de passe. La bibliothèque se verrouille seule après 30 minutes d’inactivité.</source>
        <extracomment>Words::personalPasswordBody() — What the password window says under its title.</extracomment>
        <translation>Digite sua senha. A biblioteca é bloqueada sozinha após 30 minutos de inatividade.</translation>
    </message>
    <message>
        <source>Mot de passe</source>
        <extracomment>Words::passwordField() — Label of a password field.</extracomment>
        <translation>Senha</translation>
    </message>
    <message>
        <source>Confirmer le mot de passe</source>
        <extracomment>Words::passwordAgainField() — Label of the field where the new password is typed a second time.</extracomment>
        <translation>Confirmar a senha</translation>
    </message>
    <message>
        <source>Les deux mots de passe ne sont pas identiques.</source>
        <extracomment>Words::passwordsDiffer() — Said under the fields when the two passwords typed differ.</extracomment>
        <translation>As duas senhas não são iguais.</translation>
    </message>
    <message>
        <source>Mot de passe oublié&#xa0;?</source>
        <extracomment>Words::forgotPassword() — The link to the recovery window, under the password field.</extracomment>
        <translation>Esqueceu a senha?</translation>
    </message>
    <message>
        <source>Créer votre bibliothèque perso</source>
        <extracomment>Words::createTitle() — Title of the window that creates the personal library.</extracomment>
        <translation>Criar sua biblioteca pessoal</translation>
    </message>
    <message>
        <source>Elle est chiffrée et reste invisible des autres profils. Choisissez un mot de passe et une couleur.</source>
        <extracomment>Words::createBody() — What the creation window says under its title.</extracomment>
        <translation>Ela é criptografada e fica invisível para os outros perfis. Escolha uma senha e uma cor.</translation>
    </message>
    <message>
        <source>Créer</source>
        <extracomment>Words::createAction() — The button that creates the personal library.</extracomment>
        <translation>Criar</translation>
    </message>
    <message>
        <source>Votre clé de secours</source>
        <extracomment>Words::keyTitle() — Title of the window that shows the recovery key, once.</extracomment>
        <translation>Sua chave de recuperação</translation>
    </message>
    <message>
        <source>Notez-la maintenant&#xa0;: elle ne sera plus affichée. Sans elle, un mot de passe oublié ne peut pas être remplacé.</source>
        <extracomment>Words::keyBody() — What the recovery key window says: shown once, and the only way back from a forgotten password.</extracomment>
        <translation>Anote-a agora: ela não será exibida de novo. Sem ela, uma senha esquecida não pode ser substituída.</translation>
    </message>
    <message>
        <source>Je l’ai notée</source>
        <extracomment>Words::keyNoted() — The box that must be ticked before the recovery key window can be closed.</extracomment>
        <translation>Já anotei</translation>
    </message>
    <message>
        <source>Retrouver l’accès</source>
        <extracomment>Words::recoverTitle() — Title of the window that replaces a forgotten password with the recovery key.</extracomment>
        <translation>Recuperar o acesso</translation>
    </message>
    <message>
        <source>Saisissez la clé de secours de votre bibliothèque perso, puis choisissez un nouveau mot de passe.</source>
        <extracomment>Words::recoverBody() — What the recovery window says under its title.</extracomment>
        <translation>Digite a chave de recuperação da sua biblioteca pessoal e escolha uma nova senha.</translation>
    </message>
    <message>
        <source>Nouveau mot de passe</source>
        <extracomment>Words::newPasswordField() — Label of the field for the password that replaces the old one.</extracomment>
        <translation>Nova senha</translation>
    </message>
    <message>
        <source>Mot de passe actuel</source>
        <extracomment>Words::currentPasswordField() — Label of the field for the password in force.</extracomment>
        <translation>Senha atual</translation>
    </message>
    <message>
        <source>Changer le mot de passe</source>
        <extracomment>Words::changePasswordTitle() — Title of the window and the command that change the password of the personal library.</extracomment>
        <translation>Alterar a senha</translation>
    </message>
    <message>
        <source>Changer</source>
        <extracomment>Words::changeAction() — The button that changes the password.</extracomment>
        <translation>Alterar</translation>
    </message>
    <message>
        <source>Supprimer votre bibliothèque perso&#xa0;?</source>
        <extracomment>Words::deleteTitle() — Title of the confirmation before the personal library is erased.</extracomment>
        <translation>Excluir sua biblioteca pessoal?</translation>
    </message>
    <message>
        <source>Tout ce qu’elle contient sera effacé, sans retour possible.</source>
        <extracomment>Words::deleteBody() — What erasing the personal library does.</extracomment>
        <translation>Tudo o que ela contém será apagado, sem volta.</translation>
    </message>
    <message>
        <source>Supprimer ma bibliothèque perso</source>
        <extracomment>Words::deletePersonal() — The settings command that asks to erase the personal library.</extracomment>
        <translation>Excluir minha biblioteca pessoal</translation>
    </message>
    <message>
        <source>Créer ma bibliothèque perso</source>
        <extracomment>Words::createPersonal() — The settings command that creates the personal library.</extracomment>
        <translation>Criar minha biblioteca pessoal</translation>
    </message>
    <message>
        <source>Ouverte</source>
        <extracomment>Words::stateOpen() — The personal library is open.</extracomment>
        <translation>Aberta</translation>
    </message>
    <message>
        <source>Verrouillée</source>
        <extracomment>Words::stateLocked() — The personal library is locked.</extracomment>
        <translation>Bloqueada</translation>
    </message>
    <message>
        <source>Pas encore créée</source>
        <extracomment>Words::stateAbsent() — The personal library does not exist yet.</extracomment>
        <translation>Ainda não criada</translation>
    </message>
    <message>
        <source>Se verrouille seule après 30 minutes d’inactivité.</source>
        <extracomment>Words::lockAfterIdle() — What the settings say about the idle lock of the personal library.</extracomment>
        <translation>Bloqueia sozinha após 30 minutos de inatividade.</translation>
    </message>
    <message>
        <source>Verrouiller maintenant</source>
        <extracomment>Words::lockNow() — The settings command that locks the personal library.</extracomment>
        <translation>Bloquear agora</translation>
    </message>
    <message>
        <source>Changer de profil&#xa0;?</source>
        <extracomment>Words::leaveTitle() — Title of the confirmation asked in the personal library before another profile reads.</extracomment>
        <translation>Trocar de perfil?</translation>
    </message>
    <message>
        <source>Votre bibliothèque perso va être verrouillée avant de changer de profil.</source>
        <extracomment>Words::leaveBody() — What changing profile does to an open personal library.</extracomment>
        <translation>Sua biblioteca pessoal será bloqueada antes de trocar de perfil.</translation>
    </message>
    <message>
        <source>Rester</source>
        <extracomment>Words::leaveStay() — The button that stays in the personal library.</extracomment>
        <translation>Ficar</translation>
    </message>
    <message>
        <source>Changer de profil</source>
        <extracomment>Words::leaveGo() — The button that locks the personal library and asks who reads.</extracomment>
        <translation>Trocar de perfil</translation>
    </message>
    <message>
        <source>Bibliothèque commune</source>
        <extracomment>Words::importIntoCommon() — The pill of the import window when it files into the common library.</extracomment>
        <translation>Biblioteca comum</translation>
    </message>
    <message>
        <source>Bibliothèque perso</source>
        <extracomment>Words::importIntoPersonal() — The pill of the import window when it files into the personal library.</extracomment>
        <translation>Biblioteca pessoal</translation>
    </message>
    <message>
        <source>Votre bibliothèque perso est vide</source>
        <extracomment>Words::emptyPersonalTitle() — Title of the home of a personal library with nothing in it.</extracomment>
        <translation>Sua biblioteca pessoal está vazia</translation>
    </message>
    <message>
        <source>Importez vos premiers tomes pour les retrouver ici.</source>
        <extracomment>Words::emptyPersonalBody() — What the empty personal home says under its title.</extracomment>
        <translation>Importe seus primeiros volumes para encontrá-los aqui.</translation>
    </message>
    <message>
        <source>Importer des fichiers</source>
        <extracomment>Words::emptyPersonalAction() — The button of the empty personal home.</extracomment>
        <translation>Importar arquivos</translation>
    </message>
    <message>
        <source>Bibliothèque perso créée</source>
        <extracomment>Words::personalCreated() — Headline of the bubble that follows the creation of the personal library.</extracomment>
        <translation>Biblioteca pessoal criada</translation>
    </message>
    <message>
        <source>Elle est ouverte et se verrouillera seule après 30 minutes d’inactivité.</source>
        <extracomment>Words::personalCreatedDetail() — Detail of the bubble that follows the creation of the personal library.</extracomment>
        <translation>Ela está aberta e será bloqueada sozinha após 30 minutos de inatividade.</translation>
    </message>
    <message>
        <source>Bibliothèque perso verrouillée</source>
        <extracomment>Words::personalLockedIdle() — Headline of the bubble said when the server locked the personal library for inactivity.</extracomment>
        <translation>Biblioteca pessoal bloqueada</translation>
    </message>
    <message>
        <source>Après 30 minutes d’inactivité.</source>
        <extracomment>Words::personalLockedIdleDetail() — Detail of the idle-lock bubble.</extracomment>
        <translation>Após 30 minutos de inatividade.</translation>
    </message>
    <message>
        <source>Rouvrir</source>
        <extracomment>Words::reopen() — The one thing the idle-lock bubble offers: ask the password again.</extracomment>
        <translation>Reabrir</translation>
    </message>
    <message>
        <source>Ouvrir ou quitter la bibliothèque perso</source>
        <extracomment>Words::personalShortcut() — What the shortcut Ctrl+Maj+L does, in the guide of commands.</extracomment>
        <translation>Abrir ou sair da biblioteca pessoal</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» ne se lit pas comme un nombre entier.</source>
        <extracomment>Words::notANumber() — Under a number field, when what was typed does not read as a number (`whole`: as a whole number). Quoted, so that what was typed is seen as typed.</extracomment>
        <translation>“%1” não é um número inteiro.</translation>
    </message>
    <message>
        <source>Pas commencé</source>
        <extracomment>In the line under a series&apos; name, for a volume nobody has opened yet: « Tome 2 · Pas commencé ».</extracomment>
        <translation>Não iniciado</translation>
    </message>
    <message>
        <source>%1 est accessible à d’autres que vous, il n’a donc pas été lu du tout. Retirez les autres comptes de l’onglet Sécurité des propriétés du fichier.</source>
        <extracomment>Words::readableByOthersWindows() — Windows: « … est accessible à d’autres que vous, il n’a donc pas été lu du tout. » The key file&apos;s access list names other accounts; Leaf refuses it rather than use it, and says where to remove them.</extracomment>
        <translation>%1 pode ser acessado por outras contas além da sua, então não foi lido de forma alguma. Remova as outras contas na guia Segurança das propriedades do arquivo.</translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n chapitre(s), et le %1 rejoindra les manquants.</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 119 chapitres, et le 98 rejoindra les manquants. » The first sentence when the erased chapter leaves a hole in a series of chapters: %n is how many chapters remain, %1 the number of the erased one.</extracomment>
        <translation>
            <numerusform>Restará %n capítulo, e o %1 capítulo passará para os faltantes.</numerusform>
            <numerusform>Restarão %n capítulos, e o %1 capítulo passará para os faltantes.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n chapitre(s).</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 119 chapitres. » The first sentence when the erased chapter leaves no hole: %n is how many chapters remain.</extracomment>
        <translation>
            <numerusform>Restará %n capítulo.</numerusform>
            <numerusform>Restarão %n capítulos.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n album(s), et le %1 rejoindra les manquants.</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 28 albums, et le 23 rejoindra les manquants. » The first sentence when the erased album of a BD leaves a hole: %n is how many albums remain, %1 the number of the erased one.</extracomment>
        <translation>
            <numerusform>Restará %n álbum, e o %1 álbum passará para os faltantes.</numerusform>
            <numerusform>Restarão %n álbuns, e o %1 álbum passará para os faltantes.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n album(s).</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 28 albums. » The first sentence when the erased album of a BD leaves no hole: %n is how many albums remain.</extracomment>
        <translation>
            <numerusform>Restará %n álbum.</numerusform>
            <numerusform>Restarão %n álbuns.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n élément(s), et le %1 rejoindra les manquants.</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 9 éléments, et le 3 rejoindra les manquants. » The first sentence when the erased file, in a series that holds volumes and chapters together, leaves a hole: %n is how many files remain, %1 the number of the erased one.</extracomment>
        <translation>
            <numerusform>Restará %n item, e o %1 item passará para os faltantes.</numerusform>
            <numerusform>Restarão %n itens, e o %1 item passará para os faltantes.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n élément(s).</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 9 éléments. » The first sentence when the erased file, in a series that holds volumes and chapters together, leaves no hole: %n is how many files remain.</extracomment>
        <translation>
            <numerusform>Restará %n item.</numerusform>
            <numerusform>Restarão %n itens.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n tome(s), et le %1 rejoindra les manquants.</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 28 tomes, et le 23 rejoindra les manquants. La numérotation ne bouge pas : le 24 reste le 24. » The sentence changes with the volume, and that is the whole reason it is composed rather than written once: erasing the last or the first leaves no hole. This is its first sentence when the erased volume leaves a hole: %n is how many volumes remain, %1 the number of the erased one.</extracomment>
        <translation>
            <numerusform>Restará %n volume, e o %1 volume passará para os faltantes.</numerusform>
            <numerusform>Restarão %n volumes, e o %1 volume passará para os faltantes.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Il restera %n tome(s).</source>
        <extracomment>Words::whatWouldRemain() — « Il restera 28 tomes. » The first sentence when the erased volume leaves no hole: %n is how many volumes remain.</extracomment>
        <translation>
            <numerusform>Restará %n volume.</numerusform>
            <numerusform>Restarão %n volumes.</numerusform>
        </translation>
    </message>
    <message>
        <source>La position dans le %1 sera oubliée avec eux.</source>
        <comment>chapter</comment>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses the reader&apos;s place in an open chapter: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open one (« 5ᵉ »). « eux » is the files of the first sentence.</extracomment>
        <translation>A posição no %1 capítulo será esquecida junto com eles.</translation>
    </message>
    <message>
        <source>Le chapitre lu sera oublié avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one chapter that was read: « Le chapitre lu sera oublié avec eux. » « eux » is the files of the first sentence.</extracomment>
        <translation>O capítulo lido será esquecido junto com eles.</translation>
    </message>
    <message>
        <source>Le chapitre lu et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one chapter that was read and the reader&apos;s place in an open one: « Le chapitre lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open one.</extracomment>
        <translation>O capítulo lido e a posição no %1 capítulo serão esquecidos junto com eles.</translation>
    </message>
    <message numerus="yes">
        <source>Les %n chapitres lus seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several chapters that were read: « Les 4 chapitres lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.</extracomment>
        <translation>
            <numerusform>O %n capítulo lido será esquecido junto com eles.</numerusform>
            <numerusform>Os %n capítulos lidos serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Les %n chapitres lus et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several chapters that were read and the reader&apos;s place in an open one: « Les 4 chapitres lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of chapters read, %1 the ordinal of the open one.</extracomment>
        <translation>
            <numerusform>O %n capítulo lido e a posição no %1 capítulo serão esquecidos junto com eles.</numerusform>
            <numerusform>Os %n capítulos lidos e a posição no %1 capítulo serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message>
        <source>La position dans le %1 sera oubliée avec eux.</source>
        <comment>album</comment>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses the reader&apos;s place in an open album of a BD: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open one (« 5ᵉ »). « eux » is the files of the first sentence.</extracomment>
        <translation>A posição no %1 álbum será esquecida junto com eles.</translation>
    </message>
    <message>
        <source>L’album lu sera oublié avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one album that was read: « L’album lu sera oublié avec eux. » « eux » is the files of the first sentence.</extracomment>
        <translation>O álbum lido será esquecido junto com eles.</translation>
    </message>
    <message>
        <source>L’album lu et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one album that was read and the reader&apos;s place in an open one: « L’album lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open one.</extracomment>
        <translation>O álbum lido e a posição no %1 álbum serão esquecidos junto com eles.</translation>
    </message>
    <message numerus="yes">
        <source>Les %n albums lus seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several albums that were read: « Les 4 albums lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.</extracomment>
        <translation>
            <numerusform>O %n álbum lido será esquecido junto com eles.</numerusform>
            <numerusform>Os %n álbuns lidos serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Les %n albums lus et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several albums that were read and the reader&apos;s place in an open one: « Les 4 albums lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of albums read, %1 the ordinal of the open one.</extracomment>
        <translation>
            <numerusform>O %n álbum lido e a posição no %1 álbum serão esquecidos junto com eles.</numerusform>
            <numerusform>Os %n álbuns lidos e a posição no %1 álbum serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message>
        <source>La position dans le %1 sera oubliée avec eux.</source>
        <comment>item</comment>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses the reader&apos;s place in an open file of a series that holds volumes and chapters together: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open one (« 5ᵉ »). « eux » is the files of the first sentence.</extracomment>
        <translation>A posição no %1 item será esquecida junto com eles.</translation>
    </message>
    <message>
        <source>L’élément lu sera oublié avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one file that was read, in a series that holds volumes and chapters together: « L’élément lu sera oublié avec eux. » « eux » is the files of the first sentence.</extracomment>
        <translation>O item lido será esquecido junto com eles.</translation>
    </message>
    <message>
        <source>L’élément lu et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one file that was read and the reader&apos;s place in an open one, in a series that holds volumes and chapters together: « L’élément lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open one.</extracomment>
        <translation>O item lido e a posição no %1 item serão esquecidos junto com eles.</translation>
    </message>
    <message numerus="yes">
        <source>Les %n éléments lus seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several files that were read, in a series that holds volumes and chapters together: « Les 4 éléments lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.</extracomment>
        <translation>
            <numerusform>O %n item lido será esquecido junto com eles.</numerusform>
            <numerusform>Os %n itens lidos serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Les %n éléments lus et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several files that were read and the reader&apos;s place in an open one, in a series that holds volumes and chapters together: « Les 4 éléments lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of files read, %1 the ordinal of the open one.</extracomment>
        <translation>
            <numerusform>O %n item lido e a posição no %1 item serão esquecidos junto com eles.</numerusform>
            <numerusform>Os %n itens lidos e a posição no %1 item serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Les %n tomes lus seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several volumes that were read: « Les 4 tomes lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.</extracomment>
        <translation>
            <numerusform>O %n volume lido será esquecido junto com eles.</numerusform>
            <numerusform>Os %n volumes lidos serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Les %n tomes lus et la position dans le %1 seront oubliés avec eux.</source>
        <extracomment>Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several volumes that were read and the reader&apos;s place in an open one: « Les 4 tomes lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of volumes read, %1 the ordinal of the open volume.</extracomment>
        <translation>
            <numerusform>O %n volume lido e a posição no %1 volume serão esquecidos junto com eles.</numerusform>
            <numerusform>Os %n volumes lidos e a posição no %1 volume serão esquecidos junto com eles.</numerusform>
        </translation>
    </message>
    <message>
        <source>Elle s’installe depuis Réglages › À propos.</source>
        <extracomment>Words::updateFoundDetail() — Under « Leaf 1.1.0 est sortie » on Windows: where the installer is.</extracomment>
        <translation>Ela é instalada em Configurações › Sobre.</translation>
    </message>
    <message>
        <source>Le serveur doit être mis à jour</source>
        <extracomment>Words::serverBehind() — Headline of the bubble said when the server is an older release than this application.</extracomment>
        <translation>O servidor precisa ser atualizado</translation>
    </message>
    <message>
        <source>Il est en %1 et cette application en %2&#xa0;: ce qu’un autre appareil change n’arrivera pas toujours ici.</source>
        <extracomment>Words::serverBehindDetail() — Under the headline: %1 is the server&apos;s release, %2 this application&apos;s, « 1.1.0 ».</extracomment>
        <translation>Ele está na %1 e este aplicativo na %2: o que outro dispositivo alterar nem sempre chegará aqui.</translation>
    </message>
    <message>
        <source>À mettre à jour&#xa0;: cette application est en %1</source>
        <extracomment>Words::serverBehindLine() — In Settings › About, on the server&apos;s card: it is older than this application (%1, « 1.1.0 »).</extracomment>
        <translation>A atualizar: este aplicativo está na %1</translation>
    </message>
    <message>
        <source>Chercher les nouvelles versions</source>
        <extracomment>Words::checkUpdatesLabel() — The switch in Settings › About that lets the application look for a later release.</extracomment>
        <translation>Procurar novas versões</translation>
    </message>
    <message>
        <source>Une fois par lancement, Leaf demande à GitHub quelle est la dernière version. Rien sur vous ni sur votre bibliothèque n’est envoyé.</source>
        <extracomment>Words::checkUpdatesDetail() — Under that switch: what is asked of GitHub, and what is not sent.</extracomment>
        <translation>Uma vez por inicialização, o Leaf pergunta ao GitHub qual é a versão mais recente. Nada sobre você ou sua biblioteca é enviado.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» ne se lit pas comme un nombre.</source>
        <translation>“%1” não é um número.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» n’est pas une des valeurs proposées.</source>
        <extracomment>Words::notAChoice() — Under a field with a choice (the reading direction, the status), when what was given is none of its values.</extracomment>
        <translation>“%1” não é um dos valores propostos.</translation>
    </message>
    <message>
        <source>Rien ne manque</source>
        <extracomment>Words::lackingValues() — Its first half alone — « Rien ne manque », « 2 valeurs manquent encore » — for the footer that has something else to say after it.</extracomment>
        <translation>Nada falta</translation>
    </message>
    <message>
        <source>1 valeur manque encore</source>
        <extracomment>Words::lackingValues() — Its first half alone — « Rien ne manque », « 2 valeurs manquent encore » — for the footer that has something else to say after it.</extracomment>
        <translation>1 valor ainda falta</translation>
    </message>
    <message>
        <source>%1 valeurs manquent encore</source>
        <translation>%1 valores ainda faltam</translation>
    </message>
    <message>
        <source>aucune archive réécrite</source>
        <extracomment>Words::reviewFooter() — The footer: what still stops the step, and how many archives the server will rewrite.</extracomment>
        <translation>nenhum arquivo reescrito</translation>
    </message>
    <message>
        <source>1 archive sera réécrite</source>
        <extracomment>Words::reviewFooter() — The footer: what still stops the step, and how many archives the server will rewrite.</extracomment>
        <translation>1 arquivo será reescrito</translation>
    </message>
    <message>
        <source>%1 archives seront réécrites</source>
        <translation>%1 arquivos serão reescritos</translation>
    </message>
    <message numerus="yes">
        <source>Importer %n tome(s)</source>
        <extracomment>Words::importVolumes() — « Importer 2 tomes » — the button, counting what will travel. « Importer » alone when no volume travels and something still will be written: a declaration that changed.</extracomment>
        <translation>
            <numerusform>Importar %n volume</numerusform>
            <numerusform>Importar %n volumes</numerusform>
        </translation>
    </message>
    <message>
        <source>Rien à importer</source>
        <extracomment>Words::nothingToImport() — « Rien à importer » — the same button when everything dropped is already there.</extracomment>
        <translation>Nada a importar</translation>
    </message>
    <message>
        <source>Choisir</source>
        <extracomment>Words::importStep() — « Choisir », « Vérifier », « Appliquer » — the three numbered steps over the window, from 1.</extracomment>
        <translation>Escolher</translation>
    </message>
    <message>
        <source>Vérifier</source>
        <extracomment>Words::importStep() — « Choisir », « Vérifier », « Appliquer » — the three numbered steps over the window, from 1.</extracomment>
        <translation>Verificar</translation>
    </message>
    <message>
        <source>Envoyer</source>
        <extracomment>Words::importStep() — « Choisir », « Vérifier », « Appliquer » — the three numbered steps over the window, from 1.</extracomment>
        <translation>Enviar</translation>
    </message>
    <message>
        <source>Déplacer le tome</source>
        <extracomment>Words::moveVolume() — The grip of a volume in the list, for a reader who cannot see it: dragging changes its number.</extracomment>
        <translation>Mover o volume</translation>
    </message>
    <message>
        <source>zéro</source>
        <extracomment>A small number written out in words inside a sentence: « zéro ». Said before « univers » or « séries » in the sentence that names a shelf or a series from its shape. A small number written out in words inside a sentence: « zéro ».</extracomment>
        <translation>0</translation>
    </message>
    <message>
        <source>une</source>
        <extracomment>The number one, written out, before a masculine noun: « un univers ». French writes it « un » before « univers » and « une » before « série ».</extracomment>
        <translation>uma</translation>
    </message>
    <message>
        <source>un</source>
        <translation>um</translation>
    </message>
    <message>
        <source>deux</source>
        <extracomment>A small number written out in words inside a sentence: « deux ».</extracomment>
        <translation>2</translation>
    </message>
    <message>
        <source>trois</source>
        <extracomment>A small number written out in words inside a sentence: « trois ».</extracomment>
        <translation>3</translation>
    </message>
    <message>
        <source>quatre</source>
        <extracomment>A small number written out in words inside a sentence: « quatre ».</extracomment>
        <translation>4</translation>
    </message>
    <message>
        <source>cinq</source>
        <extracomment>A small number written out in words inside a sentence: « cinq ».</extracomment>
        <translation>5</translation>
    </message>
    <message>
        <source>six</source>
        <extracomment>A small number written out in words inside a sentence: « six ».</extracomment>
        <translation>6</translation>
    </message>
    <message>
        <source>sept</source>
        <extracomment>A small number written out in words inside a sentence: « sept ».</extracomment>
        <translation>7</translation>
    </message>
    <message>
        <source>huit</source>
        <extracomment>A small number written out in words inside a sentence: « huit ».</extracomment>
        <translation>8</translation>
    </message>
    <message>
        <source>neuf</source>
        <extracomment>A small number written out in words inside a sentence: « neuf ».</extracomment>
        <translation>9</translation>
    </message>
    <message>
        <source>dix</source>
        <extracomment>A small number written out in words inside a sentence: « dix ».</extracomment>
        <translation>10</translation>
    </message>
    <message>
        <source>%1 et %2</source>
        <extracomment>A list of two names in a sentence: « Elfes et Mages ». %1 and %2 are the names.
----------
A list of four names or more in a sentence: « Elfes, Mages, Nains et Orques ». %1 is the names but the last, already separated by commas; %2 is the last.</extracomment>
        <translation>%1 e %2</translation>
    </message>
    <message>
        <source>%1, %2 et %3</source>
        <extracomment>A list of three names in a sentence: « Elfes, Mages et Nains ». %1, %2 and %3 are the names.</extracomment>
        <translation>%1, %2 e %3</translation>
    </message>
    <message numerus="yes">
        <source>%1 et %n autre(s)</source>
        <extracomment>A list cut after its first names, in a sentence: « Elfes, Mages, Nains et 2 autres ». %1 is the names shown, already separated by commas; %n is how many were left out.
----------
Words::foldersHeld() — A list of folders cut after the first three: « A (2 tomes), B (3 tomes), C (1 tome) et 2 autres ». %1 is the folders shown, already separated by commas; %n is how many were left out.</extracomment>
        <translation>
            <numerusform>%1 e mais %n outro</numerusform>
            <numerusform>%1 e mais %n outros</numerusform>
        </translation>
    </message>
    <message>
        <source>Non lu</source>
        <comment>folder role</comment>
        <extracomment>Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role&apos;s chip, so it begins with its capital.
----------
Words::withArticle() — What a folder with no role is called: it will not be read.</extracomment>
        <translation>Não lido</translation>
    </message>
    <message>
        <source>probable</source>
        <extracomment>Words::confidence() — « probable », « à confirmer » — and nothing for a certain role, which asks nothing: a folder holding archives is a series whatever it is called, and saying « certain » beside every one would teach somebody to stop reading the word.</extracomment>
        <translation>provável</translation>
    </message>
    <message>
        <source>à confirmer</source>
        <extracomment>Words::confidence() — « probable », « à confirmer » — and nothing for a certain role, which asks nothing: a folder holding archives is a series whatever it is called, and saying « certain » beside every one would teach somebody to stop reading the word.</extracomment>
        <translation>a confirmar</translation>
    </message>
    <message>
        <source>Une série, une seule édition</source>
        <extracomment>Words::readingName() — « Une série, deux éditions », « Un univers, deux séries » — a reading by the role it gives its folder and what that folder then holds. Spelled out to ten, as French writes a small count in a sentence.</extracomment>
        <translation>Uma série, uma única edição</translation>
    </message>
    <message>
        <source>Une série, %1 éditions</source>
        <translation>Uma série, %1 edições</translation>
    </message>
    <message>
        <source>Un univers, une seule série</source>
        <extracomment>Words::readingName() — « Une série, deux éditions », « Un univers, deux séries » — a reading by the role it gives its folder and what that folder then holds. Spelled out to ten, as French writes a small count in a sentence.</extracomment>
        <translation>Um universo, uma única série</translation>
    </message>
    <message>
        <source>Un univers, %1 séries</source>
        <translation>Um universo, %1 séries</translation>
    </message>
    <message>
        <source>%1 univers</source>
        <extracomment>Words::readingName() — What a shelf holds, spelled out: « deux univers ». %1 is the number written in words. « univers » does not change in the plural.</extracomment>
        <translation>%1 universos</translation>
    </message>
    <message numerus="yes">
        <source>%1 série(s)</source>
        <extracomment>Words::readingName() — What a shelf holds, spelled out: « une série », « trois séries ». %1 is the number written in words; the number of series decides the plural.</extracomment>
        <translation>
            <numerusform>%1 série</numerusform>
            <numerusform>%1 séries</numerusform>
        </translation>
    </message>
    <message>
        <source>Une étagère, %1 et %2</source>
        <extracomment>Words::readingName() — A shelf that holds universes and series: « Une étagère, deux univers et trois séries ». %1 is the universes, %2 the series.</extracomment>
        <translation>Uma estante, %1 e %2</translation>
    </message>
    <message>
        <source>Une étagère, %1</source>
        <extracomment>Words::readingName() — A shelf that holds only one of them: « Une étagère, trois séries ». %1 is what it holds.</extracomment>
        <translation>Uma estante, %1</translation>
    </message>
    <message>
        <source>Une étagère</source>
        <extracomment>Words::readingName() — A shelf that holds nothing worth counting: « Une étagère ».
----------
Words::withArticle() — A shelf with its indefinite article, at the start of a sentence or a chip: « Une étagère ».</extracomment>
        <translation>Uma estante</translation>
    </message>
    <message>
        <source>%1 est un mot d’édition connu.</source>
        <extracomment>Words::clueEditionWords() — The clues, one sentence each, as « Pourquoi » lists them. « Perfect et Original sont des mots d’édition connus. »</extracomment>
        <translation>%1 é uma palavra de edição conhecida.</translation>
    </message>
    <message>
        <source>%1 sont des mots d’édition connus.</source>
        <extracomment>Words::clueEditionWords() — The clues, one sentence each, as « Pourquoi » lists them. « Perfect et Original sont des mots d’édition connus. »</extracomment>
        <translation>%1 são palavras de edição conhecidas.</translation>
    </message>
    <message>
        <source>Les %1 numérotent leurs tomes de %2 à %3&#xa0;: probablement la même œuvre en %1 présentations.</source>
        <extracomment>Words::clueSameNumbers() — « Les deux numérotent leurs tomes de 1 à 42 : probablement la même œuvre en deux présentations. » — the count of folders written out, so three editions are not « les deux ».</extracomment>
        <translation>Estas %1 pastas numeram seus volumes de %2 a %3: provavelmente a mesma obra em %1 apresentações.</translation>
    </message>
    <message>
        <source>Des numérotations différentes, %1 tomes&#xa0;: plutôt des séries distinctes.</source>
        <extracomment>Words::clueOtherNumbers() — « Des numérotations différentes, 6 et 2 tomes : plutôt des séries distinctes. » — 1 to 6 beside 7 to 8, which share no number.</extracomment>
        <translation>Numerações diferentes, %1 volumes: mais provavelmente séries distintas.</translation>
    </message>
    <message>
        <source>Deux séries distinctes auraient plutôt deux noms propres, comme Elfes et Mages.</source>
        <extracomment>Words::clueProperNames() — What two series would have and two editions do not: the ✕ under an edition reading.</extracomment>
        <translation>Duas séries distintas teriam antes dois nomes próprios, como Elfes e Mages.</translation>
    </message>
    <message>
        <source>%1 sont des noms propres, sans mot d’édition&#xa0;: plutôt des séries distinctes.</source>
        <extracomment>Words::clueDistinctNames() — The same fact seen from the other side: proper names and no edition word, the ✓ of a reading that makes them series. Three names at most, then how many others.</extracomment>
        <translation>%1 são nomes próprios, sem palavra de edição: mais provavelmente séries distintas.</translation>
    </message>
    <message>
        <source>Des fichiers directement dedans, numérotés de %1 à %2&#xa0;: des tomes d’une même œuvre.</source>
        <extracomment>Words::clueArchivesHere() — Archives sitting in the folder: the scan&apos;s own rule for a series. Without numbers when no file name gives one.</extracomment>
        <translation>Arquivos direto nela, numerados de %1 a %2: volumes de uma mesma obra.</translation>
    </message>
    <message>
        <source>Des fichiers directement dedans&#xa0;: des tomes d’une même œuvre.</source>
        <extracomment>Words::clueArchivesHere() — Archives sitting in the folder: the scan&apos;s own rule for a series. Without numbers when no file name gives one.</extracomment>
        <translation>Arquivos direto nela: volumes de uma mesma obra.</translation>
    </message>
    <message>
        <source>Aucun sous-dossier&#xa0;: une seule édition suffit.</source>
        <extracomment>Words::clueNoSubfolder()</extracomment>
        <translation>Nenhuma subpasta: uma única edição basta.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» ne ressemble pas au titre d’une œuvre.</source>
        <extracomment>Words::clueGenericName() — « « Mangas » ne ressemble pas au titre d’une œuvre. » — a reason for a shelf.</extracomment>
        <translation>“%1” não parece o título de uma obra.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» ne ressemble pas au titre d’une œuvre&#xa0;: il faut en donner un.</source>
        <extracomment>Words::clueNameToGive() — The same fact on a series, where it is a fault to mend: « … : il faut en donner un. »</extracomment>
        <translation>“%1” não parece o título de uma obra: é preciso dar um.</translation>
    </message>
    <message>
        <source>Des fichiers trop profonds&#xa0;: sous un univers, une série et une édition, il n’y a plus de dossier.</source>
        <extracomment>Words::clueTooDeep() — Archives further down than universe, series and edition go: no role holds them.</extracomment>
        <translation>Arquivos fundos demais: abaixo de um universo, uma série e uma edição, não há mais pasta.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est un univers, et un univers ne se range que sur une étagère.</source>
        <extracomment>Words::clueHoldsUniverse()</extracomment>
        <translation>“%1” é um universo, e um universo só se guarda em uma estante.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est une étagère, et un univers ne range que des séries.</source>
        <extracomment>Words::clueHoldsAShelf() — A folder made a shelf by a click, under a folder of series: a universe holds series only.</extracomment>
        <translation>“%1” é uma estante, e um universo só guarda séries.</translation>
    </message>
    <message numerus="yes">
        <source>%n série(s)&#xa0;: plus qu’un univers n’en range d’habitude.</source>
        <extracomment>Words::clueManySeries()</extracomment>
        <translation>
            <numerusform>%n série: mais do que um universo costuma guardar.</numerusform>
            <numerusform>%n séries: mais do que um universo costuma guardar.</numerusform>
        </translation>
    </message>
    <message>
        <source>Pas d’univers dans un univers&#xa0;: dans un univers, un dossier est une série.</source>
        <extracomment>Words::clueNoUniverseInUniverse()</extracomment>
        <translation>Sem universo dentro de universo: em um universo, uma pasta é uma série.</translation>
    </message>
    <message>
        <source>C’est le dossier déposé lui-même&#xa0;: un dossier qui range toutes ses séries ressemble aussi à un univers.</source>
        <extracomment>Words::clueDropped() — The reservation on a universe that would be the dropped folder itself.</extracomment>
        <translation>É a própria pasta solta: uma pasta que guarda todas as suas séries também parece um universo.</translation>
    </message>
    <message>
        <source>Tout ce qu’il contient se déclare déjà&#xa0;: un rangement, pas un univers.</source>
        <extracomment>Words::clueAllDeclared() — A folder whose every subfolder declares a series or a universe: the scan walks it through.</extracomment>
        <translation>Tudo o que ela contém já se declara: uma organização, não um universo.</translation>
    </message>
    <message>
        <source>Ce qu’il contient se déclare édition&#xa0;: une édition se range dans une série.</source>
        <extracomment>Words::clueEditionsDeclared() — A folder whose every subfolder declares an edition: it is their series.</extracomment>
        <translation>O que ela contém se declara edição: uma edição se guarda em uma série.</translation>
    </message>
    <message>
        <source>Un rangement&#xa0;: la bibliothèque le traverse sans le nommer.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Uma organização: a biblioteca a atravessa sem nomeá-la.</translation>
    </message>
    <message>
        <source>Un monde que partagent plusieurs séries.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Um mundo compartilhado por várias séries.</translation>
    </message>
    <message>
        <source>Une œuvre, avec une seule édition si rien d’autre n’est dit.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Uma obra, com uma única edição se nada mais for dito.</translation>
    </message>
    <message>
        <source>Une présentation de la série qui la range.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Uma apresentação da série que a guarda.</translation>
    </message>
    <message>
        <source>Rangé dans une série, à un numéro.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Guardado em uma série, com um número.</translation>
    </message>
    <message>
        <source>Œuvre, édition et tome à la fois.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Obra, edição e volume ao mesmo tempo.</translation>
    </message>
    <message>
        <source>Aucun rôle&#xa0;: il ne sera pas lu.</source>
        <extracomment>Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.</extracomment>
        <translation>Sem papel: não será lida.</translation>
    </message>
    <message>
        <source>Dit par %1&#xa0;: à changer dans le fichier.</source>
        <extracomment>Words::saidBy() — « Dit par work.json : à changer dans le fichier. » — every other role of a folder that declares itself. The import cannot take a sidecar out of the library, and a second one beside the first would be read after it.</extracomment>
        <translation>Dito por %1: alterar no arquivo.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: ce dossier n’a pas de sous-dossier.</source>
        <extracomment>Words::impossibleNoSubfolder() — Why a role is greyed where it is, one sentence each, « Impossible : … ».</extracomment>
        <translation>Impossível: esta pasta não tem subpasta.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: ce dossier contient des fichiers.</source>
        <extracomment>Words::impossibleHoldsFiles()</extracomment>
        <translation>Impossível: esta pasta contém arquivos.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: une édition se range dans une série.</source>
        <extracomment>Words::impossibleEditionAlone() — An edition anywhere but under a series: making it the edition of a series beside it means moving the folder, which this step does not do.</extracomment>
        <translation>Impossível: uma edição se guarda em uma série.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: pas d’univers dans un univers.</source>
        <extracomment>Words::impossibleUniverseInUniverse()</extracomment>
        <translation>Impossível: sem universo dentro de universo.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: dans un univers, un dossier est une série.</source>
        <extracomment>Words::impossibleFolderInUniverse()</extracomment>
        <translation>Impossível: em um universo, uma pasta é uma série.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: une série ne range pas d’étagère.</source>
        <extracomment>Words::impossibleShelfInSeries()</extracomment>
        <translation>Impossível: uma série não guarda estante.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: une série ne range pas d’univers.</source>
        <extracomment>Words::impossibleUniverseInSeries()</extracomment>
        <translation>Impossível: uma série não guarda universo.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: une série ne contient pas d’autre série.</source>
        <extracomment>Words::impossibleSeriesInSeries()</extracomment>
        <translation>Impossível: uma série não contém outra série.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: une édition ne contient que ses fichiers.</source>
        <extracomment>Words::impossibleInsideAnEdition() — « Impossible : une édition ne contient que ses fichiers. » — anything declared inside an edition, which the server refuses at the announcement.</extracomment>
        <translation>Impossível: uma edição contém apenas seus arquivos.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: ses fichiers sont plus bas qu’une série et ses éditions.</source>
        <extracomment>Words::impossibleFilesTooDeep() — A series whose nearest archives are further down than its editions: it would hold nothing the scan reads.</extracomment>
        <translation>Impossível: os arquivos dela estão abaixo de uma série e de suas edições.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: rien n’est lu à cette profondeur.</source>
        <extracomment>Words::impossibleBeyondTheModel() — Under an edition, under a folder of a series that holds no archive, or under a universe with no archive within a series and its editions: the scan stops there, and no role reaches what sits below.</extracomment>
        <translation>Impossível: nada é lido nessa profundidade.</translation>
    </message>
    <message>
        <source>Hors du modèle&#xa0;: rien n’est lu à cette profondeur.</source>
        <extracomment>Words::roleBeyondTheModel() — The same fact as the line of the one role left there, Étagère, which is possible and so says no « Impossible ».</extracomment>
        <translation>Fora do modelo: nada é lido nessa profundidade.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: ses fichiers sont plus bas qu’un univers, une série et une édition.</source>
        <extracomment>Words::impossibleFilesTooDeepForAUniverse() — A universe whose nearest archive is deeper than its editions&apos; — `layout::MODEL_DEPTH`.</extracomment>
        <translation>Impossível: os arquivos dela estão abaixo de um universo, uma série e uma edição.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: ce n’est pas un dossier.</source>
        <extracomment>Words::impossibleNotAFolder()</extracomment>
        <translation>Impossível: não é uma pasta.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: un livre seul est une archive.</source>
        <extracomment>Words::impossibleBookIsAnArchive()</extracomment>
        <translation>Impossível: um livro único é um arquivo compactado.</translation>
    </message>
    <message>
        <source>Impossible ici&#xa0;: ranger ce fichier dans une série, c’est le déplacer dans son dossier.</source>
        <extracomment>Words::impossibleFilingMoves() — « Tome d’une série » on an archive at a universe&apos;s root: filing it is moving it.</extracomment>
        <translation>Impossível aqui: guardar este arquivo em uma série é movê-lo para a pasta dela.</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: «&#xa0;%1&#xa0;», plus bas, est dit par %2.</source>
        <extracomment>Words::impossibleDeclaredBelow() — A role above a declared folder that the model cannot hold it under — the server would refuse the whole import for it.</extracomment>
        <translation>Impossível: “%1”, mais abaixo, é dito por %2.</translation>
    </message>
    <message>
        <source>Un univers</source>
        <extracomment>Words::withArticle() — A universe with its indefinite article: « Un univers ».</extracomment>
        <translation>Um universo</translation>
    </message>
    <message>
        <source>Une série</source>
        <extracomment>Words::withArticle() — A series with its indefinite article: « Une série ».</extracomment>
        <translation>Uma série</translation>
    </message>
    <message>
        <source>Une édition</source>
        <extracomment>Words::withArticle() — An edition with its indefinite article: « Une édition ».</extracomment>
        <translation>Uma edição</translation>
    </message>
    <message>
        <source>Un tome</source>
        <extracomment>Words::withArticle() — A volume with its indefinite article: « Un tome ».</extracomment>
        <translation>Um volume</translation>
    </message>
    <message>
        <source>Un livre</source>
        <extracomment>Words::withArticle() — A standalone book with its indefinite article: « Un livre ».</extracomment>
        <translation>Um livro</translation>
    </message>
    <message>
        <source>%1&#xa0;· rôle proposé</source>
        <extracomment>Words::proposedApport() — The heading of the drop in the checking frame: « Apport · rôle proposé ». %1 is « Apport », the word for what was dropped.</extracomment>
        <translation>%1&#xa0;· papel proposto</translation>
    </message>
    <message>
        <source>Le rôle d’un dossier se change d’un clic sur son étiquette. Les dossiers qu’il contient se relisent aussitôt.</source>
        <extracomment>Words::roleHint() — Under the tree, in that case: how a role is changed, and what changing it does below.</extracomment>
        <translation>O papel de uma pasta muda com um clique na etiqueta dela. As pastas que ela contém são relidas na hora.</translation>
    </message>
    <message>
        <source>Rien n’est dit&#xa0;: tout est lu d’après la forme des dossiers</source>
        <extracomment>Words::nothingSaid() — Beside the filters, when no file of the drop says anything and the roles come from the shape of its folders alone.</extracomment>
        <translation>Nada é dito: tudo é lido a partir da forma das pastas</translation>
    </message>
    <message>
        <source>Seul un livre seul peut se poser à la racine d’un univers</source>
        <extracomment>Words::onlyABookAtTheRoot() — Beside the filters, when an archive sits at a universe&apos;s root: the one kind the scan reads there.</extracomment>
        <translation>Só um livro único pode ficar na raiz de um universo</translation>
    </message>
    <message numerus="yes">
        <source>%n dossier(s)</source>
        <extracomment>Words::dropSummary() — « 1 dossier · 100 fichiers · ni JSON ni ComicInfo.xml » — the line under the title while the roles are still guesses: counting universes and series would count the guesses as if they were what was dropped.</extracomment>
        <translation>
            <numerusform>%n pasta</numerusform>
            <numerusform>%n pastas</numerusform>
        </translation>
    </message>
    <message>
        <source>ni JSON ni ComicInfo.xml</source>
        <extracomment>Words::dropSummary() — The end of the line under the title of the drop, when none of its folders says anything about itself: neither a JSON file of Leaf nor a ComicInfo.xml. Both are formats and keep their names.</extracomment>
        <translation>nem JSON nem ComicInfo.xml</translation>
    </message>
    <message numerus="yes">
        <source>%n archive(s) à leur racine</source>
        <extracomment>Words::rootSummary() — « 1 univers · 5 séries · 2 archives à leur racine » — the archives at the root of the universes dropped are what that drop is about, and are counted apart from the series. This is the count when several universes were dropped. %n is how many archives.</extracomment>
        <translation>
            <numerusform>%n arquivo compactado na raiz deles</numerusform>
            <numerusform>%n arquivos compactados na raiz deles</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n archive(s) à sa racine</source>
        <extracomment>Words::rootSummary() — The same count when a single universe was dropped: « 1 univers · 5 séries · 2 archives à sa racine ». %n is how many archives.</extracomment>
        <translation>
            <numerusform>%n arquivo compactado na raiz dele</numerusform>
            <numerusform>%n arquivos compactados na raiz dele</numerusform>
        </translation>
    </message>
    <message>
        <source>nom à donner</source>
        <extracomment>Words::readingChip() — « Un univers · probable », « Une série · à confirmer », « Une série · nom à donner » — a card&apos;s line, by the reading it was given. A name still to give is said before the confidence: the reading confirmed, the name is still missing. …</extracomment>
        <translation>nome a dar</translation>
    </message>
    <message numerus="yes">
        <source>%1 (%n tome(s))</source>
        <extracomment>Words::foldersHeld() — One folder of the drop and what it holds: « Blue Period (14 tomes) ». %1 is the folder&apos;s name, %n the volumes in it.</extracomment>
        <translation>
            <numerusform>%1 (%n volume)</numerusform>
            <numerusform>%1 (%n volumes)</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n dossier(s)&#xa0;: %1</source>
        <extracomment>Words::foldersHeld() — What a dropped folder holds: « 4 dossiers : A (2 tomes), B (3 tomes), C (1 tome) et 2 autres ». %n is how many folders, %1 the first of them with their volumes.</extracomment>
        <translation>
            <numerusform>%n pasta&#xa0;: %1</numerusform>
            <numerusform>%n pastas&#xa0;: %1</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n fichier(s) directement dedans</source>
        <extracomment>Words::foldersHeld() — The files a dropped folder holds directly, beside its subfolders: « 9 fichiers directement dedans ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n arquivo direto nela</numerusform>
            <numerusform>%n arquivos direto nela</numerusform>
        </translation>
    </message>
    <message>
        <source>Plus probable</source>
        <extracomment>Words::mostLikely() — The badge of a reading: the first of two, or one whose series has a name to give.</extracomment>
        <translation>Mais provável</translation>
    </message>
    <message>
        <source>Nom à donner</source>
        <extracomment>Words::nameToGive()</extracomment>
        <translation>Nome a dar</translation>
    </message>
    <message>
        <source>Pourquoi la première</source>
        <extracomment>Words::whyTheFirst() — Over the clues: « Pourquoi la première » when there are two readings, « Pourquoi » else.</extracomment>
        <translation>Por que a primeira</translation>
    </message>
    <message>
        <source>Pourquoi</source>
        <extracomment>Words::why()</extracomment>
        <translation>Por quê</translation>
    </message>
    <message>
        <source>Une fois confirmée, la lecture est écrite dans ces fichiers&#xa0;: la forme du disque n’aura plus à être devinée.</source>
        <extracomment>Words::writesNote() — Under « Ce qui sera écrit »: why those files, and why it matters that they are written.</extracomment>
        <translation>Depois de confirmada, a leitura é gravada nestes arquivos: a forma do disco não precisará mais ser adivinhada.</translation>
    </message>
    <message>
        <source>Les rôles impossibles à cet endroit sont grisés, avec la raison.</source>
        <extracomment>Words::greyedRolesHint() — Under the tree while the role menu is open: why some of its lines are greyed.</extracomment>
        <translation>Os papéis impossíveis neste lugar aparecem esmaecidos, com o motivo.</translation>
    </message>
    <message>
        <source>Pas maintenant&#xa0;: un dossier que ce choix touche est encore lu, ou déjà parti.</source>
        <extracomment>Words::roleWaitsForTheCards() — « Pas maintenant : un dossier que ce choix touche est encore lu, ou déjà parti. » — a role the cards it would change cannot take now (`Carrier::correctable`): offered, it was a click that did nothing.</extracomment>
        <translation>Agora não: uma pasta afetada por esta escolha ainda está sendo lida, ou já saiu.</translation>
    </message>
    <message>
        <source>Grisé&#xa0;: %1. %2</source>
        <extracomment>Words::rolesGreyed() — Says why a role cannot be chosen at this place, one sentence per greyed role: « Grisé : Édition. Une édition se range dans une série. » %1 is the role, %2 the reason (a sentence).</extracomment>
        <translation>Esmaecido: %1. %2</translation>
    </message>
    <message>
        <source>%1 lectures possibles</source>
        <extracomment>Words::readingsPossible() — How many ways a dropped folder can be read, at the start of a line: « Deux lectures possibles ». %1 is the number written out in words, with its capital.</extracomment>
        <translation>%1 leituras possíveis</translation>
    </message>
    <message>
        <source>Archive</source>
        <extracomment>Words::anArchive() — « Archive » — under the title of a file at a universe&apos;s root that no role reads: what it is, since it is no volume of anything. Its pages are not counted — no archive is opened for that.</extracomment>
        <translation>Arquivo compactado</translation>
    </message>
    <message>
        <source>Ce qui sera écrit</source>
        <extracomment>Words::whatWillBeWritten() — « Ce qui sera écrit » — over the files a reading writes, on its folder&apos;s sheet.</extracomment>
        <translation>O que será gravado</translation>
    </message>
    <message>
        <source>Livre seul</source>
        <extracomment>Words::roleOption() — A role as its menu names it: « Livre seul », « Tome d’une série », and the others as their chip does — the menu says what a click makes of it, the chip what it is.</extracomment>
        <translation>Livro único</translation>
    </message>
    <message>
        <source>Tome d’une série</source>
        <extracomment>Words::roleOption() — A role as its menu names it: « Livre seul », « Tome d’une série », and the others as their chip does — the menu says what a click makes of it, the chip what it is.</extracomment>
        <translation>Volume de uma série</translation>
    </message>
    <message>
        <source>Impossible&#xa0;: son oneshot.json ne se lit pas, et rien n’est écrit par-dessus.</source>
        <extracomment>Words::oneShotUnreadableReason() — « Livre seul » greyed on an archive whose `oneshot.json` does not read: nothing is written over what was not read.</extracomment>
        <translation>Impossível: o oneshot.json dele não é legível, e nada é gravado por cima.</translation>
    </message>
    <message>
        <source>Le déclarer livre seul</source>
        <extracomment>Words::declareABook() — The two places offered to an archive at a universe&apos;s root, and what the first one does.</extracomment>
        <translation>Declará-lo livro único</translation>
    </message>
    <message>
        <source>oneshot.json est écrit dans l’archive&#xa0;; elle reste à la racine.</source>
        <extracomment>Words::declareABookDetail()</extracomment>
        <translation>oneshot.json é gravado no arquivo compactado; ele continua na raiz.</translation>
    </message>
    <message>
        <source>Le ranger dans une série</source>
        <extracomment>Words::fileInASeries()</extracomment>
        <translation>Guardá-lo em uma série</translation>
    </message>
    <message>
        <source>Posé à la racine d’un univers sans se déclarer livre&#xa0;: il ne sera pas lu. Il n’apparaîtra nulle part tant qu’il n’a pas de rôle.</source>
        <extracomment>Words::unreadAtTheRoot() — Over the sheet of an archive at a universe&apos;s root that says it is no book.</extracomment>
        <translation>Colocado na raiz de um universo sem se declarar livro: não será lido. Não aparecerá em lugar nenhum enquanto não tiver um papel.</translation>
    </message>
    <message>
        <source>Aucun rôle&#xa0;: il ne sera pas lu</source>
        <extracomment>Words::noRoleNotRead() — « Aucun rôle : il ne sera pas lu » — that archive&apos;s line in the list.</extracomment>
        <translation>Sem papel: não será lido</translation>
    </message>
    <message>
        <source>À la racine&#xa0;· %1</source>
        <extracomment>Words::atTheRoot() — A folder at the root of the drop and how many items it holds: « À la racine · 3 ». %1 is the count.</extracomment>
        <translation>Na raiz&#xa0;· %1</translation>
    </message>
    <message>
        <source>Dans «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::insideOf() — « Dans « BD » » — over the list of a shelf&apos;s cards.</extracomment>
        <translation>Em “%1”</translation>
    </message>
    <message>
        <source>%1 archives sans rôle ne seront pas lues</source>
        <extracomment>Words::leftOutCount() — « 1 archive sans rôle ne sera pas lue ».</extracomment>
        <translation>%1 arquivos compactados sem papel não serão lidos</translation>
    </message>
    <message>
        <source>%1 archive sans rôle ne sera pas lue</source>
        <extracomment>Words::leftOutCount() — « 1 archive sans rôle ne sera pas lue ».</extracomment>
        <translation>%1 arquivo compactado sem papel não será lido</translation>
    </message>
    <message>
        <source>Confirmer les %1 lectures</source>
        <extracomment>Words::confirmReadings() — « Confirmer les 3 lectures » — the button while a reading is left to confirm.</extracomment>
        <translation>Confirmar as %1 leituras</translation>
    </message>
    <message>
        <source>Confirmer la lecture</source>
        <extracomment>Words::confirmReadings() — « Confirmer les 3 lectures » — the button while a reading is left to confirm.</extracomment>
        <translation>Confirmar a leitura</translation>
    </message>
    <message>
        <source>Rien n’est envoyé avant que les %1 lectures soient confirmées.</source>
        <extracomment>Words::nothingSentBeforeReadings() — « Rien n’est envoyé avant que les 3 lectures soient confirmées. » — the footer then.</extracomment>
        <translation>Nada é enviado antes de as %1 leituras serem confirmadas.</translation>
    </message>
    <message>
        <source>Rien n’est envoyé avant que la lecture soit confirmée.</source>
        <extracomment>Words::nothingSentBeforeReadings() — « Rien n’est envoyé avant que les 3 lectures soient confirmées. » — the footer then.</extracomment>
        <translation>Nada é enviado antes de a leitura ser confirmada.</translation>
    </message>
    <message numerus="yes">
        <source>%1&#xa0;/&#xa0;%n dossier(s) lu(s)</source>
        <extracomment>Words::foldersRead() — How far the reading of the drop has come: « 23 / 50 dossiers lus ». %1 is the folders read, %n the folders to read in all; the spaces around the slash do not break.</extracomment>
        <translation>
            <numerusform>%1&#xa0;/&#xa0;%n pasta lida</numerusform>
            <numerusform>%1&#xa0;/&#xa0;%n pastas lidas</numerusform>
        </translation>
    </message>
    <message>
        <source>%1 à compléter</source>
        <extracomment>Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. Empty when nothing waits.</extracomment>
        <translation>%1 a completar</translation>
    </message>
    <message>
        <source>%1 encore en lecture</source>
        <extracomment>Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. Empty when nothing waits.</extracomment>
        <translation>%1 ainda em leitura</translation>
    </message>
    <message>
        <source>%1 en échec</source>
        <extracomment>Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. Empty when nothing waits.</extracomment>
        <translation>%1 com falha</translation>
    </message>
    <message numerus="yes">
        <source>%n séries attendent&#xa0;: %1. Elles ne retiennent pas les autres.</source>
        <extracomment>Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. French agrees the verb, so one series is its own sentence. %n is how many series wait, %1 why, as a list.</extracomment>
        <translation>
            <numerusform>%n série espera: %1. Ela não segura as outras.</numerusform>
            <numerusform>%n séries esperam: %1. Elas não seguram as outras.</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n série attend&#xa0;: %1. Elle ne retient pas les autres.</source>
        <extracomment>Words::waitingSeries() — The same sentence for a single series: « 1 série attend : 1 à compléter. Elle ne retient pas les autres. » %n is 1, %1 why.</extracomment>
        <translation>
            <numerusform>%n série espera: %1. Ela não segura as outras.</numerusform>
            <numerusform>%n séries esperam: %1. Elas não seguram as outras.</numerusform>
        </translation>
    </message>
    <message>
        <source>%1&#xa0;· crédits</source>
        <extracomment>Words::volumesCredited() — The heading over the list of one series&apos; volumes when it shows their credits: « Tomes de Blue Period · crédits ». %1 is « Tomes de Blue Period ».</extracomment>
        <translation>%1&#xa0;· créditos</translation>
    </message>
    <message numerus="yes">
        <source>%n auteur(s) au total</source>
        <extracomment>Words::creditsFooter() — « 12 auteurs au total » — its footer: the people of the series, each once. With `lacking` values still missing that hold a series back, they come first — « 2 valeurs manquent encore · 12 auteurs au total ». It counted « 1 crédit manque … Words::creditsFooter() — The foot of the credits list: « 12 auteurs au total ». %n is how many people.</extracomment>
        <translation>
            <numerusform>%n autor no total</numerusform>
            <numerusform>%n autores no total</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>universe.json et %n ordre(s) de lecture</source>
        <extracomment>Words::ordersSummary() — « 1 univers · 5 séries · universe.json et 2 ordres de lecture » — the line under the title when a universe of the drop declares its reading orders. Words::ordersSummary() — The end of the line under the title of a drop that holds an universe: « universe.json et 2 ordres de lecture ». universe.json is a file name and keeps it; %n is the number of reading orders.</extracomment>
        <translation>
            <numerusform>universe.json e %n ordem de leitura</numerusform>
            <numerusform>universe.json e %n ordens de leitura</numerusform>
        </translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» recopie les étapes de «&#xa0;%2&#xa0;»&#xa0;; les inclure à la place laisserait un seul endroit à tenir à jour.</source>
        <extracomment>Words::ordersCopied() — « « Tout Aquilon » recopie les étapes de « Terres d’Arran » ; … » — under the orders of a universe one of which writes again every step of another: two places to keep in step.</extracomment>
        <translation>“%1” copia as etapas de “%2”; incluí-las no lugar deixaria um único lugar a manter atualizado.</translation>
    </message>
    <message>
        <source>+ Étiquette</source>
        <extracomment>Words::addWord() — « + Étiquette », « Ajouter un nom », « + Genre » — what an empty list field of a sheet offers to add.</extracomment>
        <translation>+ Tag</translation>
    </message>
    <message>
        <source>+ Genre</source>
        <extracomment>Words::addWord() — « + Étiquette », « Ajouter un nom », « + Genre » — what an empty list field of a sheet offers to add.</extracomment>
        <translation>+ Gênero</translation>
    </message>
    <message>
        <source>Ajouter un nom</source>
        <extracomment>Words::addWord() — « + Étiquette », « Ajouter un nom », « + Genre » — what an empty list field of a sheet offers to add.</extracomment>
        <translation>Adicionar um nome</translation>
    </message>
    <message>
        <source>obligatoire</source>
        <extracomment>Words::requiredLegend() — What the green asterisk after a field&apos;s name means, at the right of the sheet&apos;s bar.</extracomment>
        <translation>obrigatório</translation>
    </message>
    <message>
        <source>%1&#xa0;: retirer «&#xa0;%2&#xa0;»</source>
        <extracomment>Words::removeWordFrom() — The accessible name of the button that removes one value from a list field: « Genres : retirer « Shōnen » ». %1 is the field&apos;s label, %2 the value.</extracomment>
        <translation>%1: remover “%2”</translation>
    </message>
    <message>
        <source>Auteurs de la série</source>
        <extracomment>Words::seriesCredits() — The section of a series&apos; sheet that says whom it is credited to, and its pieces.</extracomment>
        <translation>Autores da série</translation>
    </message>
    <message>
        <source>Voir tous les auteurs</source>
        <extracomment>Words::showEveryCredit() — The way to see every person of the series, and to fold them back.</extracomment>
        <translation>Ver todos os autores</translation>
    </message>
    <message>
        <source>Replier les auteurs</source>
        <extracomment>Words::foldTheCredits()</extracomment>
        <translation>Recolher os autores</translation>
    </message>
    <message>
        <source>Arcs</source>
        <extracomment>Words::arcsSection() — The arcs of a series on its sheet: the section, its button (« Éditer les arcs · 2 », or the invitation when there are none), the window and its columns.</extracomment>
        <translation>Arcos</translation>
    </message>
    <message>
        <source>Ajouter des arcs</source>
        <extracomment>Words::arcsEdit()</extracomment>
        <translation>Adicionar arcos</translation>
    </message>
    <message>
        <source>Éditer les arcs&#xa0;· %1</source>
        <extracomment>Words::arcsEdit() — The button that opens the arcs editor when the series has some: « Éditer les arcs · 4 ». %1 is how many arcs.</extracomment>
        <translation>Editar os arcos&#xa0;· %1</translation>
    </message>
    <message>
        <source>Arcs de la série</source>
        <extracomment>Words::arcsWindowTitle()</extracomment>
        <translation>Arcos da série</translation>
    </message>
    <message>
        <source>+&#xa0;Un arc</source>
        <extracomment>Words::arcsAdd()</extracomment>
        <translation>+&#xa0;Um arco</translation>
    </message>
    <message>
        <source>%1,&#xa0;p.&#xa0;%2</source>
        <extracomment>Words::arcsFallsInChapters() — A volume and the page in it: « Tome 3, p. 12 ». %1 is the volume, %2 the page.</extracomment>
        <translation>%1,&#xa0;p.&#xa0;%2</translation>
    </message>
    <message>
        <source>%1&#xa0;→ chapitre %2, %3</source>
        <extracomment>Words::arcsFallsInChapters() — Where an arc of the series falls in the chapters of a volume: « Tome 3, p. 12 → chapitre 20, Tome 4, p. 3 ». %1 and %3 are the volume, and the page in it, where the arc starts and ends; %2 is the chapter number.</extracomment>
        <translation>%1&#xa0;→ capítulo %2, %3</translation>
    </message>
    <message>
        <source>tome&#xa0;%1</source>
        <extracomment>Words::arcsFallsInVolumes() — Where an arc falls when it fits in one volume: « tome 3 ». %1 is its number.</extracomment>
        <translation>volume&#xa0;%1</translation>
    </message>
    <message>
        <source>tomes&#xa0;%1 à %2</source>
        <extracomment>Words::arcsFallsInVolumes() — Where an arc falls when it spans volumes: « tomes 3 à 5 ». %1 and %2 are the first and the last.</extracomment>
        <translation>volumes&#xa0;%1 a %2</translation>
    </message>
    <message>
        <source>Ajouter des chapitres</source>
        <extracomment>Words::chaptersEdit()</extracomment>
        <translation>Adicionar capítulos</translation>
    </message>
    <message>
        <source>Éditer les chapitres&#xa0;· %1</source>
        <extracomment>Words::chaptersEdit() — The button that opens the chapters editor when the volume has some: « Éditer les chapitres · 12 ». %1 is how many chapters.</extracomment>
        <translation>Editar os capítulos&#xa0;· %1</translation>
    </message>
    <message>
        <source>Chapitres du %1</source>
        <extracomment>Words::chaptersWindowTitle() — « Chapitres du tome 2 ». %1 is the volume, in lowercase.
----------
Words::chaptersOfVolume() — « Chapitres du tome 2 » — over the list of the chapters of the volume.</extracomment>
        <translation>Capítulos do %1</translation>
    </message>
    <message>
        <source>Chapitres de «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::chaptersWindowTitle()</extracomment>
        <translation>Capítulos de “%1”</translation>
    </message>
    <message>
        <source>+&#xa0;Chapitre</source>
        <extracomment>Words::chaptersAdd()</extracomment>
        <translation>+&#xa0;Capítulo</translation>
    </message>
    <message numerus="yes">
        <source>chapitres %1 à %2, sur %n tome(s)</source>
        <extracomment>Words::chaptersArcRuns() — What an arc covers in the chapters of the edition: « chapitres 12 à 30, sur 3 tomes ». %1 and %2 are the first and the last chapter, %n is how many volumes the arc runs over.</extracomment>
        <translation>
            <numerusform>capítulos %1 a %2, em %n volume</numerusform>
            <numerusform>capítulos %1 a %2, em %n volumes</numerusform>
        </translation>
    </message>
    <message>
        <source>chapitre %1, page %2</source>
        <extracomment>Words::chaptersArcStarts() — Where an arc starts: « chapitre 12 », or « chapitre 12, page 4 » when the page is known. %1 is the chapter number, %2 the page.</extracomment>
        <translation>capítulo %1, página %2</translation>
    </message>
    <message>
        <source>commence ici</source>
        <extracomment>Words::chaptersArcState() — « commence ici » or « se poursuit », after the arc&apos;s name.</extracomment>
        <translation>começa aqui</translation>
    </message>
    <message>
        <source>se poursuit</source>
        <translation>continua</translation>
    </message>
    <message>
        <source>Les arcs courent d’un tome à l’autre et peuvent s’arrêter au milieu de celui-ci&#xa0;: ils sont montrés ici, et se modifient dans la série.</source>
        <extracomment>Words::chaptersArcsNote() — Under the chapters: the arcs are shown there and changed on the series.</extracomment>
        <translation>Os arcos correm de um volume a outro e podem parar no meio deste: eles são mostrados aqui e se alteram na série.</translation>
    </message>
    <message>
        <source>Modifier les arcs</source>
        <extracomment>Words::chaptersArcsEdit()</extracomment>
        <translation>Alterar os arcos</translation>
    </message>
    <message>
        <source>Arc</source>
        <extracomment>Words::chaptersArcLabel()</extracomment>
        <translation>Arco</translation>
    </message>
    <message>
        <source>Chap.&#xa0;{n}</source>
        <extracomment>Words::defaultChapterLabel() — « Chap. {n} » — what a series&apos; chapters are called when its `work.json` says nothing: the server&apos;s `DEFAULT_CHAPTER_LABEL`, shown greyed in the empty box.</extracomment>
        <translation>Cap.&#xa0;{n}</translation>
    </message>
    <message>
        <source>{n} est le numéro, {n:000} le complète de zéros (Chap.007)&#xa0;; sans {n}, le numéro suit le nom.</source>
        <extracomment>Words::chapterLabelHint() — Under a series&apos; chapter label, in grey: how a form is written — `{n}`, its zeros, and the number that follows a form without it (the server&apos;s `compose`).</extracomment>
        <translation>{n} é o número, {n:000} o completa com zeros (Cap.007); sem {n}, o número vem depois do nome.</translation>
    </message>
    <message>
        <source>Numéroter à partir de</source>
        <extracomment>Words::chaptersNumberFrom()</extracomment>
        <translation>Numerar a partir de</translation>
    </message>
    <message>
        <source>Garder les chapitres</source>
        <extracomment>Words::chaptersKeep()</extracomment>
        <translation>Manter os capítulos</translation>
    </message>
    <message>
        <source>N°</source>
        <extracomment>Words::chaptersColumn() — The header of the column that holds the number of each chapter: « N° ».</extracomment>
        <translation>N.º</translation>
    </message>
    <message>
        <source>Début</source>
        <extracomment>Words::chaptersColumn()</extracomment>
        <translation>Início</translation>
    </message>
    <message>
        <source>Un numéro chacun, écrit en chiffres, et une page de début qui est un nombre entier.</source>
        <extracomment>Words::chaptersRefused()</extracomment>
        <translation>Um número cada um, escrito em algarismos, e uma página de início que seja um número inteiro.</translation>
    </message>
    <message>
        <source>+&#xa0;Une saga</source>
        <extracomment>Words::arcsAddSaga()</extracomment>
        <translation>+&#xa0;Uma saga</translation>
    </message>
    <message>
        <source>Saga</source>
        <extracomment>Words::arcsKind() — « Arc » / « Saga » — what a line is, said before its name.</extracomment>
        <translation>Saga</translation>
    </message>
    <message numerus="yes">
        <source>%n saga(s)</source>
        <extracomment>Words::arcsCount() — « 3 sagas · 9 arcs » beside the window&apos;s title; the sagas left out when there are none.</extracomment>
        <translation>
            <numerusform>%n saga</numerusform>
            <numerusform>%n sagas</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n arc(s)&#xa0;· %1</source>
        <extracomment>Words::arcsSagaSpan() — « 3 arcs · chapitres 2 à 194 » — a saga&apos;s line, its range that of the arcs under it.</extracomment>
        <translation>
            <numerusform>%n arco&#xa0;· %1</numerusform>
            <numerusform>%n arcos&#xa0;· %1</numerusform>
        </translation>
    </message>
    <message>
        <source>%1&#xa0;· aucun arc</source>
        <extracomment>Words::arcsGap() — A stretch of chapters that no arc covers: « chapitres 12 à 30 · aucun arc ». %1 is the stretch.</extracomment>
        <translation>%1&#xa0;· nenhum arco</translation>
    </message>
    <message>
        <source>Aucune saga</source>
        <extracomment>Words::arcsNoSaga() — « Aucune saga » — the separator&apos;s name, which nobody types.</extracomment>
        <translation>Nenhuma saga</translation>
    </message>
    <message>
        <source>Commencer à l’arc…</source>
        <extracomment>Words::arcsStartAt() — « Commencer à l’arc… » — the menu that places the chosen separator before an arc.</extracomment>
        <translation>Começar no arco…</translation>
    </message>
    <message>
        <source>Pages et tomes de</source>
        <extracomment>Words::arcsEditionPick() — « Pages et tomes de » before the edition whose pages the window gives, and the column&apos;s head.</extracomment>
        <translation>Páginas e volumes de</translation>
    </message>
    <message>
        <source>Dans cette édition</source>
        <extracomment>Words::arcsInEdition()</extracomment>
        <translation>Nesta edição</translation>
    </message>
    <message>
        <source>Séparateur choisi&#xa0;: ↑ ↓ pour le déplacer, ou</source>
        <extracomment>Words::arcsMoveHint() — « Séparateur choisi : ↑ ↓ pour le déplacer, ou » — said while a separator is chosen.</extracomment>
        <translation>Separador escolhido: ↑ ↓ para movê-lo, ou</translation>
    </message>
    <message>
        <source>Garder les arcs</source>
        <extracomment>Words::arcsKeep()</extracomment>
        <translation>Manter os arcos</translation>
    </message>
    <message>
        <source>Dans la saga</source>
        <extracomment>Words::arcsColumn()</extracomment>
        <translation>Na saga</translation>
    </message>
    <message>
        <source>Compté en</source>
        <extracomment>Words::arcsColumn()</extracomment>
        <translation>Contado em</translation>
    </message>
    <message>
        <source>De</source>
        <extracomment>Words::arcsColumn()
----------
Words::orderFromColumn()
----------
Words::spliceFromLabel() — The two ends of the range, « De » and « à », and the two sides, « Actuel » and « Source ».</extracomment>
        <translation>De</translation>
    </message>
    <message>
        <source>À</source>
        <extracomment>Words::orderToColumn() — The header of the column that holds the last number of a range of steps in a reading order, opposite « De ».</extracomment>
        <translation>A</translation>
    </message>
    <message>
        <source>Les arcs se rangent seuls par leur premier chapitre&#xa0;; on ne les déplace pas. Une saga est un séparateur&#xa0;: un arc appartient au séparateur au-dessus de lui, et la saga couvre les chapitres de ses arcs. Glisser un séparateur (ou ↑ ↓) déplace sa frontière&#xa0;; «&#xa0;Aucune saga&#xa0;» arrête la précédente. Retirer une saga rend ses arcs à celle d’avant.</source>
        <extracomment>Words::arcsNote()</extracomment>
        <translation>Os arcos se ordenam sozinhos pelo primeiro capítulo; não se movem. Uma saga é um separador: um arco pertence ao separador acima dele, e a saga cobre os capítulos dos arcos dela. Arrastar um separador (ou ↑ ↓) move a fronteira dele; “Nenhuma saga” encerra a anterior. Remover uma saga devolve os arcos dela à anterior.</translation>
    </message>
    <message>
        <source>Un nom chacun, un début et une fin écrits en chiffres, une fin qui ne précède pas le début, et des sagas qui ne mêlent pas chapitres et tomes.</source>
        <extracomment>Words::arcsRefused()</extracomment>
        <translation>Um nome para cada um, um início e um fim escritos em algarismos, um fim que não precede o início, e sagas que não misturam capítulos e volumes.</translation>
    </message>
    <message>
        <source>Ordres de lecture</source>
        <extracomment>Words::readingOrders() — « Ordres de lecture » — the section of a universe&apos;s sheet listing them.</extracomment>
        <translation>Ordens de leitura</translation>
    </message>
    <message>
        <source>Sous-ensemble</source>
        <extracomment>Words::subsetOrder()</extracomment>
        <translation>Subconjunto</translation>
    </message>
    <message numerus="yes">
        <source>%n étape(s) écrite(s)&#xa0;· %1 une fois aplati</source>
        <extracomment>Words::orderFooter() — « 5 étapes écrites · 7 une fois aplati » — under the steps of the order being written: what it says itself, and what the reader reads once its inclusions are read in place.</extracomment>
        <translation>
            <numerusform>%n etapa escrita&#xa0;· %1 depois de achatada</numerusform>
            <numerusform>%n etapas escritas&#xa0;· %1 depois de achatada</numerusform>
        </translation>
    </message>
    <message>
        <source>Enregistrer les ordres</source>
        <extracomment>Words::saveOrders() — « Enregistrer l’ordre », « Enregistrer les ordres » — by the orders a save would write.</extracomment>
        <translation>Salvar as ordens</translation>
    </message>
    <message>
        <source>Enregistrer l’ordre</source>
        <translation>Salvar a ordem</translation>
    </message>
    <message>
        <source>Dans «&#xa0;%1&#xa0;», inclure «&#xa0;%2&#xa0;» ramènerait à «&#xa0;%1&#xa0;».</source>
        <extracomment>Words::includeWouldLoop() — « Dans « Terres d’Arran », inclure « Tout Aquilon » ramènerait à « Terres d’Arran ». » — why an order is greyed among those `of` may include: `through` already reads `of`.</extracomment>
        <translation>Em “%1”, incluir “%2” levaria de volta a “%1”.</translation>
    </message>
    <message>
        <source>Lu dans «&#xa0;%1&#xa0;»&#xa0;· se modifie là-bas</source>
        <extracomment>Words::inheritedFrom() — « Lu dans « Terres d’Arran » · se modifie là-bas » — under the steps an inclusion reads.</extracomment>
        <translation>Lido em “%1”&#xa0;· se altera lá</translation>
    </message>
    <message>
        <source>Inclure «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::includeStep() — « Inclure « Terres d’Arran » » — the line of a step that reads another order.</extracomment>
        <translation>Incluir “%1”</translation>
    </message>
    <message>
        <source>Œuvre entière</source>
        <extracomment>Words::orderUnit() — « Œuvre entière », « Tomes », « Chapitres » — a step&apos;s unit, &quot;&quot;, &quot;VOLUME&quot; or &quot;CHAPTER&quot;.</extracomment>
        <translation>Obra inteira</translation>
    </message>
    <message>
        <source>La plage va à rebours&#xa0;: son premier numéro passe le dernier.</source>
        <extracomment>Words::rangeBackwards() — A range whose first number is past its last: the scan leaves such a step out.</extracomment>
        <translation>O intervalo vai ao contrário: o primeiro número passa do último.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» a plusieurs éditions, et leurs tomes ne se comptent pas de la même façon&#xa0;: choisissez laquelle.</source>
        <extracomment>Words::rangeNeedsEdition() — A range of volumes on a work of several editions, which does not say which one it counts.</extracomment>
        <translation>“%1” tem várias edições, e seus volumes não são contados da mesma forma: escolha qual.</translation>
    </message>
    <message>
        <source>Un chapitre est le même dans chaque édition&#xa0;: une plage de chapitres n’en nomme aucune.</source>
        <extracomment>Words::chapterRangeNamesNoEdition() — A range of chapters that names an edition: the server refuses one.</extracomment>
        <translation>Um capítulo é o mesmo em cada edição: um intervalo de capítulos não nomeia nenhuma.</translation>
    </message>
    <message>
        <source>Le serveur ne lirait pas cet ordre en entier&#xa0;: il dépasserait ce qu’un univers peut tenir une fois aplati.</source>
        <extracomment>Words::orderPastTheCeiling() — A change that would take the orders past what the server reads of a universe.</extracomment>
        <translation>O servidor não leria esta ordem inteira: ela passaria do que um universo pode conter depois de achatado.</translation>
    </message>
    <message>
        <source>Glisser une étape pour la déplacer</source>
        <extracomment>Words::orderDragHint() — The order editor&apos;s own words, over its tabs, its table, its sheet and its rail.</extracomment>
        <translation>Arraste uma etapa para movê-la</translation>
    </message>
    <message>
        <source>Étape</source>
        <extracomment>Words::orderStepColumn()</extracomment>
        <translation>Etapa</translation>
    </message>
    <message>
        <source>Unité</source>
        <extracomment>Words::orderUnitColumn()</extracomment>
        <translation>Unidade</translation>
    </message>
    <message>
        <source>Proposé</source>
        <extracomment>Words::proposedStep() — « Proposé » — an inclusion offered in place of the steps it would read, not yet kept.</extracomment>
        <translation>Proposto</translation>
    </message>
    <message>
        <source>+ Une œuvre</source>
        <extracomment>Words::addWorkStep()</extracomment>
        <translation>+ Uma obra</translation>
    </message>
    <message>
        <source>+ Inclure un ordre</source>
        <extracomment>Words::addIncludeStep()</extracomment>
        <translation>+ Incluir uma ordem</translation>
    </message>
    <message>
        <source>Ordres</source>
        <extracomment>Words::ordersHeading()</extracomment>
        <translation>Ordens</translation>
    </message>
    <message>
        <source>Séries</source>
        <extracomment>Words::seriesHeading()
----------
Words::aimedListUniverse() — « Séries », over the lines of an universe.</extracomment>
        <translation>Séries</translation>
    </message>
    <message>
        <source>Étape %1</source>
        <extracomment>Words::stepNumbered() — « Étape 2 », over the sheet of the step selected, counted from 1 as a reader counts.</extracomment>
        <translation>Etapa %1</translation>
    </message>
    <message>
        <source>Inclure un autre ordre</source>
        <extracomment>Words::includeAnother()</extracomment>
        <translation>Incluir outra ordem</translation>
    </message>
    <message>
        <source>Inclure au lieu de recopier.</source>
        <extracomment>Words::includeInstead()</extracomment>
        <translation>Incluir em vez de copiar.</translation>
    </message>
    <message>
        <source>L’étape nomme un ordre du même univers&#xa0;; ses étapes sont lues à sa place, à jour.</source>
        <extracomment>Words::includeExplained() — « L’étape nomme un ordre du même univers ; … » — what an inclusion is, under the heading.</extracomment>
        <translation>A etapa nomeia uma ordem do mesmo universo; as etapas dela são lidas no lugar, sempre atualizadas.</translation>
    </message>
    <message>
        <source>Ordre inclus</source>
        <extracomment>Words::includedOrder()</extracomment>
        <translation>Ordem incluída</translation>
    </message>
    <message>
        <source>Étapes héritées</source>
        <extracomment>Words::inheritedSteps()</extracomment>
        <translation>Etapas herdadas</translation>
    </message>
    <message>
        <source>Ordre aplati</source>
        <extracomment>Words::flatOrder()</extracomment>
        <translation>Ordem achatada</translation>
    </message>
    <message>
        <source>Si «&#xa0;%1&#xa0;» change, «&#xa0;%2&#xa0;» suit.</source>
        <extracomment>Words::followsIt() — « Si « Terres d’Arran » change, « Tout Aquilon » suit. »</extracomment>
        <translation>Se “%1” mudar, “%2” acompanha.</translation>
    </message>
    <message>
        <source>Rien n’est recopié&#xa0;: il n’y a qu’un endroit à tenir à jour.</source>
        <extracomment>Words::nothingCopied()</extracomment>
        <translation>Nada é copiado: há um só lugar a manter atualizado.</translation>
    </message>
    <message>
        <source>Une boucle est refusée</source>
        <extracomment>Words::loopRefused()</extracomment>
        <translation>Um laço é recusado</translation>
    </message>
    <message>
        <source>Un ordre ne peut pas s’inclure lui-même, même par un autre.</source>
        <extracomment>Words::loopExplained()</extracomment>
        <translation>Uma ordem não pode incluir a si mesma, nem por meio de outra.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» porte l’identifiant d’un ordre écrit avant lui&#xa0;: le serveur ne le lit pas, et rien ne peut l’inclure.</source>
        <extracomment>Words::orderDisregarded() — An order bearing the id of one written before it, which the scan disregards.</extracomment>
        <translation>“%1” tem o identificador de uma ordem escrita antes dela: o servidor não a lê, e nada pode incluí-la.</translation>
    </message>
    <message>
        <source>Aucune</source>
        <extracomment>Words::noEdition() — « Aucune » — the edition of a step that names none.</extracomment>
        <translation>Nenhuma</translation>
    </message>
    <message>
        <source>Choisir l’ordre à inclure</source>
        <extracomment>Words::chooseIncludedOrder() — What « Ordre inclus » says while the inclusion names no order it can read.</extracomment>
        <translation>Escolher a ordem a incluir</translation>
    </message>
    <message>
        <source>Garder l’inclusion</source>
        <extracomment>Words::keepInclusion() — « Garder l’inclusion » — the proposal kept as it is, without saving yet.</extracomment>
        <translation>Manter a inclusão</translation>
    </message>
    <message>
        <source>Œuvre</source>
        <extracomment>Words::stepWork()</extracomment>
        <translation>Obra</translation>
    </message>
    <message>
        <source>Absente de ce dépôt&#xa0;: l’étape est gardée, l’œuvre est peut-être déjà sur le serveur.</source>
        <extracomment>Words::absentFromDrop() — A step whose work this drop does not hold, and why it is kept.</extracomment>
        <translation>Ausente desta importação: a etapa é mantida, a obra talvez já esteja no servidor.</translation>
    </message>
    <message>
        <source>Retirer «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::removeStep() — « Retirer « Elfes » » — the × of a step, as a screen reader names it.</extracomment>
        <translation>Remover “%1”</translation>
    </message>
    <message>
        <source>Ctrl+Haut et Ctrl+Bas la déplacent, Suppr la retire</source>
        <extracomment>Words::stepKeys() — How a step is moved and removed from the keys, said with the step.</extracomment>
        <translation>Ctrl+Cima e Ctrl+Baixo a movem, Delete a remove</translation>
    </message>
    <message>
        <source>album</source>
        <translation>álbum</translation>
    </message>
    <message>
        <source>élément</source>
        <translation>item</translation>
    </message>
    <message>
        <source>Réimporter le chapitre %1</source>
        <extracomment>Words::reimportVolume() — « Réimporter le chapitre 98 » — over the frame of a reimport aimed at a chapter file. %1 is the number or the name the files gave it.</extracomment>
        <translation>Reimportar o capítulo %1</translation>
    </message>
    <message>
        <source>Réimporter l’album %1</source>
        <extracomment>Words::reimportVolume() — « Réimporter l’album 2 » — aimed at an album of a BD. %1 is the number or the name the files gave it.</extracomment>
        <translation>Reimportar o álbum %1</translation>
    </message>
    <message>
        <source>Réimporter l’élément %1</source>
        <extracomment>Words::reimportVolume() — « Réimporter l’élément 2 » — aimed at a file that is neither. %1 is the number or the name the files gave it.</extracomment>
        <translation>Reimportar o item %1</translation>
    </message>
    <message>
        <source>Réimporter le %1</source>
        <extracomment>Words::reimportVolume() — « Réimporter le tome 2 » — over the frame of a reimport aimed at a volume.</extracomment>
        <translation>Reimportar o %1</translation>
    </message>
    <message>
        <source>Réimporter %1</source>
        <extracomment>Words::reimportTitle() — « Réimporter Blue Period » — aimed at anything else.</extracomment>
        <translation>Reimportar %1</translation>
    </message>
    <message>
        <source>Ajouter des éditions à %1</source>
        <extracomment>Words::addEditionsTitle() — The title of the import that adds editions to the series `name`, and the line under it saying what a file dropped there becomes: an edition, never a volume of the one already held.</extracomment>
        <translation>Adicionar edições a %1</translation>
    </message>
    <message>
        <source>Ses tomes iront dans un dossier à ce nom et seront renommés. La lecture en cours est conservée.</source>
        <extracomment>Words::editionNameHelp() — The line under the name field of an edition an import adds, what the edition holds meanwhile, and the sentences that say what is wrong with a name.</extracomment>
        <translation>Os volumes irão para uma pasta com este nome e serão renomeados. A leitura em andamento é mantida.</translation>
    </message>
    <message>
        <source>Édition sans nom</source>
        <extracomment>Words::unnamedEdition()</extracomment>
        <translation>Edição sem nome</translation>
    </message>
    <message>
        <source>Édition actuelle</source>
        <extracomment>Words::currentEdition()</extracomment>
        <translation>Edição atual</translation>
    </message>
    <message>
        <source>Un nom est nécessaire</source>
        <extracomment>Words::editionNameMissing()</extracomment>
        <translation>É preciso um nome</translation>
    </message>
    <message>
        <source>Ce nom est déjà celui de «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::editionNameTaken()</extracomment>
        <translation>Este nome já é o de “%1”</translation>
    </message>
    <message>
        <source>Chaque dossier déposé devient une nouvelle édition de la série</source>
        <extracomment>Words::addEditionsSubtitle()</extracomment>
        <translation>Cada pasta solta vira uma nova edição da série</translation>
    </message>
    <message numerus="yes">
        <source>Série · %1 · %n tome(s) dans la bibliothèque</source>
        <extracomment>Words::reimportSeriesHolds() — « Série · Édition française · 12 tomes dans la bibliothèque » — the series aimed at. %1 is the name of the edition, %n the volumes the library holds of it.</extracomment>
        <translation>
            <numerusform>Série · %1 · %n volume na biblioteca</numerusform>
            <numerusform>Série · %1 · %n volumes na biblioteca</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Série · %n tome(s) dans la bibliothèque</source>
        <extracomment>Words::reimportHolds() — « Série · 12 tomes dans la bibliothèque » — the series aimed at, when it has a single edition. %n is the volumes the library holds of it.</extracomment>
        <translation>
            <numerusform>Série · %n volume na biblioteca</numerusform>
            <numerusform>Série · %n volumes na biblioteca</numerusform>
        </translation>
    </message>
    <message>
        <source>Cible</source>
        <extracomment>Words::aimedRail() — « Cible » — over the way down to what is aimed at.</extracomment>
        <translation>Alvo</translation>
    </message>
    <message>
        <source>La cible est tenue&#xa0;: l’arbre montre où l’on se trouve, et le reste de la bibliothèque n’est pas touché.</source>
        <extracomment>Words::aimedRailNoteVolume() — Under that way down, for a volume and for a series.</extracomment>
        <translation>O alvo é mantido: a árvore mostra onde você está, e o resto da biblioteca não é tocado.</translation>
    </message>
    <message>
        <source>Aucune progression de lecture n’est touchée.</source>
        <extracomment>Words::aimedRailNoteSeries()</extracomment>
        <translation>Nenhum progresso de leitura é tocado.</translation>
    </message>
    <message>
        <source>Cible&#xa0;: le %1</source>
        <extracomment>Words::aimedVolumeNote() — « Cible : le tome 2 » — over the toolbar, for a volume aimed at.</extracomment>
        <translation>Alvo: o %1</translation>
    </message>
    <message numerus="yes">
        <source>%n ajouté(s)</source>
        <extracomment>Words::aimedChanges() — « 2 ajoutés · 2 remplacés · 1 absent » — a part left out where it is nought.</extracomment>
        <translation>
            <numerusform>%n adicionado</numerusform>
            <numerusform>%n adicionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n remplacé(s)</source>
        <extracomment>Words::aimedChanges() — « 2 ajoutés · 2 remplacés · 1 absent » — a part left out where it is nought.</extracomment>
        <translation>
            <numerusform>%n substituído</numerusform>
            <numerusform>%n substituídos</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n absent(s)</source>
        <extracomment>Words::aimedChanges() — « 2 ajoutés · 2 remplacés · 1 absent » — a part left out where it is nought.</extracomment>
        <translation>
            <numerusform>%n ausente</numerusform>
            <numerusform>%n ausentes</numerusform>
        </translation>
    </message>
    <message>
        <source>Ce que vous apportez</source>
        <extracomment>Words::aimedListVolume() — « Ce que vous apportez » and « Tomes qui changent » — over the list.</extracomment>
        <translation>O que você traz</translation>
    </message>
    <message>
        <source>Tomes qui changent</source>
        <extracomment>Words::aimedListSeries()</extracomment>
        <translation>Volumes que mudam</translation>
    </message>
    <message>
        <source>CHAPITRE</source>
        <extracomment>Words::coverWord() — The word over the number a borrowed cover carries, in an edition that mixes volumes and chapters: « TOME », « CHAPITRE ». Written in capitals and not raised by a `toUpper`, for the reason the header gives: a word is spelled here, once.</extracomment>
        <translation>CAPÍTULO</translation>
    </message>
    <message>
        <source>TOME</source>
        <translation>VOLUME</translation>
    </message>
    <message>
        <source>Mettre à jour</source>
        <extracomment>Words::aimChip()</extracomment>
        <translation>Atualizar</translation>
    </message>
    <message>
        <source>Garder</source>
        <extracomment>Words::aimChip()
----------
Words::chapterKept()
----------
Words::seriesKeepChip()</extracomment>
        <translation>Manter</translation>
    </message>
    <message>
        <source>Autre tome</source>
        <extracomment>Words::aimChip()</extracomment>
        <translation>Outro volume</translation>
    </message>
    <message>
        <source>Autre série</source>
        <extracomment>Words::aimChip()</extracomment>
        <translation>Outra série</translation>
    </message>
    <message>
        <source>Sans numéro</source>
        <extracomment>Words::aimChip()</extracomment>
        <translation>Sem número</translation>
    </message>
    <message>
        <source>Deux fois</source>
        <extracomment>Words::aimChip()</extracomment>
        <translation>Duas vezes</translation>
    </message>
    <message>
        <source>Identique</source>
        <extracomment>Words::aimChip()
----------
Words::seriesIdenticalChip()</extracomment>
        <translation>Idêntico</translation>
    </message>
    <message>
        <source>%1 → %2 pages · progression gardée</source>
        <extracomment>Words::pagesGoFromTo() — « 196 → 200 pages · progression gardée » and its parts.</extracomment>
        <translation>%1 → %2 páginas · progresso mantido</translation>
    </message>
    <message>
        <source>%1 → %2 pages</source>
        <extracomment>Words::pagesGoFromTo() — How many pages a volume had and has, when the reader&apos;s place is lost: « 180 → 192 pages ». %1 and %2 are the page counts.</extracomment>
        <translation>%1 → %2 páginas</translation>
    </message>
    <message>
        <source>titre ajouté «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::titleAdded()</extracomment>
        <translation>título adicionado “%1”</translation>
    </message>
    <message>
        <source>titre changé «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::titleChanged()</extracomment>
        <translation>título alterado “%1”</translation>
    </message>
    <message>
        <source>chapitres changés</source>
        <extracomment>Words::chaptersChanged()</extracomment>
        <translation>capítulos alterados</translation>
    </message>
    <message>
        <source>nouveau · %1 pages</source>
        <extracomment>Words::newVolume()</extracomment>
        <translation>novo · %1 páginas</translation>
    </message>
    <message>
        <source>nouveau</source>
        <translation>novo</translation>
    </message>
    <message>
        <source>absent de l’apport</source>
        <extracomment>Words::absentFromTheDrop()</extracomment>
        <translation>ausente da importação</translation>
    </message>
    <message>
        <source>identique à la bibliothèque</source>
        <extracomment>Words::sameAsHeld()</extracomment>
        <translation>idêntico ao da biblioteca</translation>
    </message>
    <message>
        <source>ComicInfo&#xa0;: %1 · %2 p.</source>
        <extracomment>Words::comicInfoSays()</extracomment>
        <translation>ComicInfo: %1 · %2 p.</translation>
    </message>
    <message>
        <source>dit appartenir à «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::saysItBelongsTo()</extracomment>
        <translation>diz pertencer a “%1”</translation>
    </message>
    <message>
        <source>aucun numéro lu</source>
        <extracomment>Words::withoutNumber()</extracomment>
        <translation>nenhum número lido</translation>
    </message>
    <message>
        <source>même numéro qu’un autre fichier</source>
        <extracomment>Words::numberTwice()</extracomment>
        <translation>mesmo número que outro arquivo</translation>
    </message>
    <message>
        <source>Progression</source>
        <extracomment>Words::progressLabel()</extracomment>
        <translation>Progresso</translation>
    </message>
    <message>
        <source>ComicInfo</source>
        <extracomment>Words::readHow() — How a whole card was read — « Complet » (its own JSON), « ComicInfo » (a ComicInfo.xml), « Nu » (nothing).
----------
Words::comicInfoLabel()</extracomment>
        <translation>ComicInfo</translation>
    </message>
    <message>
        <source>Aucun auteur ni dessinateur pour %1</source>
        <extracomment>Words::creditLacking() — « Aucun auteur ni dessinateur pour 41 tomes » — on a series some of whose volumes name nobody, neither a writer nor a drawer, neither they nor the series: one of the two is enough, and a name typed here releases them all. %1 is how many, with their word.</extracomment>
        <translation>Nenhum autor nem desenhista para %1</translation>
    </message>
    <message>
        <source>%1 (%2 à %3)</source>
        <extracomment>Words::chaptersSpan() — How many chapters a volume has, and the first and the last of them: « 12 (1 à 12) ». %1 is the count, %2 and %3 the first and the last chapter.</extracomment>
        <translation>%1 (%2 a %3)</translation>
    </message>
    <message>
        <source>sera retiré</source>
        <extracomment>Words::comicInfoRemoved()</extracomment>
        <translation>será removido</translation>
    </message>
    <message>
        <source>Ce fichier est le %1, pas le %2.</source>
        <extracomment>Words::fileIsAnotherVolume() — « Ce fichier est le tome 5, pas le tome 2. » and what goes under it.</extracomment>
        <translation>Este arquivo é o %1, não o %2.</translation>
    </message>
    <message>
        <source>Son ComicInfo et son nom le disent. Rien n’a été modifié.</source>
        <extracomment>Words::nothingWasModified()</extracomment>
        <translation>O ComicInfo e o nome dele dizem isso. Nada foi alterado.</translation>
    </message>
    <message>
        <source>Ce fichier dit appartenir à «&#xa0;%1&#xa0;».</source>
        <extracomment>Words::fileBelongsToAnotherSeries()</extracomment>
        <translation>Este arquivo diz pertencer a “%1”.</translation>
    </message>
    <message>
        <source>Ranger au %1</source>
        <extracomment>Words::filePutAtVolume() — The two ways out of a file that is another volume.</extracomment>
        <translation>Guardar no %1</translation>
    </message>
    <message>
        <source>Conseillé</source>
        <extracomment>Words::recommended()</extracomment>
        <translation>Recomendado</translation>
    </message>
    <message>
        <source>Le %1 n’existe pas&#xa0;: il est ajouté. Le %2 reste intact.</source>
        <extracomment>Words::volumeIsAdded()</extracomment>
        <translation>O %1 não existe: ele é adicionado. O %2 continua intacto.</translation>
    </message>
    <message>
        <source>Le %1 est remplacé. Le %2 reste intact.</source>
        <extracomment>Words::volumeIsReplaced()</extracomment>
        <translation>O %1 é substituído. O %2 continua intacto.</translation>
    </message>
    <message>
        <source>Remplacer quand même le %1</source>
        <extracomment>Words::replaceAnyway()</extracomment>
        <translation>Substituir o %1 mesmo assim</translation>
    </message>
    <message>
        <source>Les pages passent de %1 à %2.</source>
        <extracomment>Words::pagesGoFromToSentence()</extracomment>
        <translation>As páginas passam de %1 para %2.</translation>
    </message>
    <message>
        <source>Votre progression appartient au %1&#xa0;: elle ne bouge pas.</source>
        <extracomment>Words::progressStays() — « Votre progression appartient au tome 2 : elle ne bouge pas. » and the question put when the pages change by much.</extracomment>
        <translation>Seu progresso pertence ao %1: ele não muda.</translation>
    </message>
    <message>
        <source>Garder la progression</source>
        <extracomment>Words::keepProgress()</extracomment>
        <translation>Manter o progresso</translation>
    </message>
    <message>
        <source>La remettre à zéro</source>
        <extracomment>Words::resetProgress()</extracomment>
        <translation>Zerá-lo</translation>
    </message>
    <message>
        <source>Le %1 n’est pas dans l’apport.</source>
        <extracomment>Words::volumeNotInTheDrop() — A volume the drop does not bring: it stays.</extracomment>
        <translation>O %1 não está na importação.</translation>
    </message>
    <message>
        <source>Il reste dans la bibliothèque&#xa0;: une série ne perd jamais un tome sans que vous le demandiez.</source>
        <extracomment>Words::volumeStaysInTheLibrary()</extracomment>
        <translation>Ele continua na biblioteca: uma série nunca perde um volume sem você pedir.</translation>
    </message>
    <message numerus="yes">
        <source>%n info(s) modifiée(s)</source>
        <extracomment>Words::infosChanged() — « 4 infos modifiées » — over the sheet of the series aimed at. %n is how many pieces of information.</extracomment>
        <translation>
            <numerusform>%n info modificada</numerusform>
            <numerusform>%n infos modificadas</numerusform>
        </translation>
    </message>
    <message>
        <source>Les interrupteurs choisissent ce qui est appliqué.</source>
        <extracomment>Words::aimedFooter() — The footer, and « Appliquer 8 changements ».</extracomment>
        <translation>Os interruptores escolhem o que é aplicado.</translation>
    </message>
    <message numerus="yes">
        <source>Appliquer %n changement(s)</source>
        <extracomment>Words::applyChanges() — The button that applies what the switches chose: « Appliquer 4 changements ». %n is how many changes.</extracomment>
        <translation>
            <numerusform>Aplicar %n alteração</numerusform>
            <numerusform>Aplicar %n alterações</numerusform>
        </translation>
    </message>
    <message>
        <source>Un dossier de série</source>
        <extracomment>Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.</extracomment>
        <translation>Uma pasta de série</translation>
    </message>
    <message>
        <source>Un dossier d’univers</source>
        <extracomment>Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.</extracomment>
        <translation>Uma pasta de universo</translation>
    </message>
    <message>
        <source>Un dossier par édition</source>
        <extracomment>Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.</extracomment>
        <translation>Uma pasta por edição</translation>
    </message>
    <message>
        <source>Un fichier</source>
        <extracomment>Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.</extracomment>
        <translation>Um arquivo</translation>
    </message>
    <message>
        <source>Autre fichier</source>
        <extracomment>Words::anotherFile() — « Autre fichier » — back to the drop zone, aimed at the same place.</extracomment>
        <translation>Outro arquivo</translation>
    </message>
    <message>
        <source>Nouveau</source>
        <extracomment>Words::newValue() — « Nouveau » — the chip of the value the drop brings, beside « Garder ».</extracomment>
        <translation>Novo</translation>
    </message>
    <message>
        <source>Identiques · %1 · rien à faire</source>
        <extracomment>Words::identicalNothingToDo()</extracomment>
        <translation>Idênticos · %1 · nada a fazer</translation>
    </message>
    <message>
        <source>Remplacer un chapitre du %1</source>
        <extracomment>Words::replaceChapterTitle() — « Remplacer un chapitre du tome 2 » — over the frame of a chapter aimed at.</extracomment>
        <translation>Substituir um capítulo do %1</translation>
    </message>
    <message>
        <source>pages %1 à %2</source>
        <extracomment>Words::pagesRange() — « pages 63 à 121 » — pages counted from 1, as a reader counts them.</extracomment>
        <translation>páginas %1 a %2</translation>
    </message>
    <message>
        <source>pages %1 à %2 → %3 à %4</source>
        <extracomment>Words::pagesRangeChange() — « pages 63 à 121 → 63 à 124 ».</extracomment>
        <translation>páginas %1 a %2 → %3 a %4</translation>
    </message>
    <message>
        <source>Décalé de %1</source>
        <extracomment>Words::chapterShifted()</extracomment>
        <translation>Deslocado em %1</translation>
    </message>
    <message>
        <source>Même longueur</source>
        <extracomment>Words::spliceExtra() — « 3 pages en plus », « 2 pages en moins », « Même longueur ».</extracomment>
        <translation>Mesmo tamanho</translation>
    </message>
    <message numerus="yes">
        <source>%n page(s) en plus</source>
        <extracomment>Words::spliceExtra() — What replacing a chapter does to a volume&apos;s length: « 12 pages en plus ». %n is the number of pages.</extracomment>
        <translation>
            <numerusform>%n página a mais</numerusform>
            <numerusform>%n páginas a mais</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n page(s) en moins</source>
        <extracomment>Words::spliceExtra() — What replacing a chapter does to a volume&apos;s length: « 12 pages en moins ». %n is the number of pages.</extracomment>
        <translation>
            <numerusform>%n página a menos</numerusform>
            <numerusform>%n páginas a menos</numerusform>
        </translation>
    </message>
    <message>
        <source>Le %1 garde ses %2 pages.</source>
        <extracomment>Words::spliceVolumeNote() — « Le tome 2 passe de 188 à 191 pages ; les chapitres suivants sont décalés. »</extracomment>
        <translation>O %1 mantém suas %2 páginas.</translation>
    </message>
    <message>
        <source>Le %1 passe de %2 à %3 pages&#xa0;; les chapitres suivants sont décalés.</source>
        <extracomment>Words::spliceVolumeNote() — What replacing a chapter does to the volume when its page count changes: « Le tome 2 passe de 180 à 192 pages ; les chapitres suivants sont décalés. » %1 is the volume, %2 and %3 its page count before and after.</extracomment>
        <translation>O %1 passa de %2 para %3 páginas; os capítulos seguintes são deslocados.</translation>
    </message>
    <message>
        <source>Votre progression, page %1, reste dans le chapitre %2&#xa0;: elle est gardée.</source>
        <extracomment>Words::spliceProgressKept() — The reader&apos;s place survives the replacement of a chapter: « Votre progression, page 40, reste dans le chapitre 5 : elle est gardée. » %1 is the page, %2 the chapter.</extracomment>
        <translation>Seu progresso, página %1, continua no capítulo %2: ele é mantido.</translation>
    </message>
    <message>
        <source>Votre progression, page %1, est ramenée à la page %2.</source>
        <extracomment>Words::spliceProgressBrought() — « Votre progression, page 112, est ramenée à la page 124. »</extracomment>
        <translation>Seu progresso, página %1, volta para a página %2.</translation>
    </message>
    <message>
        <source>Source&#xa0;: %1</source>
        <extracomment>Words::spliceSource() — « Source : blue_period_t02_v2.cbz ».</extracomment>
        <translation>Fonte: %1</translation>
    </message>
    <message>
        <source>L’archive du %1 est réécrite une fois.</source>
        <extracomment>Words::spliceFooter() — « L’archive du tome 2 est réécrite une fois. »</extracomment>
        <translation>O arquivo compactado do %1 é reescrito uma vez.</translation>
    </message>
    <message>
        <source>Remplacer le chapitre</source>
        <extracomment>Words::replaceChapterLabel() — « Remplacer le chapitre ».</extracomment>
        <translation>Substituir o capítulo</translation>
    </message>
    <message>
        <source>à</source>
        <extracomment>Words::spliceToLabel() — The word between the two page numbers of a range, opposite « De »: « De 12 à 18 ».</extracomment>
        <translation>a</translation>
    </message>
    <message>
        <source>Actuel</source>
        <extracomment>Words::spliceCurrentSide()</extracomment>
        <translation>Atual</translation>
    </message>
    <message>
        <source>Source</source>
        <extracomment>Words::spliceSourceSide()</extracomment>
        <translation>Fonte</translation>
    </message>
    <message>
        <source>Réimporter l’univers «&#xa0;%1&#xa0;»…</source>
        <extracomment>Words::reimportUniverse() — « Réimporter l’univers « Dragon Ball »… » — the entry of a series header&apos;s menu.</extracomment>
        <translation>Reimportar o universo “%1”…</translation>
    </message>
    <message numerus="yes">
        <source>Univers&#xa0;· %n série(s) dans la bibliothèque&#xa0;· %1 dans l’apport</source>
        <extracomment>Words::universeSubtitle() — « Univers · 3 séries dans la bibliothèque · 4 dans l’apport ». %n is how many series the library holds of the universe, %1 how many the drop holds.</extracomment>
        <translation>
            <numerusform>Universo&#xa0;· %n série na biblioteca&#xa0;· %1 na importação</numerusform>
            <numerusform>Universo&#xa0;· %n séries na biblioteca&#xa0;· %1 na importação</numerusform>
        </translation>
    </message>
    <message>
        <source>à la racine</source>
        <extracomment>Words::moveDetail() — « à la racine, 18 → 20 tomes dans l’univers », or « dans « BD », … ».</extracomment>
        <translation>na raiz</translation>
    </message>
    <message>
        <source>dans «&#xa0;%1&#xa0;»</source>
        <translation>em “%1”</translation>
    </message>
    <message>
        <source>%1, %2 → %3 tomes dans l’univers</source>
        <extracomment>Words::moveDetail() — « à la racine, 18 → 20 tomes dans l’univers », or « dans « BD », … ».</extracomment>
        <translation>%1, %2 → %3 volumes no universo</translation>
    </message>
    <message numerus="yes">
        <source>nouvelle série&#xa0;· %n tome(s)</source>
        <extracomment>Words::newSeriesDetail() — « nouvelle série · 26 tomes ». %n is how many volumes.</extracomment>
        <translation>
            <numerusform>nova série&#xa0;· %n volume</numerusform>
            <numerusform>nova série&#xa0;· %n volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>absente de l’apport&#xa0;· %n tome(s)</source>
        <extracomment>Words::absentSeriesDetail() — « absente de l’apport · 3 tomes ». %n is how many volumes.</extracomment>
        <translation>
            <numerusform>ausente da importação&#xa0;· %n volume</numerusform>
            <numerusform>ausente da importação&#xa0;· %n volumes</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s) modifié(s)</source>
        <extracomment>Words::changedSeriesDetail() — A series of an universe drop whose volumes changed: « 3 tomes modifiés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n volume modificado</numerusform>
            <numerusform>%n volumes modificados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s) ajouté(s)</source>
        <extracomment>Words::changedSeriesDetail() — A series of an universe drop that gains volumes: « 2 tomes ajoutés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n volume adicionado</numerusform>
            <numerusform>%n volumes adicionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n tome(s) identique(s)</source>
        <extracomment>Words::identicalSeriesDetail() — A series of an universe drop whose volumes are all identical: « 12 tomes identiques ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n volume idêntico</numerusform>
            <numerusform>%n volumes idênticos</numerusform>
        </translation>
    </message>
    <message>
        <source>Déplacer</source>
        <extracomment>Words::seriesMoveChip()</extracomment>
        <translation>Mover</translation>
    </message>
    <message>
        <source>Existe déjà</source>
        <extracomment>Words::seriesExistsChip()</extracomment>
        <translation>Já existe</translation>
    </message>
    <message>
        <source>Aucune série n’est retirée de l’univers sans que vous le demandiez.</source>
        <extracomment>Words::universeRailNote()</extracomment>
        <translation>Nenhuma série é retirada do universo sem você pedir.</translation>
    </message>
    <message>
        <source>Les séries identiques ne sont ni lues ni renvoyées.</source>
        <extracomment>Words::universeFooter()</extracomment>
        <translation>As séries idênticas não são lidas nem reenviadas.</translation>
    </message>
    <message>
        <source>Univers + ordre nommé ajouté</source>
        <extracomment>Words::universeOrdersNote() — « Univers + ordre nommé ajouté ».</extracomment>
        <translation>Universo + ordem nomeada adicionados</translation>
    </message>
    <message>
        <source>Elle existe déjà, à la racine.</source>
        <extracomment>Words::existsAlreadyAt() — « Elle existe déjà, à la racine. » / « … dans « BD ». »</extracomment>
        <translation>Ela já existe, na raiz.</translation>
    </message>
    <message>
        <source>Elle existe déjà, dans «&#xa0;%1&#xa0;».</source>
        <translation>Ela já existe, em “%1”.</translation>
    </message>
    <message>
        <source>On la déplace dedans avec ses lectures, au lieu d’en créer une seconde.</source>
        <extracomment>Words::moveItWithReadings()</extracomment>
        <translation>Ela é movida para dentro, com suas leituras, em vez de criar uma segunda.</translation>
    </message>
    <message>
        <source>Déplacer dans l’univers</source>
        <extracomment>Words::moveIntoUniverse()</extracomment>
        <translation>Mover para o universo</translation>
    </message>
    <message numerus="yes">
        <source>%n tomes gardent leur progression</source>
        <extracomment>Words::moveKeepsDetail() — What moving a series into an universe does to its volumes: « 3 tomes gardent leur progression ; 1 est ajouté. » The first half is about the volumes the library already holds, the second about those the drop adds. French agrees the verb, so one volume and several are separate halves; the verb of each half is chosen by its own count.</extracomment>
        <translation>
            <numerusform>%n volume mantém seu progresso</numerusform>
            <numerusform>%n volumes mantêm seu progresso</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n tome garde sa progression</source>
        <extracomment>Words::moveKeepsDetail() — The first half when a single volume keeps its progress: « 1 tome garde sa progression ». %n is 1.</extracomment>
        <translation>
            <numerusform>%n volume mantém seu progresso</numerusform>
            <numerusform>%n volumes mantêm seu progresso</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n sont ajoutés</source>
        <extracomment>Words::moveKeepsDetail() — The second half when several volumes are added: « 3 sont ajoutés ». %n is the number.</extracomment>
        <translation>
            <numerusform>%n é adicionado</numerusform>
            <numerusform>%n são adicionados</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n est ajouté</source>
        <extracomment>Words::moveKeepsDetail() — The second half when a single volume is added: « 1 est ajouté ». %n is 1.</extracomment>
        <translation>
            <numerusform>%n é adicionado</numerusform>
            <numerusform>%n são adicionados</numerusform>
        </translation>
    </message>
    <message>
        <source>%1&#xa0;; %2.</source>
        <extracomment>Words::moveKeepsDetail() — The two halves of the sentence, joined: « 3 tomes gardent leur progression ; 1 est ajouté. » %1 is the first half, %2 the second.</extracomment>
        <translation>%1; %2.</translation>
    </message>
    <message>
        <source>Créer une seconde série</source>
        <extracomment>Words::createSecondSeries()</extracomment>
        <translation>Criar uma segunda série</translation>
    </message>
    <message>
        <source>L’existante ne bouge pas.</source>
        <extracomment>Words::existingStaysPut()</extracomment>
        <translation>A existente não muda.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est déjà dans la bibliothèque.</source>
        <extracomment>Words::alreadyInLibrary() — « « Blue Period » est déjà dans la bibliothèque. »</extracomment>
        <translation>“%1” já está na biblioteca.</translation>
    </message>
    <message>
        <source>Réimporter sur «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::reimportOnto() — « Réimporter sur « Blue Period » ».</extracomment>
        <translation>Reimportar sobre “%1”</translation>
    </message>
    <message>
        <source>Nouvelle édition de «&#xa0;%1&#xa0;»</source>
        <extracomment>Words::newEditionOf() — « Nouvelle édition de « Blue Period » » and what it does, beside « Réimporter sur… ».</extracomment>
        <translation>Nova edição de “%1”</translation>
    </message>
    <message>
        <source>Le dossier devient une édition de plus de la série, qui garde les siennes</source>
        <extracomment>Words::newEditionDetail()</extracomment>
        <translation>A pasta vira mais uma edição da série, que mantém as dela</translation>
    </message>
    <message>
        <source>Sera rangé sous %1</source>
        <extracomment>Words::filedUnder() — « Sera rangé sous Blue Period › Originale » — the folder as the server says it.</extracomment>
        <translation>Será guardado em %1</translation>
    </message>
    <message>
        <source>%1 tome → passe dans %2 et prend ce nom, lecture conservée</source>
        <extracomment>Words::reshelved() — « 42 tomes → passent dans Blue Period › Originale et prennent ce nom, lecture conservée ». %1 is how many volumes, %2 the edition they move into.</extracomment>
        <translation>%1 volume → passa para %2 e recebe este nome, leitura mantida</translation>
    </message>
    <message>
        <source>%1 tomes → passent dans %2 et prennent ce nom, lecture conservée</source>
        <translation>%1 volumes → passam para %2 e recebem este nome, leitura mantida</translation>
    </message>
    <message>
        <source>Deux fichiers prendraient le même nom&#xa0;: %1 et %2.</source>
        <extracomment>Words::namesMeet() — Two files of the import would end up with the same name once renamed. %1 and %2 are their names.</extracomment>
        <translation>Dois arquivos receberiam o mesmo nome: %1 e %2.</translation>
    </message>
    <message>
        <source>Un autre profil porte déjà ce nom.</source>
        <translation>Outro perfil já tem este nome.</translation>
    </message>
    <message>
        <source>Un autre profil porte déjà cette couleur.</source>
        <translation>Outro perfil já tem esta cor.</translation>
    </message>
    <message>
        <source>Cette couleur n’existe pas.</source>
        <translation>Esta cor não existe.</translation>
    </message>
    <message>
        <source>Un profil restreint a un âge de 3 à 17 ans.</source>
        <translation>Um perfil restrito tem idade de 3 a 17 anos.</translation>
    </message>
    <message>
        <source>Le profil principal ne peut être ni supprimé ni restreint.</source>
        <translation>O perfil principal não pode ser excluído nem restrito.</translation>
    </message>
    <message>
        <source>Il faut d’abord créer le code de la bibliothèque.</source>
        <translation>Primeiro é preciso criar o código da biblioteca.</translation>
    </message>
    <message>
        <source>Le code ne peut pas être retiré tant qu’un profil est restreint.</source>
        <translation>O código não pode ser removido enquanto houver um perfil restrito.</translation>
    </message>
    <message>
        <source>Le code fait de 4 à 8 caractères.</source>
        <translation>O código tem de 4 a 8 caracteres.</translation>
    </message>
    <message>
        <source>Le nom ne peut pas être vide.</source>
        <translation>O nome não pode ficar vazio.</translation>
    </message>
    <message>
        <source>Un nom fait 40 caractères au plus.</source>
        <translation>Um nome tem no máximo 40 caracteres.</translation>
    </message>
    <message>
        <source>Le mois de naissance s’écrit AAAA-MM, dans le passé, pour un âge de 3 à 30 ans.</source>
        <translation>O mês de nascimento se escreve AAAA-MM, no passado, para uma idade de 3 a 30 anos.</translation>
    </message>
    <message>
        <source>Ce profil n’existe pas.</source>
        <translation>Este perfil não existe.</translation>
    </message>
    <message>
        <source>Cet appareil n’existe pas.</source>
        <translation>Este dispositivo não existe.</translation>
    </message>
    <message>
        <source>Le code se saisit deux fois.</source>
        <translation>O código é digitado duas vezes.</translation>
    </message>
    <message>
        <source>Les deux codes ne sont pas identiques.</source>
        <translation>Os dois códigos não são iguais.</translation>
    </message>
    <message>
        <source>Un profil restreint n’ajoute aucun profil.</source>
        <translation>Um perfil restrito não adiciona perfis.</translation>
    </message>
    <message>
        <source>Seul le profil principal peut restreindre un profil.</source>
        <translation>Somente o perfil principal pode restringir um perfil.</translation>
    </message>
    <message>
        <source>Seul le profil principal peut faire garder un profil restreint à un appareil.</source>
        <translation>Somente o perfil principal pode fazer um dispositivo manter um perfil restrito.</translation>
    </message>
    <message>
        <source>Un profil ne change que son propre nom et sa propre couleur.</source>
        <translation>Um perfil só altera o próprio nome e a própria cor.</translation>
    </message>
    <message>
        <source>Seul le profil principal peut faire cela.</source>
        <translation>Somente o perfil principal pode fazer isso.</translation>
    </message>
    <message>
        <source>Il n’y a pas de bibliothèque perso.</source>
        <translation>Não há biblioteca pessoal.</translation>
    </message>
    <message>
        <source>Vous n’avez pas de bibliothèque perso.</source>
        <translation>Você não tem biblioteca pessoal.</translation>
    </message>
    <message>
        <source>Cette bibliothèque perso n’existe pas.</source>
        <translation>Esta biblioteca pessoal não existe.</translation>
    </message>
    <message>
        <source>Cette bibliothèque n’est pas la vôtre.</source>
        <translation>Esta biblioteca não é sua.</translation>
    </message>
    <message>
        <source>La bibliothèque perso est verrouillée.</source>
        <translation>A biblioteca pessoal está bloqueada.</translation>
    </message>
    <message>
        <source>Ce n’est pas une clé de récupération.</source>
        <translation>Esta não é uma chave de recuperação.</translation>
    </message>
    <message>
        <source>Une couverture est une image JPEG, PNG ou WebP.</source>
        <translation>Uma capa é uma imagem JPEG, PNG ou WebP.</translation>
    </message>
    <message>
        <source>L’image ne peut pas être lue.</source>
        <translation>A imagem não pode ser lida.</translation>
    </message>
    <message>
        <source>L’image est vide.</source>
        <translation>A imagem está vazia.</translation>
    </message>
    <message>
        <source>L’image est trop grande pour une couverture.</source>
        <translation>A imagem é grande demais para uma capa.</translation>
    </message>
    <message>
        <source>Une image placée à côté de ce fichier la couvre déjà&#xa0;: retirez-la d’abord.</source>
        <translation>Uma imagem colocada ao lado deste arquivo já o cobre: remova-a primeiro.</translation>
    </message>
    <message>
        <source>Identifiant invalide.</source>
        <translation>Identificador inválido.</translation>
    </message>
    <message>
        <source>Le dossier de dépôt local n’est pas configuré.</source>
        <translation>A pasta de depósito local não está configurada.</translation>
    </message>
    <message>
        <source>Cet import a été ouvert par un ancien serveur, qui gardait ses fichiers ailleurs&#xa0;: abandonnez-le et importez de nouveau.</source>
        <translation>Esta importação foi aberta por um servidor anterior, que guardava seus arquivos em outro lugar: abandone-a e importe novamente.</translation>
    </message>
    <message>
        <source>%1 imports sont déjà ouverts&#xa0;: terminez-en ou abandonnez-en avant d’en ouvrir un autre.</source>
        <extracomment>Words::serverSaid() — The server refuses to open another import: %1 are already open, the most it keeps.</extracomment>
        <translation>Já há %1 importações abertas: conclua ou abandone algumas antes de abrir outra.</translation>
    </message>
    <message numerus="yes">
        <source>Supprimer %n série(s)&#xa0;?</source>
        <extracomment>Words::eraseSeveralSeriesQuestion() — « Supprimer 3 séries ? » — the question a deletion asks of a selection of editions: %n is how many are picked.</extracomment>
        <translation>
            <numerusform>Excluir %n série?</numerusform>
            <numerusform>Excluir %n séries?</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Supprimer %n chapitre(s)&#xa0;?</source>
        <extracomment>Words::eraseSeveralEntriesQuestion() — « Supprimer 3 chapitres ? » — the question a deletion asks of several chapters picked together: %n is how many.</extracomment>
        <translation>
            <numerusform>Excluir %n capítulo?</numerusform>
            <numerusform>Excluir %n capítulos?</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Supprimer %n album(s)&#xa0;?</source>
        <extracomment>Words::eraseSeveralEntriesQuestion() — « Supprimer 3 albums ? » — the question a deletion asks of several albums of a BD picked together: %n is how many.</extracomment>
        <translation>
            <numerusform>Excluir %n álbum?</numerusform>
            <numerusform>Excluir %n álbuns?</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Supprimer %n élément(s)&#xa0;?</source>
        <extracomment>Words::eraseSeveralEntriesQuestion() — « Supprimer 3 éléments ? » — the question a deletion asks of several files that are neither volumes nor chapters: %n is how many.</extracomment>
        <translation>
            <numerusform>Excluir %n item?</numerusform>
            <numerusform>Excluir %n itens?</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>Supprimer %n tome(s)&#xa0;?</source>
        <extracomment>Words::eraseSeveralEntriesQuestion() — « Supprimer 3 tomes ? » — the question a deletion asks of several volumes picked together: %n is how many.</extracomment>
        <translation>
            <numerusform>Excluir %n volume?</numerusform>
            <numerusform>Excluir %n volumes?</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n fichier(s).</source>
        <extracomment>Words::whatSeveralTake() — « 61 fichiers. » — the same when the weight is not known: %n is how many files.</extracomment>
        <translation>
            <numerusform>%n arquivo.</numerusform>
            <numerusform>%n arquivos.</numerusform>
        </translation>
    </message>
    <message>
        <source>Supprimer…</source>
        <extracomment>Words::eraseSelection() — « Supprimer… » — the word of the selection bar&apos;s button that asks to delete what is picked.</extracomment>
        <translation>Excluir…</translation>
    </message>
    <message>
        <source>Le serveur a répondu %1.</source>
        <extracomment>Words::serverAnswered() — « Le serveur a répondu 500. », when the server sent no sentence.</extracomment>
        <translation>O servidor respondeu %1.</translation>
    </message>
    <message>
        <source>Le serveur a répondu %1&#xa0;: %2</source>
        <extracomment>Words::serverAnswered() — « Le serveur a répondu 400 : &lt;sa phrase&gt; » — a sentence the table above does not know is shown as the server wrote it, after the number.</extracomment>
        <translation>O servidor respondeu %1: %2</translation>
    </message>
    <message>
        <source>La cible n’est pas dans cette bibliothèque.</source>
        <translation>O destino não está nesta biblioteca.</translation>
    </message>
    <message>
        <source>La cible est la bibliothèque elle-même.</source>
        <translation>O destino é a própria biblioteca.</translation>
    </message>
    <message>
        <source>Une analyse est en cours&#xa0;: la bibliothèque s’ouvrira quand elle sera terminée.</source>
        <translation>Uma varredura está em andamento: a biblioteca abrirá quando terminar.</translation>
    </message>
    <message>
        <source>La bibliothèque commune s’ouvre&#xa0;: réessayez dans un instant.</source>
        <translation>A biblioteca comum está abrindo: tente novamente em instantes.</translation>
    </message>
    <message>
        <source>Ce code de liaison est inconnu.</source>
        <translation>Este código de vínculo é desconhecido.</translation>
    </message>
    <message>
        <source>Un autre fichier de cette édition porte déjà ce numéro.</source>
        <translation>Outro arquivo desta edição já tem esse número.</translation>
    </message>
    <message>
        <source>Ce tome ne peut pas recevoir cette couverture&#xa0;: ses pages ne se liraient plus dans l’ordre.</source>
        <translation>Este volume não pode receber essa capa: suas páginas não seriam mais lidas em ordem.</translation>
    </message>
    <message>
        <source>Ce tome n’a aucune page.</source>
        <translation>Este volume não tem páginas.</translation>
    </message>
    <message>
        <source>Cette édition n’a pas de dossier à elle, donc pas de description à elle&#xa0;: c’est celle de la série qui s’affiche.</source>
        <translation>Esta edição não tem pasta própria, então não tem descrição própria: a da série é a exibida.</translation>
    </message>
    <message>
        <source>Cette édition n’a pas de dossier à elle, donc pas de nom à garder&#xa0;: donnez-lui-en un en rangeant ses tomes dans un dossier qui contient un edition.json.</source>
        <translation>Esta edição não tem pasta própria, então não há nome a guardar: dê-lhe um colocando seus volumes em uma pasta que contenha um edition.json.</translation>
    </message>
    <message>
        <source>Choisissez d’abord un profil.</source>
        <translation>Escolha um perfil primeiro.</translation>
    </message>
    <message>
        <source>Erreur interne du serveur.</source>
        <translation>Erro interno do servidor.</translation>
    </message>
    <message>
        <source>Le fichier de ce tome n’est plus là.</source>
        <translation>O arquivo deste volume não está mais lá.</translation>
    </message>
    <message>
        <source>Ce tome n’existe pas.</source>
        <translation>Este volume não existe.</translation>
    </message>
    <message>
        <source>Ce fichier n’existe pas.</source>
        <translation>Este arquivo não existe.</translation>
    </message>
    <message>
        <source>Cette clé n’existe pas.</source>
        <translation>Esta chave não existe.</translation>
    </message>
    <message>
        <source>Cette page n’existe pas.</source>
        <translation>Esta página não existe.</translation>
    </message>
    <message>
        <source>Une série ne peut pas être déplacée dans un dossier qui se trouve à l’intérieur d’elle-même.</source>
        <translation>Uma série não pode ser movida para uma pasta que está dentro dela mesma.</translation>
    </message>
    <message>
        <source>Le chapitre visé n’est pas dans ce tome.</source>
        <translation>O capítulo escolhido não está neste volume.</translation>
    </message>
    <message>
        <source>Le chapitre visé n’indique pas à quelle page il commence.</source>
        <translation>O capítulo escolhido não diz em que página começa.</translation>
    </message>
    <message>
        <source>«&#xa0;%1&#xa0;» est déjà là&#xa0;: renommez d’abord l’un des deux.</source>
        <translation>“%1” já existe: renomeie um dos dois primeiro.</translation>
    </message>
    <message>
        <source>Ce fichier dépasse la limite de %1 Mo.</source>
        <translation>Este arquivo excede o limite de %1 MB.</translation>
    </message>
    <message>
        <source>%1 dépasse ce que ce serveur accepte en un seul envoi.</source>
        <translation>%1 é maior do que este servidor aceita em um único envio.</translation>
    </message>
    <message>
        <source>L’image dépasse %1 Mo.</source>
        <translation>A imagem excede %1 MB.</translation>
    </message>
    <message>
        <source>Cette clé n’a pas le droit «&#xa0;%1&#xa0;».</source>
        <translation>Esta chave não tem o direito “%1”.</translation>
    </message>
    <message>
        <source>Cette série n’a pas de tome %1.</source>
        <translation>Esta série não tem o volume %1.</translation>
    </message>
    <message>
        <source>Trop d’essais ratés&#xa0;: réessayez plus tard.</source>
        <translation>Muitas tentativas erradas: tente novamente mais tarde.</translation>
    </message>
    <message>
        <source>Une édition n’a pas de nom, ou en a un déjà pris&#xa0;: rien n’a été installé (%1).</source>
        <translation>Uma edição não tem nome ou tem um já usado: nada foi instalado (%1).</translation>
    </message>
    <message>
        <source>Le dossier d’une édition existe déjà&#xa0;: rien n’a été installé (%1).</source>
        <translation>A pasta de uma edição já existe: nada foi instalado (%1).</translation>
    </message>
    <message>
        <source>oui</source>
        <extracomment>Words::yes() — « oui » — a yes-or-no value of a declaration, said in the middle of a line, in lower case.</extracomment>
        <translation>sim</translation>
    </message>
    <message>
        <source>non</source>
        <extracomment>Words::no() — « non » — a yes-or-no value of a declaration, said in the middle of a line, in lower case.</extracomment>
        <translation>não</translation>
    </message>
</context>
</TS>

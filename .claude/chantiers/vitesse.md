# Chantier : vitesse du jeu (palier turbo, retours a x1)

## 2026-12-02 — Demande de l'auteur

Créer une vitesse plus rapide que la vitesse maximale actuelle, et retirer les
déclencheurs qui ramènent le jeu à x1. La pause volontaire du joueur reste
intacte. Pas une touche de débogage (F3-F10 exclues).

DLL-BigMap : la « x12 » du simulateur n'est pas du code du mod, c'est la touche
3 des raccourcis de l'auteur (`keybindings.settings`), donc un palier du jeu ;
le simulateur réappuyait parce que le jeu repassait en x1 à 18 h (cf.
`docs\chantiers\big_map_simulateur.md`). Rien d'autre à reprendre.

## Décompilés (exe Epic, Ghidra)

- **Paliers** : `FrostpunkGameConfig` (base `0x2C38DE0`, réflexion
  `FUN_1412af2b0`) `+0x204` « Game speeds » = `float[3]` indexé par
  `eGameSpeed` (Normal, Fast, Very fast) → table **`DAT_142c38fe4`**.
- **Vitesse en vigueur** = multiplicateur du minuteur de jeu
  `*(DAT_142c30130) + 0xD0` (float). `FUN_14100ef20(minuteur, v)` l'écrit.
  Autres minuteurs : `DAT_142c30138` (temps de jeu, pauses de séquence et de
  carte), `DAT_142c30140`, `DAT_142c30148` (recopie, `FUN_141738320`).
- **`FrostpunkTimeSystem`** = `*(DAT_142c32a40)` : `+0xE0` pause du joueur
  (`UserPause`), `+0x68` événement « vitesse changée » `(pause, palier)`
  (`FUN_14126c680`, écouté par le HUD), `+0xE8` file des rappels planifiés.
- `FUN_14126eb00(ts, i)` = **choisir le palier i** (si multiplicateur ≠
  `table[i]` : écrit `table[i]` + événement). `FUN_14126b310` = palier
  courant (−1 si le multiplicateur n'est pas dans la table).
  `FUN_14126eb60(ts, pause, forcer)` = pause du joueur.
- **Touches** : `FUN_141b63e60(self, touche)` (switch 0xC..0x22) : 0xC pause,
  **0xD Increase**, 0xE Decrease, 0xF / 0x10 / 0x11 = paliers 0 / 1 / 2 (puis
  reprise). Increase à Very fast : rien. Libellés : « Time - Increase game
  speed », « Decrease », « Normal », « Fast », « Very fast game speed ».
- **Boutons du HUD** : `FUN_141bcced0` : palier = bouton `+0x18` (−1 =
  pause) → `FUN_14126eb00` puis `FUN_14126eb60`, puis `FUN_141bcd550`
  (surbrillance).
- **Débogage** : `FrostpunkDebugConfig` (réflexion `FUN_14128e4a0`, instance
  `0x142C34320`) : `+0xA1` « Game speed reset allowed » (`DAT_142c343c1`),
  `+0xA2` « Pause game on dilemma panel », `+0xA6` « Pause game in world map
  view » (`DAT_142c343c6`), `+0xD3` « Debud speed enabled » (`DAT_142c343f3` :
  Increase / Decrease ×3 / ÷3, borne `DAT_14228d3fc` = 1000).

### Retours forcés à x1

`FUN_14126e990(ts)` : si `DAT_142c343c1` et multiplicateur ≠ `table[0]` →
palier 0 + événement. Appelants :

| Appelant | Déclencheur (texte du journal du jeu) |
|---|---|
| `FUN_14126d020` (tick du temps) | « Night changed to Day » (début / fin de journée) |
| `FUN_14126d800` | « Weather changed to {0} » — météos dont « Reset game speed on weather start » (`+0x40` de l'entrée météo, réflexion `FUN_1413f6dc0`) : tempête, vagues de froid |
| `FUN_14126d950` cas 2 | « World map closed » |
| `FUN_141c19460` (déjà hooké par evenements.cpp) | « Dilemma tracker displayed » (bulle) |

Même code en double : `FUN_14126d710` (événement de recherche, état 1 :
« Technology researched »), `FUN_14126d780` (« Research place activated for
first time »).

`FUN_14126d630(ts, ?, état)` : séquence. État 0 : `SequencePause` sur le
minuteur de temps et **multiplicateur = 1.0** (`DAT_14228d310`), jamais
rétabli à l'état 1.

Non touchés : fin de partie (`FUN_141301880` état 4 : x1 + `GameOverPause`),
`FUN_14186a500` (cas spécial, lève des drapeaux de débogage). Aucun autre
appelant de `FUN_14100ef20` ni de `FUN_14126eb00`. Les **pauses** du jeu
(carte du monde, panneau de dilemme, séquences) ne sont pas des retours à x1
et restent.

## Code (`vitesse.h/.cpp`, 2026-12-02)

- **Turbo** : le palier Very fast est **remplacé sur place** dans la table
  (`table[2] = Very fast × facteur`, plafond 1000) tant que le turbo est
  actif : le palier courant reste 2 pour tout le jeu (HUD, touches, neige
  `FUN_1412798b0` qui lit `table[i]`), Decrease mène à Fast par le chemin
  normal.
  - Entrée / sortie : **redemander Very fast quand on y est déjà**, jeu en
    marche (bouton du HUD ou touche Very fast) ; **Increase à Very fast**.
    Normal, Fast ou Decrease en sortent (table rétablie). En pause, le bouton
    Very fast ne fait que reprendre (pas de bascule).
  - Facteur : **×2 de Very fast** par défaut (`TURBO_FACTEUR_DEFAUT`), ou le
    nombre écrit dans `<jeu>\mods\vitesse_turbo.txt` (1 < f ≤ 100).
  - Table réécrite par le jeu pendant le turbo (config relue) : turbo oublié.
- **Retours à x1** : hooks de `FUN_14126e990`, `FUN_14126d710`,
  `FUN_14126d780` sans appel de l'original (journal `[VITESSE] retour a x1 …
  neutralise`). Séquence : x1 gardé pendant la cinématique, multiplicateur
  d'avant repris à la fin (`[VITESSE] fin de sequence`).
- Journaux : `[VITESSE] paliers du jeu : Normal … Fast … Very fast …` (1er
  choix de palier), `TURBO`, `retour a Very fast`, `turbo quitte`.
- Steam : 6 fonctions appariées par motif d'octets masqué (uniques dans les
  deux exes, script `vitesse_motifs.py` du scratchpad, stdlib seule : pefile
  et capstone absents du Python installé) ; table `0x2C38FE4` → `0x2B95B74`
  (relue dans les fonctions appariées, même décalage que la config voisine).

État : compilé, déployé sur Steam le 2026-12-02. **Non testé en jeu.**

## 2026-12-02 — 1er essai de l'auteur, 4e bouton

Journal (Steam) : hooks OK ; **paliers du jeu Normal 1, Fast 3, Very fast
12** ; la double pression basculait bien (`TURBO : multiplicateur 24.00` /
`retour a Very fast`), mais l'auteur ne l'a pas perçu (« appuyer 2 fois ne
marche pas ») et demande **un 4e bouton à droite de Very fast**.

Décompilés :
- `FUN_141bcc8f0` = init du panneau du temps du HUD (vtable `0x144434dd8`) :
  `FUN_141a324b0(racine, nom, panneau, FUN_141bcced0, palier)` trouve le
  bouton par nom et branche le rappel avec le palier en donnée (lu en
  `+0x18` par le rappel). Poignées : `BUTTON_PAUSE` `+0xD0` (−1),
  `PAUSE_BUTTON_FROZEN` `+0xD8`, `BUTTON_NORMAL` `+0xE0`, `BUTTON_FAST`
  `+0xE8`, `BUTTON_VERYFAST` `+0xF0`, `TIME_OF_DAY` `+0xF8`, `TIME_PROGRESS`
  `+0x100`, `TEXT_TIME` `+0x108`, `TEXT_WORKTIME` `+0x110`. Mêmes champs sur
  Steam (écritures `mov [rbx+off]` comparées).
- `FUN_141bcd550(panneau, pause, palier)` : bouton pause, puis boucle sur les
  3 boutons (sélectionné = hors pause et indice == palier). Appelée par le
  rappel de clic et par `0x141bcd030` (écouteur de l'événement « vitesse
  changée »).
- `FUN_14105a8f0(el, sél, animé, 0xFFFF, 0xFFFF)` : état sélectionné
  (`+0x270` bit 6, bit 9 requis).

Code :
- **Double pression retirée** : tout choix de vitesse (bouton, touche,
  Decrease) sort du turbo. Turbo = 4e bouton ou Increase à Very fast.
- Hook de `FUN_141bcc8f0` : copie de `BUTTON_VERYFAST` **avec son
  animateur** (sans lui, copie invisible : historique, 4e test) dans un
  conteneur vide décalé de `VERYFAST − FAST` (l'animateur impose la position
  de Very fast), teinte orange (`TEINTE_TURBO`), clic → `ActiverTurbo` +
  reprise (`FUN_14126eb60(ts, 0, 0)`). Outils exportés par
  `historique_ap` : `HudCopierBoutonDecale`, `HudBrancherClic`, poignées,
  `HudPoserCouleur`, `HudDecrireArbre` (structure de la copie au journal
  `[HIST]`, une fois, pour régler l'aspect).
- Hook de `FUN_141bcd550` : après l'original, turbo actif hors pause →
  Very fast désélectionné, copie sélectionnée ; sinon copie désélectionnée.
- Steam : `0x1BCC8F0` → `0x1A6D630`, `0x1BCD550` → `0x1A6E290`,
  `0x105A8F0` → `0xEF52B0`, `0x126EB60` → `0x1107F70` (motifs uniques, même
  décalage que les voisines déjà portées).

**Décision de l'auteur (2026-12-02)** : « x4 doit donner x72 » → le 4e
bouton = **x72** (`TURBO_FACTEUR_DEFAUT` = 6, Very fast 12 × 6) ; toujours
modifiable par `mods\vitesse_turbo.txt`.

## 2026-12-02 — 2e essai : bouton qui marche, mal placé

Capture de l'auteur : turbo fonctionnel, teinte orange visible, mais le
bouton est sous « WORK TIME » / l'heure (≈ +157 px à droite et +12 px plus
bas que Very fast). Écran : pause 572, Normal 607, Fast 643, Very fast 678
(pas ≈ 35,5 px = 27 unités locales), « WORK TIME » commence à ≈ 709 px.
Journal : FAST (64, 10), VERYFAST (91, 10), copie (105, 11) dans son
conteneur, décalage demandé (28, 0). Lecture : le parent des boutons range
ses enfants (rangée automatique, `UILayout` probable) → le conteneur a pris
la case suivante (~118) et la copie s'y est décalée de sa propre position.

Correctif (non testé) :
- `HudCopierBoutonDecale(modele, parent, x, y)` : parent au choix ;
  conteneur posé dans le premier ancêtre hors rangée (au moins le
  grand-parent ; on remonte tant que la classe contient « Layout »), cible
  = position du parent de Very fast dans cet ancêtre + Very fast + un pas.
- `RecalerBoutonTurbo` (à la pose et à chaque image, `VitessePompe` dans
  `PompesDuJeu`) : conteneur = cible − position locale de la copie.
- Place libérée : `TEXT_TIME` (`+0x108`) et `TEXT_WORKTIME` (`+0x110`)
  décalés d'un pas vers la droite (une fois par élément). L'auteur accepte
  aussi de réduire l'écart entre les boutons si nécessaire.
- Journal : chaîne des parents de `BUTTON_VERYFAST` (nom, classe, position),
  cible, textes décalés.

## 2026-12-02 — 3e essai : bon cran, mais par-dessus « WORK TIME »

Capture : le turbo est bien juste à droite de Very fast, mais chevauche le
début de « WORK TIME ». Les textes n'ont pas bougé : journal `texte heure
decale : 140.0 -> 167.5`, `WORK TIME 10.0 -> 37.5`, sans effet visible (le jeu
repose leur position). Chaîne des parents : `BUTTON_VERYFAST` UIButton (91.2,
10) → **`GameSpeedPanel` UILayout** (44, 20) → `EXT_TIME_PANEL` UIElement (84,
−103). Demande de l'auteur : réduire l'écart entre les boutons.

Décompilés `UILayout` (élément ; recette `UILayoutRecipe`, réflexion
`FUN_141111850`, mêmes noms à `+0x200..+0x230`) : tâche de mise en page
`FUN_1411fd800(el)` → `FUN_1411fd640` → `FUN_1411fe180` → selon le type
(`+0x298`) et l'orientation (`+0x29C`) : `FUN_1411febe0` (vertical),
**`FUN_1411fe8b0` (horizontal : x += largeur + `*(el +0x290)`)**,
`FUN_1411fe630`. Champs : Padding `+0x280..+0x28C`, **Cell margin
Horizontal `+0x290`**, Vertical `+0x294`, alignement `+0x2A0`. Enfants de la
rangée parcourus en `+0x158` / suivant `+0x178`.

Correctif (non testé) : décalage des textes retiré ; `ResserrerBoutons` :
`GameSpeedPanel +0x290` ramené à **2** (`MARGE_BOUTONS` ; garde-fou : valeur
lue entre 0 et 40, journal `ecart des boutons de vitesse : a -> 2`) puis
`HudRelayout` ; la cible du turbo suit à chaque image les positions
courantes de FAST et VERYFAST (Very fast + leur nouveau pas). Estimation :
pas 27,5 → ~20 unités (≈ 26 px), le turbo finit ~7 px avant « WORK TIME ».

## 2026-12-02 — 4e essai : bouton VALIDÉ, x96

L'auteur : « le bouton est bien placé maintenant » → **4e bouton validé**
(position, écart réduit à 2, clic, turbo). Nouvelle décision : **x96**
(`TURBO_FACTEUR_DEFAUT` = 8, Very fast 12 × 8), compilé et déployé.

À voir en jeu : position et aspect du 4e bouton (teinte appliquée ou
écrasée par l'animateur), surbrillance, clic.

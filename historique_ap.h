// historique_ap.h
// ---------------------------------------------------------------------------
// Historique de la session Archipelago en jeu (.claude/chantiers/historique.md) :
// un bouton dans le HUD ouvre un panneau dedie (clone d'elements du jeu) qui
// liste les items recus et les checks envoyes de la session (graine + slot).
//
// Etape 1 (2026-11-21) : RELEVE seulement. Le hook de la creation de l'ecran
// principal (FUN_14196b2d0, FrostpunkUIGameplayController, "UI/MainScreen")
// garde la racine FRAME du HUD ; 5 s plus tard, sur le thread du jeu
// (HistoriquePompe), le journal [HIST] decrit l'arbre du HUD et les recettes
// des panneaux a defilement candidats, pour choisir les modeles a cloner.
// ---------------------------------------------------------------------------
#pragma once
#include <cstdint>

void InstallHistoriqueAP(uintptr_t modBase);
// Thread du jeu (hook du setter de ressources, avec les autres pompes).
void HistoriquePompe();
// Un noeud de l'arbre des technos vient d'etre construit (hook de
// IconSubManager.cpp, thread de l'interface) : anneau de la legende de
// l'arbre, copie d'un vrai noeud (les pompes ne tournent pas en pause).
void HistoriqueNoeudTechnoConstruit();
// Le livre des lois vient d'etre construit (hook de FUN_141bbc320, lois_ap.cpp,
// thread de l'interface ; 'livre' = le panneau) : legende du livre, a gauche
// de CUSTOM_CLOSE_BUTTON, une fois par panneau.
void HistoriqueLivreConstruit(uintptr_t livre);

// Outils d'interface pour d'autres modules (vitesse.cpp, 2026-12-02), thread
// du jeu. HudCopierBoutonDecale : copie d'un bouton du HUD (animateur garde)
// dans un conteneur vide place en (dx, dy) dans 'parent' (0 : parent du
// modele). L'animateur impose a la copie la position locale du modele.
uintptr_t HudCopierBoutonDecale(uintptr_t modele, uintptr_t parent, float dx, float dy);
bool      HudBrancherClic(uintptr_t bouton, void (*fn)(uintptr_t, uintptr_t, uintptr_t, uintptr_t));
uintptr_t HudPrendrePoignee(uintptr_t obj);
uintptr_t HudObjetDePoignee(uintptr_t poignee);
void      HudLacherPoignee(uintptr_t& poignee);
void      HudPoserCouleur(uintptr_t el, const float* rgba);
void      HudPoserTextes(uintptr_t el, const wchar_t* texte);
void      HudPlacer(uintptr_t el, float x, float y);    // translation locale
void      HudRelayout(uintptr_t layout);                // remise en page d'un UILayout (differee)
void      HudDecrireArbre(uintptr_t el, int profMax);   // journal [HIST]

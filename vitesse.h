// vitesse.h
// ---------------------------------------------------------------------------
// Vitesse du jeu (2026-12-02, demande de l'auteur) :
//  - palier TURBO au-dessus de Very fast : 4e bouton du HUD, a droite de
//    Very fast (copie orange de BUTTON_VERYFAST), ou la touche "Increase game
//    speed" a Very fast. Tout autre choix de vitesse (bouton, touche,
//    "Decrease") en sort. Facteur : TURBO_FACTEUR_DEFAUT (8 : x96) x Very fast, ou la
//    valeur de <jeu>\mods\vitesse_turbo.txt (un nombre) ;
//  - retours forces a x1 du jeu neutralises (debut de journee, meteo /
//    tempete, fermeture de la carte du monde, bulle de dilemme affichee,
//    techno recherchee, 1re activation d'un lieu de recherche) ; apres une
//    sequence (cinematique, forcee a x1 par le jeu), vitesse d'avant reprise.
// La pause du joueur et les pauses du jeu ne sont pas touchees.
// Detail : .claude/chantiers/vitesse.md.
// ---------------------------------------------------------------------------
#pragma once
#include <cstdint>

void InstallHooksVitesse(uintptr_t modBase);
// Pompe d'image (PompesDuJeu) : recale le 4e bouton du HUD.
void VitessePompe();

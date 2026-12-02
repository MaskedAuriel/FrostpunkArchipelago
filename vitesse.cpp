// vitesse.cpp
// ---------------------------------------------------------------------------
// Vitesse du jeu : palier turbo et retours forces a x1 neutralises
// (2026-12-02, demande de l'auteur). Voir vitesse.h et
// .claude/chantiers/vitesse.md.
//
// Decompiles du 2026-12-02 (exe Epic, adresses Ghidra) :
//  - Vitesse = multiplicateur du minuteur de jeu : *(DAT_142c30130) + 0xD0
//    (float ; FUN_14100ef20(minuteur, v) l'ecrit). Paliers : table de 3
//    floats DAT_142c38fe4 = FrostpunkGameConfig (base + 0x2C38DE0) +0x204
//    "Game speeds" (eGameSpeed : Normal, Fast, Very fast).
//  - FrostpunkTimeSystem = *(DAT_142c32a40) : +0xE0 pause du joueur
//    (UserPause), +0x68 evenement "vitesse changee" (pause, indice du palier ;
//    FUN_14126c680) ecoute par le HUD.
//  - FUN_14126eb00(ts, i) = choisir le palier i : si multiplicateur !=
//    table[i] -> multiplicateur = table[i] + evenement. Appelants : touches
//    (FUN_141b63e60, cas 0xD Increase, 0xE Decrease, 0xF/0x10/0x11 =
//    paliers 0/1/2, 0xC pause) et boutons du HUD (FUN_141bcced0, palier
//    = bouton +0x18, -1 = pause). FUN_14126b310 = palier courant (-1 si le
//    multiplicateur n'est pas dans la table). "Increase" a Very fast : rien.
//  - Retours a x1 (FUN_14126e990 : si FrostpunkDebugConfig "Game speed reset
//    allowed" (DAT_142c343c1) et multiplicateur != table[0] -> palier 0) :
//    appele par FUN_14126d020 "Night changed to Day", FUN_14126d800 "Weather
//    changed to {0}" (meteo dont "Reset game speed on weather start"),
//    FUN_14126d950 cas 2 "World map closed", FUN_141c19460 "Dilemma tracker
//    displayed". Meme code en double dans FUN_14126d710 (evenement de
//    recherche, etat 1 : "Technology researched") et FUN_14126d780 ("Research
//    place activated for first time").
//  - FUN_14126d630(ts, ?, etat) : sequence (cinematique). Etat 0 = debut :
//    pause "SequencePause" du minuteur de temps + multiplicateur = 1.0
//    (DAT_14228d310), jamais remis a la fin (etat 1).
//  - Non touches : fin de partie (FUN_141301880, etat 4 : x1 + GameOverPause),
//    FUN_14186a500 (cas special qui leve des drapeaux de debogage), minuteur
//    secondaire DAT_142c30148 (FUN_141738320, recopie du multiplicateur).
//  - Debogage "Debud speed enabled" (DAT_142c343f3) : Increase / Decrease
//    x3 / /3, borne haute 1000 (DAT_14228d3fc) -> plafond du turbo.
//
// Choix (2026-12-02) : le turbo REMPLACE table[2] (Very fast) par
// Very fast x facteur le temps qu'il est actif. Ainsi le palier courant reste
// 2 pour tout le jeu (HUD, touches, neige FUN_1412798b0 qui lit table[i]) ;
// Decrease depuis le turbo -> Fast par le chemin normal.
//
// 4e bouton (2026-12-02, 2e demande de l'auteur : la double pression sur Very
// fast ne se voyait pas, le journal montrait pourtant TURBO x24) :
//  - FUN_141bcc8f0 = init du panneau du temps du HUD : boutons trouves par
//    nom sous la racine **(panneau +0xA8) et branches sur le rappel
//    FUN_141bcced0 avec le palier en donnee : BUTTON_PAUSE (-1, poignee
//    +0xD0), BUTTON_NORMAL (0, +0xE0), BUTTON_FAST (1, +0xE8),
//    BUTTON_VERYFAST (2, +0xF0) ; aussi TIME_OF_DAY, TIME_PROGRESS,
//    TEXT_TIME, TEXT_WORKTIME, PAUSE_BUTTON_FROZEN.
//  - FUN_141bcd550(panneau, pause, palier) = surbrillance des 3 boutons
//    (selectionne = hors pause et indice == palier), appelee apres un clic et
//    par l'ecouteur de l'evenement "vitesse changee" (0x141bcd030).
//  - FUN_14105a8f0(element, selectionne, anime, 0xFFFF, 0xFFFF) = etat
//    "selectionne" d'un bouton (+0x270 bit 6). FUN_14126eb60(ts, pause, 0) =
//    pause du joueur.
// Copie de BUTTON_VERYFAST (avec animateur) dans un conteneur decale de
// (VERYFAST - FAST), donc a droite de Very fast ; clic -> turbo + reprise.
// ---------------------------------------------------------------------------
#include "vitesse.h"
#include "mod_common.h"
#include "historique_ap.h"   // HudCopierBoutonDecale & co
#include "MinHook.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

namespace {

typedef void      (*Fonction4_t)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef uintptr_t (*Touches_t)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef void      (*Selectionner_t)(uintptr_t el, uintptr_t sel, uintptr_t anime, uintptr_t p4, uintptr_t p5);

static const uintptr_t OFF_INIT_PANNEAU_TEMPS = Adr(0x1BCC8F0);  // FUN_141bcc8f0
static const uintptr_t OFF_SURBRILLANCE       = Adr(0x1BCD550);  // FUN_141bcd550
static const uintptr_t OFF_SELECTIONNER       = Adr(0x105A8F0);  // FUN_14105a8f0
static const uintptr_t OFF_PAUSE_JOUEUR       = Adr(0x126EB60);  // FUN_14126eb60
constexpr int PAN_BOUTON_FAST     = 0xE8;    // poignee de BUTTON_FAST
constexpr int PAN_BOUTON_VERYFAST = 0xF0;    // poignee de BUTTON_VERYFAST
constexpr int EL_POSITION         = 0x80;    // translation locale (2 flottants)
const float TEINTE_TURBO[4] = { 1.f, 0.55f, 0.15f, 1.f };   // orange : distingue la copie

static const uintptr_t OFF_REINIT_X1         = Adr(0x126E990);   // FUN_14126e990
static const uintptr_t OFF_FIXER_VITESSE     = Adr(0x126EB00);   // FUN_14126eb00
static const uintptr_t OFF_TECHNO_RECHERCHEE = Adr(0x126D710);   // FUN_14126d710
static const uintptr_t OFF_PREMIER_LABO      = Adr(0x126D780);   // FUN_14126d780
static const uintptr_t OFF_SEQUENCE          = Adr(0x126D630);   // FUN_14126d630
static const uintptr_t OFF_TOUCHES_TEMPS     = Adr(0x1B63E60);   // FUN_141b63e60
static const uintptr_t OFF_MINUTEUR          = Adr(0x2C30130);   // DAT_142c30130 : minuteur de jeu*
static const uintptr_t OFF_TABLE_VITESSES    = Adr(0x2C38FE4);   // DAT_142c38fe4 : float[3]
static const uintptr_t OFF_SYS_TEMPS         = Adr(0x2C32A40);   // DAT_142c32a40 : FrostpunkTimeSystem*

constexpr int   MINUTEUR_MULT        = 0xD0;
constexpr int   TS_PAUSE_JOUEUR      = 0xE0;
constexpr int   TOUCHE_PLUS_VITE     = 0xD;     // "Time - Increase game speed"
constexpr int   PALIER_VERY_FAST     = 2;
constexpr float TURBO_FACTEUR_DEFAUT = 8.0f;    // turbo = Very fast (12) x 8 = x96 (auteur, 2026-12-02)
constexpr float TURBO_PLAFOND        = 1000.0f; // borne du jeu en debogage

Fonction4_t oReinitX1 = nullptr, oFixerVitesse = nullptr, oTechnoRecherchee = nullptr,
            oPremierLabo = nullptr, oSequence = nullptr;
Touches_t   oTouchesTemps = nullptr;
Fonction4_t oInitPanneauTemps = nullptr, oSurbrillance = nullptr;
uintptr_t   g_base = 0;
uintptr_t   g_boutonTurbo = 0;    // poignee de la copie (meurt avec le HUD)
bool        g_arbreJournalise = false;

bool  g_turbo = false;
float g_vitesseVeryFast = 0.0f;   // table[2] d'origine, retenue au passage en turbo
float g_vitesseTurbo = 0.0f;      // valeur posee dans table[2]
float g_facteur = 0.0f;           // lu une fois (mods\vitesse_turbo.txt)
float g_multAvantSequence = 0.0f; // 0 = pas de sequence en cours
bool  g_tableJournalisee = false;

float* Table()
{
    return g_base ? (float*)(g_base + OFF_TABLE_VITESSES) : nullptr;
}

uintptr_t Minuteur()
{
    uintptr_t m = 0;
    if (!g_base || !SafeRead((void*)(g_base + OFF_MINUTEUR), &m, 8) || m < 0x10000) return 0;
    return m;
}

bool LireMult(float& v)
{
    uintptr_t m = Minuteur();
    return m && SafeRead((void*)(m + MINUTEUR_MULT), &v, 4);
}

bool PauseJoueur(uintptr_t ts)
{
    uint8_t p = 0;
    return SafeRead((void*)(ts + TS_PAUSE_JOUEUR), &p, 1) && p != 0;
}

float Facteur()
{
    if (g_facteur > 0.0f) return g_facteur;
    g_facteur = TURBO_FACTEUR_DEFAUT;
    char base[MAX_PATH] = { 0 }, chemin[MAX_PATH];
    if (GetModuleFileNameA(nullptr, base, MAX_PATH)) {
        for (int i = (int)strlen(base) - 1; i >= 0; --i)
            if (base[i] == '\\') { base[i + 1] = 0; break; }
        _snprintf_s(chemin, sizeof(chemin), _TRUNCATE, "%smods\\vitesse_turbo.txt", base);
        FILE* f = nullptr;
        if (fopen_s(&f, chemin, "r") == 0 && f) {
            float v = 0.0f;
            if (fscanf_s(f, "%f", &v) == 1 && v > 1.0f && v <= 100.0f) g_facteur = v;
            fclose(f);
        }
    }
    printf("[VITESSE] facteur du turbo : Very fast x%.2f%s\n", g_facteur,
           g_facteur != TURBO_FACTEUR_DEFAUT ? " (mods\\vitesse_turbo.txt)" : "");
    return g_facteur;
}

void JournaliserTable()
{
    if (g_tableJournalisee) return;
    float t[3] = { 0, 0, 0 };
    if (!SafeRead(Table(), t, sizeof(t))) return;
    g_tableJournalisee = true;
    printf("[VITESSE] paliers du jeu : Normal %.2f, Fast %.2f, Very fast %.2f\n", t[0], t[1], t[2]);
}

// Turbo actif mais table[2] reecrite par le jeu (config relue) : on l'oublie.
void VerifierCoherence()
{
    float* t = Table();
    if (g_turbo && t && t[PALIER_VERY_FAST] != g_vitesseTurbo) {
        printf("[VITESSE] table des paliers reecrite par le jeu : turbo oublie\n");
        g_turbo = false;
    }
}

void RetablirVeryFast()
{
    float* t = Table();
    if (g_turbo && t) t[PALIER_VERY_FAST] = g_vitesseVeryFast;
    g_turbo = false;
}

uintptr_t SystemeTemps()
{
    uintptr_t ts = 0;
    if (!g_base || !SafeRead((void*)(g_base + OFF_SYS_TEMPS), &ts, 8) || ts < 0x10000) return 0;
    return ts;
}

// Passe en turbo (table[2] = Very fast x facteur) puis applique le palier 2 par
// le jeu (multiplicateur + evenement : HUD, surbrillance). Thread du jeu.
void ActiverTurbo(uintptr_t ts)
{
    float* t = Table();
    if (!t || !ts) return;
    JournaliserTable();
    VerifierCoherence();
    if (!g_turbo) {
        g_vitesseVeryFast = t[PALIER_VERY_FAST];
        float v = g_vitesseVeryFast * Facteur();
        if (v > TURBO_PLAFOND) v = TURBO_PLAFOND;
        g_vitesseTurbo = v;
        t[PALIER_VERY_FAST] = v;
        g_turbo = true;
        printf("[VITESSE] TURBO : multiplicateur %.2f (Very fast %.2f)\n", v, g_vitesseVeryFast);
    }
    oFixerVitesse(ts, PALIER_VERY_FAST, 0, 0);
}

// --- Choix d'un palier (touches, Decrease, boutons du HUD) : sort du turbo ---
void hkFixerVitesse(uintptr_t ts, uintptr_t palier, uintptr_t p3, uintptr_t p4)
{
    JournaliserTable();
    VerifierCoherence();
    if (g_turbo) {
        RetablirVeryFast();
        printf("[VITESSE] turbo quitte (palier %d)\n", (int)palier);
    }
    oFixerVitesse(ts, palier, p3, p4);
}

// --- Touches du temps : "Increase game speed" a Very fast -> turbo ----------
uintptr_t hkTouchesTemps(uintptr_t self, uintptr_t touche, uintptr_t p3, uintptr_t p4)
{
    if ((int)touche == TOUCHE_PLUS_VITE && !g_turbo) {
        uintptr_t ts = SystemeTemps();
        float* t = Table();
        float mult = 0.0f;
        if (ts && t && LireMult(mult) && mult == t[PALIER_VERY_FAST]) {
            ActiverTurbo(ts);
            return 1;
        }
    }
    return oTouchesTemps(self, touche, p3, p4);
}

// --- 4e bouton du HUD ---------------------------------------------------------
void Selectionner(uintptr_t el, bool sel)
{
    if (el < 0x10000) return;
    __try { ((Selectionner_t)(g_base + OFF_SELECTIONNER))(el, sel ? 1 : 0, 1, 0xFFFF, 0xFFFF); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
}

uintptr_t BoutonDuPanneau(uintptr_t panneau, int off)
{
    uintptr_t h = 0;
    if (panneau < 0x10000 || !SafeRead((void*)(panneau + off), &h, 8)) return 0;
    return HudObjetDePoignee(h);
}

// Surbrillance : turbo actif hors pause -> la copie, pas Very fast.
void SynchroniserSurbrillance(uintptr_t panneau)
{
    uintptr_t copie = HudObjetDePoignee(g_boutonTurbo);
    if (!copie) return;
    uintptr_t ts = SystemeTemps();
    bool actif = g_turbo && ts && !PauseJoueur(ts);
    if (actif) Selectionner(BoutonDuPanneau(panneau, PAN_BOUTON_VERYFAST), false);
    Selectionner(copie, actif);
}

// Clic sur le 4e bouton : turbo, et reprise si le jeu etait en pause.
void CbTurbo(uintptr_t, uintptr_t, uintptr_t, uintptr_t)
{
    uintptr_t ts = SystemeTemps();
    if (!ts) return;
    ActiverTurbo(ts);
    if (PauseJoueur(ts)) {
        __try { ((Fonction4_t)(g_base + OFF_PAUSE_JOUEUR))(ts, 0, 0, 0); }
        __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    printf("[VITESSE] clic sur le bouton turbo\n");
}

// --- Position du 4e bouton ------------------------------------------------------
// 1er essai (2026-12-02, capture de l'auteur) : copie trop a droite, sous
// "WORK TIME". Journal : FAST (64, 10), VERYFAST (91, 10), copie (105, 11)
// dans son conteneur : le parent des boutons RANGE ses enfants (rangee
// automatique) -> notre conteneur, ajoute a la rangee, a ete place dans la
// case suivante (~118) au lieu de (28, 0), et la copie s'y est decalee de sa
// propre position. Correctif : conteneur pose dans le premier ancetre qui
// n'est pas une rangee (au moins le grand-parent), et recale en continu pour
// que la copie tombe en Very fast + un pas : position du conteneur = cible -
// position locale de la copie (relue a chaque image, l'animateur peut la
// changer).
constexpr int EL_NOM    = 0x1D8;
constexpr int EL_PARENT = 0x230;
float     g_cibleCopie[2] = {};       // position voulue de la copie dans l'ancetre

uintptr_t ParentDe(uintptr_t el)
{
    uintptr_t p = 0;
    if (el < 0x10000 || !SafeRead((void*)(el + EL_PARENT), &p, 8) || p < 0x10000) return 0;
    return p;
}

void DecrireElement(const char* role, uintptr_t el)
{
    char nom[64] = "", cls[96] = "?";
    uintptr_t pn = 0;
    float pos[2] = {};
    if (SafeRead((void*)(el + EL_NOM), &pn, 8) && pn > 0x10000) ReadAscii(pn, nom, sizeof(nom));
    GetClassNameFP(el, cls, sizeof(cls));
    SafeRead((void*)(el + EL_POSITION), pos, 8);
    printf("[VITESSE]   %s : %s %s pos (%.1f, %.1f)\n", role, nom[0] ? nom : "-", cls, pos[0], pos[1]);
}

bool EstRangee(uintptr_t el)
{
    char cls[96] = "";
    return GetClassNameFP(el, cls, sizeof(cls)) && strstr(cls, "Layout");
}

// 3e essai (2026-12-02) : copie bien en Very fast + un pas, mais par-dessus
// "WORK TIME" (decaler les textes ne tient pas : leur position est reposee
// par le jeu). Demande de l'auteur : reduire l'ecart entre les boutons.
// Decompile : UILayout, mise en page horizontale FUN_1411fe8b0 (via
// FUN_1411fe180, tache de FUN_1411fd800) : x += largeur + *(el +0x290)
// ("Cell margin" Horizontal ; +0x294 Vertical ; Padding +0x280..+0x28C ;
// type +0x298, orientation +0x29C). Ecart de GameSpeedPanel ramene a
// MARGE_BOUTONS puis remise en page ; la cible de la copie suit les positions
// courantes de FAST et VERYFAST (relues a chaque image).
constexpr int   LAYOUT_MARGE_H = 0x290;
constexpr float MARGE_BOUTONS  = 2.0f;
uintptr_t g_poigneeFast = 0, g_poigneeVf = 0;   // poignees des boutons du jeu
float     g_offAncetre[2] = {};                 // parent de Very fast dans l'ancetre

void RecalerBoutonTurbo()
{
    uintptr_t copie = HudObjetDePoignee(g_boutonTurbo);
    uintptr_t cont = ParentDe(copie);
    uintptr_t fast = HudObjetDePoignee(g_poigneeFast), vf = HudObjetDePoignee(g_poigneeVf);
    float pc[2] = {}, pk[2] = {}, pf[2] = {}, pv[2] = {};
    if (!cont || !fast || !vf || !SafeRead((void*)(copie + EL_POSITION), pc, 8) ||
        !SafeRead((void*)(cont + EL_POSITION), pk, 8) || !SafeRead((void*)(fast + EL_POSITION), pf, 8) ||
        !SafeRead((void*)(vf + EL_POSITION), pv, 8)) return;
    g_cibleCopie[0] = g_offAncetre[0] + pv[0] + (pv[0] - pf[0]);
    g_cibleCopie[1] = g_offAncetre[1] + pv[1] + (pv[1] - pf[1]);
    float x = g_cibleCopie[0] - pc[0], y = g_cibleCopie[1] - pc[1];
    if (fabsf(pk[0] - x) > 0.25f || fabsf(pk[1] - y) > 0.25f) HudPlacer(cont, x, y);
}

// Ecart entre les boutons de la rangee GameSpeedPanel.
void ResserrerBoutons(uintptr_t rangee)
{
    float m = 0.0f;
    if (!rangee || !EstRangee(rangee) || !SafeRead((void*)(rangee + LAYOUT_MARGE_H), &m, 4)) return;
    if (!(m >= 0.0f && m <= 40.0f)) {   // garde-fou : champ inattendu
        printf("[VITESSE] ecart des boutons : valeur inattendue %.2f en +0x290, non modifie\n", m);
        return;
    }
    if (m != MARGE_BOUTONS) {
        SafeWrite((void*)(rangee + LAYOUT_MARGE_H), &MARGE_BOUTONS, 4);
        HudRelayout(rangee);
    }
    printf("[VITESSE] ecart des boutons de vitesse : %.2f -> %.2f\n", m, MARGE_BOUTONS);
}

void hkSurbrillance(uintptr_t panneau, uintptr_t pause, uintptr_t palier, uintptr_t p4)
{
    oSurbrillance(panneau, pause, palier, p4);
    SynchroniserSurbrillance(panneau);
}

void hkInitPanneauTemps(uintptr_t panneau, uintptr_t p2, uintptr_t p3, uintptr_t p4)
{
    oInitPanneauTemps(panneau, p2, p3, p4);
    HudLacherPoignee(g_boutonTurbo);
    uintptr_t fast = BoutonDuPanneau(panneau, PAN_BOUTON_FAST);
    uintptr_t vf = BoutonDuPanneau(panneau, PAN_BOUTON_VERYFAST);
    float pf[2] = {}, pv[2] = {};
    if (!fast || !vf || !SafeRead((void*)(fast + EL_POSITION), pf, 8) || !SafeRead((void*)(vf + EL_POSITION), pv, 8)) {
        printf("[VITESSE] boutons FAST / VERYFAST introuvables : pas de bouton turbo\n");
        return;
    }
    float pas[2] = { pv[0] - pf[0], pv[1] - pf[1] };
    // Ancetre hors rangee : au moins le grand-parent ; 'off' = position du
    // parent de Very fast dans cet ancetre.
    uintptr_t p1 = ParentDe(vf), anc = p1;
    float off[2] = {};
    printf("[VITESSE] bouton turbo : chaine des parents de BUTTON_VERYFAST\n");
    DecrireElement("bouton", vf);
    for (int garde = 0; anc && garde < 8; ++garde) {
        DecrireElement("parent", anc);
        float pa[2] = {};
        SafeRead((void*)(anc + EL_POSITION), pa, 8);
        bool continuer = (anc == p1) || EstRangee(anc);
        if (!continuer) break;
        off[0] += pa[0]; off[1] += pa[1];
        anc = ParentDe(anc);
    }
    if (!anc) { printf("[VITESSE] pas d'ancetre hors rangee : pas de bouton turbo\n"); return; }
    ResserrerBoutons(p1);
    g_offAncetre[0] = off[0];
    g_offAncetre[1] = off[1];
    HudLacherPoignee(g_poigneeFast);
    HudLacherPoignee(g_poigneeVf);
    g_poigneeFast = HudPrendrePoignee(fast);
    g_poigneeVf = HudPrendrePoignee(vf);
    g_cibleCopie[0] = off[0] + pv[0] + pas[0];
    g_cibleCopie[1] = off[1] + pv[1] + pas[1];
    uintptr_t copie = HudCopierBoutonDecale(vf, anc, g_cibleCopie[0], g_cibleCopie[1]);
    if (!copie) { printf("[VITESSE] copie de BUTTON_VERYFAST KO\n"); return; }
    g_boutonTurbo = HudPrendrePoignee(copie);
    HudBrancherClic(copie, &CbTurbo);
    HudPoserCouleur(copie, TEINTE_TURBO);
    RecalerBoutonTurbo();
    printf("[VITESSE] bouton turbo pose : cible (%.1f, %.1f) dans l'ancetre, pas d'origine (%.1f, %.1f)\n",
           g_cibleCopie[0], g_cibleCopie[1], pas[0], pas[1]);
    if (!g_arbreJournalise) {   // structure du bouton, pour regler l'aspect
        g_arbreJournalise = true;
        HudDecrireArbre(copie, 4);
    }
    SynchroniserSurbrillance(panneau);
}

// --- Retours forces a x1 : neutralises ---------------------------------------
// Debut de journee, meteo, fermeture de la carte, bulle de dilemme.
void hkReinitX1(uintptr_t ts, uintptr_t, uintptr_t, uintptr_t)
{
    float mult = 0.0f;
    float* t = Table();
    if (LireMult(mult) && t && mult != t[0])
        printf("[VITESSE] retour a x1 du jeu neutralise (journee, meteo, carte ou bulle) : x%.2f garde\n", mult);
}

// Evenement de recherche : etat 1 = techno recherchee.
void hkTechnoRecherchee(uintptr_t ts, uintptr_t p2, uintptr_t etat, uintptr_t)
{
    if ((int)etat == 1) printf("[VITESSE] retour a x1 neutralise (techno recherchee)\n");
}

void hkPremierLabo(uintptr_t ts, uintptr_t, uintptr_t, uintptr_t)
{
    printf("[VITESSE] retour a x1 neutralise (lieu de recherche active)\n");
}

// Sequence : x1 impose au debut (garde : cinematique), vitesse reprise a la fin.
void hkSequence(uintptr_t ts, uintptr_t p2, uintptr_t etat, uintptr_t p4)
{
    int e = (int)etat;
    if (e == 0) {
        float mult = 0.0f;
        if (LireMult(mult)) g_multAvantSequence = mult;
        oSequence(ts, p2, etat, p4);
        return;
    }
    oSequence(ts, p2, etat, p4);
    if (e != 1 || g_multAvantSequence <= 0.0f) return;
    float avant = g_multAvantSequence, mult = 0.0f;
    g_multAvantSequence = 0.0f;
    float* t = Table();
    uintptr_t m = Minuteur();
    if (!t || !m || !LireMult(mult) || mult == avant || mult != 1.0f) return;
    int palier = -1;
    for (int i = 0; i < 3; ++i) if (t[i] == avant) { palier = i; break; }
    if (palier >= 0) oFixerVitesse(ts, (uintptr_t)palier, 0, 0);
    else SafeWrite((void*)(m + MINUTEUR_MULT), &avant, 4);
    printf("[VITESSE] fin de sequence : x%.2f reprise (palier %d)\n", avant, palier);
}

} // namespace

// Pompe d'image (PompesDuJeu, thread du jeu) : la copie du 4e bouton reste en
// Very fast + un pas, quoi que fasse son animateur.
void VitessePompe()
{
    if (g_boutonTurbo) RecalerBoutonTurbo();
}

void InstallHooksVitesse(uintptr_t modBase)
{
    g_base = modBase;
    struct { uintptr_t off; void* hk; void** orig; const char* nom; } h[] = {
        { OFF_FIXER_VITESSE,     (void*)&hkFixerVitesse,     (void**)&oFixerVitesse,     "choix du palier" },
        { OFF_TOUCHES_TEMPS,     (void*)&hkTouchesTemps,     (void**)&oTouchesTemps,     "touches du temps" },
        { OFF_REINIT_X1,         (void*)&hkReinitX1,         (void**)&oReinitX1,         "retour a x1" },
        { OFF_TECHNO_RECHERCHEE, (void*)&hkTechnoRecherchee, (void**)&oTechnoRecherchee, "x1 techno recherchee" },
        { OFF_PREMIER_LABO,      (void*)&hkPremierLabo,      (void**)&oPremierLabo,      "x1 lieu de recherche" },
        { OFF_SEQUENCE,          (void*)&hkSequence,         (void**)&oSequence,         "sequence" },
        { OFF_INIT_PANNEAU_TEMPS, (void*)&hkInitPanneauTemps, (void**)&oInitPanneauTemps, "init du panneau du temps" },
        { OFF_SURBRILLANCE,      (void*)&hkSurbrillance,     (void**)&oSurbrillance,     "surbrillance des vitesses" },
    };
    for (auto& x : h) {
        if (!x.off) { printf("[VITESSE] hook %s : adresse absente\n", x.nom); continue; }
        void* p = (void*)(modBase + x.off);
        bool ok = MH_CreateHook(p, x.hk, x.orig) == MH_OK && MH_EnableHook(p) == MH_OK;
        printf("[VITESSE] hook %s (+%llX) %s\n", x.nom, (unsigned long long)x.off, ok ? "OK" : "KO");
    }
}

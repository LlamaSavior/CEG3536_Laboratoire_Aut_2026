/* ---------------------------------------------------------------------------
 * automate_gen.c — GENERE par outils/automate.py 1.0 a partir de vehicule.json
 * Automate « vehicule », somme de la table : D2667614
 * NE PAS MODIFIER A LA MAIN : corriger la table JSON, verifier, puis regenerer.
 * ------------------------------------------------------------------------- */
#include "automate_gen.h"

/* table[etat][entree] = etat suivant */
static const uint8_t table[AUTO_N_ETATS][AUTO_N_ENTREES] = {
    /* INIT               */ {   5,   6,   4,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   1 },
    /* PRET               */ {   5,   6,   4,   1,   1,   1,   1,   1,   1,   1,   2,   3,   1,   1 },
    /* MANUEL             */ {   5,   6,   4,   4,   2,   2,   2,   2,   2,   1,   2,   2,   3,   2 },
    /* AUTONOME           */ {   5,   6,   4,   4,   4,   1,   3,   3,   3,   1,   3,   3,   2,   3 },
    /* ARRET_EVENEMENT    */ {   5,   6,   4,   4,   4,   4,   4,   4,   1,   4,   4,   4,   4,   4 },
    /* ARRET_URGENCE      */ {   5,   5,   5,   5,   5,   5,   1,   5,   5,   5,   5,   5,   5,   5 },
    /* DEFAUT             */ {   5,   6,   6,   6,   6,   6,   6,   1,   6,   6,   6,   6,   6,   6 },
};

static const auto_sorties_t sorties[AUTO_N_ETATS] = {
    /* INIT               */ { 0, 0, 0, 0, 0, 0 },
    /* PRET               */ { 0, 0, 0, 0, 0, 0 },
    /* MANUEL             */ { 1, 0, 0, 0, 1, 0 },
    /* AUTONOME           */ { 1, 0, 0, 0, 0, 1 },
    /* ARRET_EVENEMENT    */ { 0, 0, 0, 1, 0, 0 },
    /* ARRET_URGENCE      */ { 0, 1, 0, 0, 0, 0 },
    /* DEFAUT             */ { 0, 0, 1, 0, 0, 0 },
};

static const char *const noms_etats[AUTO_N_ETATS] = {
    "INIT", "PRET", "MANUEL", "AUTONOME", "ARRET_EVENEMENT", "ARRET_URGENCE", "DEFAUT"
};
static const char *const noms_entrees[AUTO_N_ENTREES] = {
    "ESTOP", "DEFAUT", "THERMIQUE", "OBSTACLE", "FEU", "FIN", "ACQUIT_URGENCE", "ACQUIT_DEFAUT", "ACQUIT_EVENEMENT", "ARRET_USER", "DEMARRER_MANUEL", "DEMARRER_AUTONOME", "CHANGER_MODE", "INITIALISATION"
};
static const char *const noms_sorties[AUTO_N_SORTIES] = {
    "propulsion_autorisee", "urgence", "defaut", "arret_evenement", "mode_manuel", "mode_autonome"
};

void automate_sorties(auto_etat_t e, auto_sorties_t *s)
{
    if (s != 0 && (uint32_t)e < AUTO_N_ETATS) {
        *s = sorties[e];
    }
}

auto_etat_t automate_transition(auto_etat_t e, auto_entree_t x, auto_sorties_t *s)
{
    if ((uint32_t)e < AUTO_N_ETATS && (uint32_t)x < AUTO_N_ENTREES) {
        e = (auto_etat_t)table[e][x];
    }
    automate_sorties(e, s);
    return e;
}

auto_entree_t automate_choisir(uint32_t masque)
{
    for (uint32_t i = 0u; i < AUTO_N_ENTREES; i++) {
        if (masque & (1u << i)) {
            return (auto_entree_t)i;
        }
    }
    return AUTO_N_ENTREES;
}

const char *automate_nom_etat(auto_etat_t e)
{
    return ((uint32_t)e < AUTO_N_ETATS) ? noms_etats[e] : "?";
}

const char *automate_nom_entree(auto_entree_t x)
{
    return ((uint32_t)x < AUTO_N_ENTREES) ? noms_entrees[x] : "-";
}

const char *automate_nom_sortie(uint32_t i)
{
    return (i < AUTO_N_SORTIES) ? noms_sorties[i] : 0;
}

uint32_t automate_valeur_sortie(const auto_sorties_t *s, uint32_t i)
{
    switch (i) {
    case 0u: return s->propulsion_autorisee;
    case 1u: return s->urgence;
    case 2u: return s->defaut;
    case 3u: return s->arret_evenement;
    case 4u: return s->mode_manuel;
    case 5u: return s->mode_autonome;
    default: return 0u;
    }
}

/* Seconde copie de la table, sous une autre forme : triplets (etat, entree,
 * etat suivant) et somme des sorties de l'etat suivant. */
typedef struct { uint8_t e, x, suivant, somme_sorties; } auto_ref_t;
static const auto_ref_t reference[] = {
    {0,0,5,1}, {0,1,6,1}, {0,2,4,1}, {0,3,0,0}, {0,4,0,0}, {0,5,0,0},
    {0,6,0,0}, {0,7,0,0}, {0,8,0,0}, {0,9,0,0}, {0,10,0,0}, {0,11,0,0},
    {0,12,0,0}, {0,13,1,0}, {1,0,5,1}, {1,1,6,1}, {1,2,4,1}, {1,3,1,0},
    {1,4,1,0}, {1,5,1,0}, {1,6,1,0}, {1,7,1,0}, {1,8,1,0}, {1,9,1,0},
    {1,10,2,2}, {1,11,3,2}, {1,12,1,0}, {1,13,1,0}, {2,0,5,1}, {2,1,6,1},
    {2,2,4,1}, {2,3,4,1}, {2,4,2,2}, {2,5,2,2}, {2,6,2,2}, {2,7,2,2},
    {2,8,2,2}, {2,9,1,0}, {2,10,2,2}, {2,11,2,2}, {2,12,3,2}, {2,13,2,2},
    {3,0,5,1}, {3,1,6,1}, {3,2,4,1}, {3,3,4,1}, {3,4,4,1}, {3,5,1,0},
    {3,6,3,2}, {3,7,3,2}, {3,8,3,2}, {3,9,1,0}, {3,10,3,2}, {3,11,3,2},
    {3,12,2,2}, {3,13,3,2}, {4,0,5,1}, {4,1,6,1}, {4,2,4,1}, {4,3,4,1},
    {4,4,4,1}, {4,5,4,1}, {4,6,4,1}, {4,7,4,1}, {4,8,1,0}, {4,9,4,1},
    {4,10,4,1}, {4,11,4,1}, {4,12,4,1}, {4,13,4,1}, {5,0,5,1}, {5,1,5,1},
    {5,2,5,1}, {5,3,5,1}, {5,4,5,1}, {5,5,5,1}, {5,6,1,0}, {5,7,5,1},
    {5,8,5,1}, {5,9,5,1}, {5,10,5,1}, {5,11,5,1}, {5,12,5,1}, {5,13,5,1},
    {6,0,5,1}, {6,1,6,1}, {6,2,6,1}, {6,3,6,1}, {6,4,6,1}, {6,5,6,1},
    {6,6,6,1}, {6,7,1,0}, {6,8,6,1}, {6,9,6,1}, {6,10,6,1}, {6,11,6,1},
    {6,12,6,1}, {6,13,6,1},
};

uint32_t automate_autotest(void)
{
    uint32_t ecarts = 0u;
    for (uint32_t i = 0u; i < sizeof reference / sizeof reference[0]; i++) {
        auto_sorties_t s;
        uint32_t somme = 0u;
        auto_etat_t suivant = automate_transition((auto_etat_t)reference[i].e,
                                                  (auto_entree_t)reference[i].x, &s);
        for (uint32_t k = 0u; k < AUTO_N_SORTIES; k++) {
            somme += automate_valeur_sortie(&s, k);
        }
        if ((uint32_t)suivant != reference[i].suivant || (somme & 0xFFu) != reference[i].somme_sorties) {
            ecarts++;
        }
    }
    return ecarts;
}

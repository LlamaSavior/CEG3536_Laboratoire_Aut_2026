/* ---------------------------------------------------------------------------
 * automate_gen.c — GENERE par outils/automate.py 1.0 a partir de exemple.json
 * Automate « ventilateur », somme de la table : 1231C37A
 * NE PAS MODIFIER A LA MAIN : corriger la table JSON, verifier, puis regenerer.
 * ------------------------------------------------------------------------- */
#include "automate_gen.h"

/* table[etat][entree] = etat suivant */
static const uint8_t table[AUTO_N_ETATS][AUTO_N_ENTREES] = {
    /* ARRET              */ {   2,   0,   1 },
    /* MARCHE             */ {   2,   1,   0 },
    /* ALARME             */ {   2,   0,   2 },
};

static const auto_sorties_t sorties[AUTO_N_ETATS] = {
    /* ARRET              */ { 0, 0 },
    /* MARCHE             */ { 1, 0 },
    /* ALARME             */ { 0, 1 },
};

static const char *const noms_etats[AUTO_N_ETATS] = {
    "ARRET", "MARCHE", "ALARME"
};
static const char *const noms_entrees[AUTO_N_ENTREES] = {
    "SURCHAUFFE", "ACQUIT", "BOUTON"
};
static const char *const noms_sorties[AUTO_N_SORTIES] = {
    "moteur", "alarme"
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
    case 0u: return s->moteur;
    case 1u: return s->alarme;
    default: return 0u;
    }
}

/* Seconde copie de la table, sous une autre forme : triplets (etat, entree,
 * etat suivant) et somme des sorties de l'etat suivant. */
typedef struct { uint8_t e, x, suivant, somme_sorties; } auto_ref_t;
static const auto_ref_t reference[] = {
    {0,0,2,1}, {0,1,0,0}, {0,2,1,1}, {1,0,2,1}, {1,1,1,1}, {1,2,0,0},
    {2,0,2,1}, {2,1,0,0}, {2,2,2,1},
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

/* ---------------------------------------------------------------------------
 * tableau.c — formatage du tableau de bord (CEG 3536, laboratoire 4, E3, E8)
 *             — SQUELETTE À COMPLÉTER
 * AUCUN accès matériel, aucun en-tête CMSIS, pas de printf : ce fichier est
 * compilé tel quel sur la cible et sur hôte (hote/test_tableau.c, E11).
 * Les formats sont définis dans tableau.h ; l'autotest (tableau_test.c) en
 * vérifie six cas — les faire passer sur hôte AVANT de brancher l'afficheur.
 * ------------------------------------------------------------------------- */
#include "tableau.h"
#include "trajet.h"

/* [FOURNI] remplit une ligne de 16 espaces, terminée par '\0' */
static void ligne_vide(char l[17])
{
    for (uint32_t i = 0u; i < 16u; i++) {
        l[i] = ' ';
    }
    l[16] = '\0';
}

/* [FOURNI] copie s dans l à partir de la colonne col, sans dépasser 16 ni
 * écrire le '\0' de s ; retourne la colonne qui suit                          */
static uint32_t placer(char l[17], uint32_t col, const char *s)
{
    while (*s != '\0' && col < 16u) {
        l[col++] = *s++;
    }
    return col;
}

/* Écrit x10 / 10 avec une décimale, cadré à droite sur largeur caractères, à
 * partir de la colonne col ; retourne la colonne qui suit.
 * Exemples (largeur 6) : 2453 -> " 245.3" ; 0 -> "   0.0" ; -52 -> "  -5.2".
 * À COMPLÉTER (chiffres produits de droite à gauche ; signe ; espaces).       */
static uint32_t placer_fixe1(char l[17], uint32_t col, int32_t x10, uint32_t largeur)
{
    int negative = (x10 < 0);
    uint32_t val;
    if (negative) {val = 0-x10;}
    else{val = x10;}
    int32_t c = (int32_t)col;
    int32_t i = c + (int32_t)largeur - 1;

    if (i >= c) {l[i--] = (char)('0' + (val % (10u)));}
	val /= 10u;

    if (i >= c) { l[i--] = '.'; }

    do{
    	if(i >= c){
    		l[i--] = (char)('0' + (val % 10u));
    	}
    	val /= 10u;
    } while (val != 0u);

    if (negative && i >= c) { l[i--] = '-'; }

    while (i >= c) { l[i--] = ' '; }

    return c + largeur;
}

void tableau_formater(const etat_vehicule_t *v, const env_mesure_t *m,
                      uint32_t page, char l1[17], char l2[17])
{
    ligne_vide(l1);
    ligne_vide(l2);

    /* À COMPLÉTER : les trois pages de tableau.h.
     * Vitesse en dixièmes de tr/min, arrondie au plus proche :
     *     (uint32_t)(((uint64_t)v->vitesse_rpm_q16 * 10u + 32768u) >> 16)     */

    if (page == PAGE_CAPTEURS) {
        placer(l1, 0u, "T");
        placer_fixe1(l1, 1u, m->t_c10, 5u);
        placer(l1, 6u, "C");
        placer(l1, 9u, "H");
        placer_fixe1(l1, 10u, (int32_t)m->h_x10, 5u);
        placer(l1, 15u, "%");
        placer(l2, 0u, "P");
        placer_fixe1(l2, 1u, (int32_t)m->p_hpa_x10, 6u);
        placer(l2, 7u, "hPa A");
        placer_fixe1(l2, 12u, m->ta_c10, 4u);
        if (m->valide == 0u)
        {
            placer(l1, 1u, " --.-");
            placer(l1, 10u, " --.-");
            placer(l2, 1u, " ---.-");
        }
        return;
    }

    if (page == PAGE_TRAJET) {
            uint32_t segment = trajet_segment();
            uint32_t distance = trajet_dist_x10();
            uint32_t rpm = trajet_consigne_rpm();

            placer(l1, 0u, "TRAJET SEG:");
            l1[12] = (char)('0' + (segment / 10u) % 10u);
            l1[13] = (char)('0' + segment % 10u);

            placer(l2, 0u, "D:");
            placer_fixe1(l2, 2u, (int32_t)distance, 6u);
            placer(l2, 9u, "R:");
            l2[11] = (char)('0' + (rpm / 100u) % 10u);
            l2[12] = (char)('0' + (rpm / 10u) % 10u);
            l2[13] = (char)('0' + rpm % 10u);

            return;
        }

    uint32_t c = v->consigne_pct;
    uint32_t vit = (uint32_t)(((uint64_t)v->vitesse_rpm_q16 * 10u + 32768u) >> 16);
    placer(l2, 0u, "C");
    l2[1] = (char)('0' + c / 100u);
    l2[2] = (char)('0' + (c / 10u) % 10u);
    l2[3] = (char)('0' + c % 10u);
    placer(l2, 4u, "% V");
    placer_fixe1(l2, 7u, (int32_t)vit, 6u);
    placer(l2, 13u, " P");
    l2[15] = (v->plafond_pct >= 100u) ? 'X' : (char)('0' + v->plafond_pct / 10u);
    if (page == PAGE_VERROU) {
        placer(l1, 0u, "VERROU");
        return;
    }
    placer(l1, 0u, (v->mode == MODE_AUTONOME) ? "AUT" : "MAN");
    placer(l1, 4u, (v->etat == ETAT_MARCHE_AVANT)   ? "AV" :
                   (v->etat == ETAT_MARCHE_ARRIERE) ? "AR" : "--");

    const char *e = "ARRET";

    if (v->cause == CAUSE_FIN &&
        (v->etat == ETAT_ARRET ||
         v->etat == ETAT_ARRET_EVENEMENT)) {
        e = "FIN";
    }
    else if (v->etat == ETAT_MARCHE_AVANT ||
             v->etat == ETAT_MARCHE_ARRIERE) {
        e = "MARCHE";
    }
    else if (v->etat == ETAT_ARRET_URGENCE) {
        e = "URGENCE";
    }
    else if (v->cause == CAUSE_DEFAUT) {
        e = "DEFAUT";
    }
    else if (v->etat == ETAT_ARRET_EVENEMENT) {
        if (v->cause == CAUSE_OBSTACLE) {
            e = "OBSTACLE";
        }
        else if (v->cause == CAUSE_FEU) {
            e = "FEU ROUGE";
        }
    }
    placer(l1, 7u, e);

}

uint8_t tableau_del(const etat_vehicule_t *v)
{
    /* À COMPLÉTER : image logique décrite dans tableau.h */
    uint8_t d = 0u;

    if (v->drapeaux & DRAPEAU_LIMITATION) { d |= DEL_Y1; }
    if (v->mode == MODE_AUTONOME)         { d |= DEL_Y2; }
    if (v->drapeaux & DRAPEAU_TOUCH)      { d |= DEL_Y3; }
    if (v->drapeaux & DRAPEAU_FIN)        { d |= DEL_Y4; }
    if (v->drapeaux & DRAPEAU_FEU)        { d |= DEL_R1; }
    if (v->drapeaux & DRAPEAU_OBSTACLE)   { d |= DEL_R2; }
    if (v->drapeaux & DRAPEAU_DEFAUT)     { d |= DEL_R3; }
    if (v->etat == ETAT_ARRET_URGENCE)    { d |= DEL_R4; }

    return d;
}

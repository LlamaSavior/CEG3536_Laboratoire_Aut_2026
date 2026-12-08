/* ---------------------------------------------------------------------------
 * trajet.c — suivi d'un trajet défini en distance
 *            (CEG 3536, projet final, E16) — SQUELETTE À COMPLÉTER
 * Module sans matériel, testé sur hôte : make trajet dans hote/.
 *
 * Indications :
 *  - conserver la distance en FRONTS (entier de 32 bits : 105 tours valent
 *    78 540 fronts), et n'en déduire les dixièmes de tour qu'à l'affichage :
 *    dist_x10 = fronts x 10 / 748 ;
 *  - calculer une fois, dans trajet_init, la distance totale et, si l'on
 *    veut, la borne de fin de chaque segment en fronts ;
 *  - le segment courant est le premier dont la borne de fin dépasse la
 *    distance parcourue ; aucune notion de temps n'intervient.
 * ------------------------------------------------------------------------- */
#include "trajet.h"

/* Trajet de référence de l'énoncé (section 4.8) : 105 tours — FOURNI        */
const segment_t TRAJET_REF[TRAJET_REF_N] = {
    { 20u, 150u },      /* S1 : démarrage et établissement de la vitesse     */
    { 40u, 250u },      /* S2 : accélération ; arrêt au feu rouge et reprise  */
    { 15u, 100u },      /* S3 : ralentissement marqué                        */
    { 30u, 200u },      /* S4 : nouvelle accélération, puis fin de trajet    */
};

static const segment_t *segments;   /* trajet courant                        */
static uint32_t nb_segments;
/* À COMPLÉTER : distance parcourue en fronts, distance totale, ...          */

static uint32_t fronts_parcourus;
static uint32_t fronts_total;
static uint32_t tours_total;

void trajet_init(const segment_t *s, uint32_t n)
{
    segments = s;
    nb_segments = n;
    /* À COMPLÉTER */

    fronts_total = 0u;
        tours_total = 0u;

        if (segments != 0 && nb_segments > 0u) {
            for (uint32_t i = 0u; i < nb_segments; i++) {
                tours_total += segments[i].tours;
            }

            fronts_total = tours_total * FRONTS_PAR_TOUR;
        } else {
            nb_segments = 0u;
        }

    trajet_reset();
}

void trajet_reset(void)
{
    /* À COMPLÉTER */
	fronts_parcourus = 0u;
}

void trajet_avancer(uint32_t fronts)
{
    /* À COMPLÉTER */
	 if (trajet_fini()) {
	        return;
	    }

	    uint32_t restants = fronts_total - fronts_parcourus;

	    if (fronts >= restants) {
	        fronts_parcourus = fronts_total;
	    } else {
	        fronts_parcourus += fronts;
	    }
}

uint32_t trajet_consigne_rpm(void)
{
    /* À COMPLÉTER */
	if (trajet_fini()) {
	        return 0u;
	    }

	    uint32_t borne = 0u;

	    for (uint32_t i = 0u; i < nb_segments; i++) {
	        borne += (uint32_t)segments[i].tours * FRONTS_PAR_TOUR;

	        if (fronts_parcourus < borne) {
	            return segments[i].consigne_rpm;
	        }
	    }

    return 0u;
}

uint32_t trajet_segment(void)
{
    /* À COMPLÉTER */
	if (nb_segments == 0u) {
	        return 0u;
	    }

	    if (trajet_fini()) {
	        return nb_segments;
	    }

	    uint32_t borne = 0u;

	    for (uint32_t i = 0u; i < nb_segments; i++) {
	        borne += (uint32_t)segments[i].tours * FRONTS_PAR_TOUR;

	        if (fronts_parcourus < borne) {
	            return i + 1u;
	        }
	    }
	    return nb_segments;
}

uint32_t trajet_nb_segments(void)
{
    return nb_segments;
}

uint32_t trajet_dist_x10(void)
{
    /* À COMPLÉTER */
	return (fronts_parcourus * 10u) / FRONTS_PAR_TOUR;
}

uint32_t trajet_total_tours(void)
{
    /* À COMPLÉTER */
	 return tours_total;
}

bool trajet_fini(void)
{
    /* À COMPLÉTER */
	return (fronts_total == 0u) ||
	           (fronts_parcourus >= fronts_total);
}

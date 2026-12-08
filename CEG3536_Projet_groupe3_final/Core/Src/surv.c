/* ---------------------------------------------------------------------------
 * surv.c — surveillances : sens, encodeur muet, protection thermique
 *          (CEG 3536, projet final, E18, E19) — SQUELETTE À COMPLÉTER
 * Module sans matériel, testé sur hôte : make surv dans hote/.
 *
 * Indications :
 *  - deux compteurs en millisecondes (sens opposé, encodeur muet), augmentés
 *    de dt_ms tant que la condition est vraie, remis à zéro sinon ;
 *  - « plus de 500 ms » : le défaut est levé quand le compteur DÉPASSE le
 *    délai, pas quand il l'atteint ;
 *  - deux comparateurs à hystérésis indépendants pour la température : chacun
 *    garde son état tant que la température est entre ses deux seuils.
 * ------------------------------------------------------------------------- */
#include "surv.h"

static uint32_t code;           /* DEFAUT_x mémorisé                         */
/* À COMPLÉTER : compteurs, états des deux comparateurs thermiques            */

static uint32_t temps_sens_ms;
static uint32_t temps_muet_ms;

static uint32_t therm_limitation;
static uint32_t therm_arret;

static uint32_t sens_oppose_actif;
static uint32_t encodeur_muet_actif;

static void compteur_avancer(uint32_t *compteur, uint32_t dt_ms,
                             uint32_t seuil)
{
    if (*compteur > seuil || dt_ms > seuil - *compteur) {
        *compteur = seuil + 1u;
    } else {
        *compteur += dt_ms;
    }
}

void surv_init(void)
{

	sens_oppose_actif = 0u;
	encodeur_muet_actif = 0u;

    code = DEFAUT_AUCUN;
    /* À COMPLÉTER */

    temps_sens_ms = 0u;
        temps_muet_ms = 0u;

        therm_limitation = 0u;
        therm_arret = 0u;
}

void surv_step(const etat_vehicule_t *v, uint32_t sens_mesure, uint32_t fronts,
               int32_t temp_c10, uint32_t dt_ms)
{
    /* À COMPLÉTER */
		uint32_t en_marche;
	    uint32_t sens_oppose;

	    en_marche = (v->etat == ETAT_MARCHE_AVANT ||
	                    v->etat == ETAT_MARCHE_ARRIERE);

	       sens_oppose = 0u;

	       if (en_marche) {
	           if ((v->etat == ETAT_MARCHE_AVANT &&
	                sens_mesure == SENS_ARRIERE) ||
	               (v->etat == ETAT_MARCHE_ARRIERE &&
	                sens_mesure == SENS_AVANT)) {
	               sens_oppose = 1u;
	           }
	       }

	       sens_oppose_actif = sens_oppose;

	       if (sens_oppose) {
	           compteur_avancer(&temps_sens_ms, dt_ms, SURV_SENS_MS);

	           if (temps_sens_ms > SURV_SENS_MS &&
	               code == DEFAUT_AUCUN) {
	               code = DEFAUT_SENS;
	           }
	       } else {
	           temps_sens_ms = 0u;
	       }

	       encodeur_muet_actif =
	           (en_marche && v->pwm_pct > SURV_MUET_PWM_PCT &&
	            fronts == 0u) ? 1u : 0u;

	       if (encodeur_muet_actif) {
	           compteur_avancer(&temps_muet_ms, dt_ms, SURV_MUET_MS);

	           if (temps_muet_ms > SURV_MUET_MS &&
	               code == DEFAUT_AUCUN) {
	               code = DEFAUT_ENCODEUR;
	           }
	       } else {
	           temps_muet_ms = 0u;
	       }

	       if (temp_c10 >= TEMP_LIMITE_C10) {
	           therm_limitation = 1u;
	       } else if (temp_c10 <= TEMP_LIMITE_FIN_C10) {
	           therm_limitation = 0u;
	       }

	       if (temp_c10 >= TEMP_ARRET_C10) {
	           therm_arret = 1u;
	       } else if (temp_c10 <= TEMP_ARRET_FIN_C10) {
	           therm_arret = 0u;
	       }
}

uint32_t surv_code(void)
{
    return code;
}

void surv_acquitter(void)
{
	if (sens_oppose_actif || encodeur_muet_actif) {
	        return;
	    }

	code = DEFAUT_AUCUN;
    /* À COMPLÉTER : compteurs à zéro */
    temps_sens_ms = 0u;
    temps_muet_ms = 0u;
}

uint32_t surv_thermique(void)
{
    /* À COMPLÉTER */
	if (therm_arret != 0u) {
	        return SURV_THERM_ARRET;
	    }

	    if (therm_limitation != 0u) {
	        return SURV_THERM_LIMITATION;
	    }

    return SURV_THERM_NORMAL;
}

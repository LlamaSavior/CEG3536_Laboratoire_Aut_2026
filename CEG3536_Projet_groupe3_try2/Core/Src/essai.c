/* ---------------------------------------------------------------------------
 * essai.c — mode essai : injection de valeurs de capteurs
 *           (CEG 3536, projet final, E20) — SQUELETTE À COMPLÉTER
 * Module sans matériel, testé sur hôte : make surv dans hote/.
 * La bascule du mode (commande m) est fournie ; les injections sont à écrire.
 * ------------------------------------------------------------------------- */
#include "essai.h"

static bool actif;              /* mode essai actif                          */
/* À COMPLÉTER : une variable par injection (température, humidité, sens,
 * encodeur muet), chacune avec son indicateur « injection en cours »         */

static bool temp_injectee;
static bool hum_injectee;
static bool sens_inverse;
static bool encodeur_muet;

static int32_t temp_simulee;
static uint32_t hum_simulee;

static bool prochaine_hum_80;


static void annuler_injections(void)
{
    /* À COMPLÉTER */
		temp_injectee = false;
	    hum_injectee = false;
	    sens_inverse = false;
	    encodeur_muet = false;

	    temp_simulee = 0;
	    hum_simulee = 0;

	    prochaine_hum_80 = true;
}

void essai_init(void)
{
    actif = false;
    annuler_injections();
}

bool essai_actif(void)
{
    return actif;
}

void essai_basculer(void)
{
    actif = !actif;
    if (!actif) {
        annuler_injections();           /* retour aux mesures réelles        */
    }
}

bool essai_commande(char c)
{
    if (c == 'm') {
        essai_basculer();
        return true;
    }
    if (!actif) {
        return false;                   /* injections refusées hors du mode  */
    }
    /* À COMPLÉTER : 1, 2, 3, h, s, n */
    switch (c) {
            case '1':
                temp_simulee = 420;
                temp_injectee = true;
                return true;

            case '2':
                temp_simulee = 520;
                temp_injectee = true;
                return true;

            case '3':
                temp_simulee = 250;
                temp_injectee = true;
                return true;

            case 'h':
                hum_simulee = prochaine_hum_80 ? 800u : 400u;
                hum_injectee = true;
                prochaine_hum_80 = !prochaine_hum_80;
                return true;

            case 's':
                sens_inverse = !sens_inverse;
                return true;

            case 'n':
                encodeur_muet = !encodeur_muet;
                return true;

            default:
                return false;
    }
}

int32_t essai_temp_c10(int32_t mesure)
{
    /* À COMPLÉTER */
	if (temp_injectee) {
	        return temp_simulee;
	    }

    return mesure;
}

uint32_t essai_hum_x10(uint32_t mesure)
{
    /* À COMPLÉTER */
	if (hum_injectee) {
	        return hum_simulee;
	    }

    return mesure;
}

uint32_t essai_sens(uint32_t mesure)
{
    /* À COMPLÉTER */
	if (!sens_inverse) {
	        return mesure;
	    }

	    if (mesure == SENS_AVANT) {
	        return SENS_ARRIERE;
	    }

	    if (mesure == SENS_ARRIERE) {
	        return SENS_AVANT;
	    }

    return mesure;
}

uint32_t essai_fronts(uint32_t mesure)
{
    /* À COMPLÉTER */
	if (encodeur_muet) {
	        return 0u;
	    }
    return mesure;
}

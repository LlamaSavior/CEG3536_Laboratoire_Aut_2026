/* ---------------------------------------------------------------------------
 * evq.c — file circulaire d'événements (CEG 3536, laboratoire 3) — CORRIGÉ
 * Tableau fixe de EVQ_CAPACITE éléments, indices tête (lecture) et queue
 * (écriture), compteur d'éléments. Débordement : push refusé et compté, la
 * file n'est jamais corrompue (E7).
 * ------------------------------------------------------------------------- */
#include "evq.h"
#include "projet.h"

static evq_event_t file[EVQ_CAPACITE];
static uint32_t    tete;          /* prochain élément à lire                   */
static uint32_t    queue;         /* prochaine case à écrire                   */
static uint32_t    nombre;        /* éléments présents                         */
static uint32_t    debordements;  /* push refusés (file pleine)                */
static uint32_t    total;         /* push acceptés depuis evq_init             */
static uint32_t maximum;

void evq_init(void)
{
	uint32_t p = crit_entrer();
	uint32_t t0 = CRIT_CYCLES();

    tete = queue = nombre = debordements = total = maximum= 0u;

    CRIT_MESURER(t0);
    crit_sortir(p);
}

bool evq_push(evq_type_t type, uint32_t valeur, uint32_t t_ms)
{
		uint32_t p;
	    uint32_t t0;
	    uint32_t i;
	    uint32_t k;
	    uint32_t position;
	    bool prioritaire;
	    bool accepte;

	    prioritaire = (type == EV_ESTOP || type == EV_DEFAUT);
	    accepte = true;

	    p = crit_entrer();
	    t0 = CRIT_CYCLES();



	if (nombre >= EVQ_CAPACITE) {
        debordements++;
        accepte= false;

        if (prioritaire) {
                    /* Chercher le plus ancien evenement non prioritaire. */
                    position = nombre;

                    for (i = 0u; i < nombre; i++) {
                        k = (tete + i) % EVQ_CAPACITE;

                        if (file[k].type != EV_ESTOP &&
                            file[k].type != EV_DEFAUT) {
                            position = i;
                            break;
                        }
                    }

                    if (position < nombre) {
                        /* Retirer cet evenement en conservant l'ordre. */
                        for (i = position; i + 1u < nombre; i++) {
                            k = (tete + i) % EVQ_CAPACITE;
                            file[k] = file[(tete + i + 1u) % EVQ_CAPACITE];
                        }

                        queue = (queue + EVQ_CAPACITE - 1u) % EVQ_CAPACITE;
                        nombre--;
                        accepte = true;
                    }
                }
            }

	if (accepte){
    file[queue].type   = type;
    file[queue].valeur = valeur;
    file[queue].t_ms   = t_ms;
    queue = (queue + 1u) % EVQ_CAPACITE;   /* enroulement de l'index           */
    nombre++;
    total++;

    if (nombre>maximum){
    	maximum=nombre;
    }
	}

    CRIT_MESURER(t0);
    crit_sortir(p);

    return accepte;
}

bool evq_pop(evq_event_t *e)
{
    uint32_t p;
    uint32_t t0;
    bool disponible = false;

    if (e == 0) {
        return false;
    }

    p = crit_entrer();
    t0 = CRIT_CYCLES();

	if (nombre>0u){
    *e = file[tete];
    tete = (tete + 1u) % EVQ_CAPACITE;
    nombre--;
    disponible= true;
	}

	 CRIT_MESURER(t0);
	 crit_sortir(p);

	 return disponible;
}

uint32_t evq_count(void)        {
	uint32_t p;
	uint32_t t0;
	uint32_t resultat;

	p = crit_entrer();
	t0 = CRIT_CYCLES();

	resultat = nombre;

	CRIT_MESURER(t0);
	crit_sortir(p);

	return resultat;
}

uint32_t evq_debordements(void) {
	uint32_t p;
	uint32_t t0;
	uint32_t resultat;

	p = crit_entrer();
	t0 = CRIT_CYCLES();

	resultat = debordements;

	CRIT_MESURER(t0);
	crit_sortir(p);

	return resultat;}

uint32_t evq_max(void)
{
    uint32_t p;
    uint32_t t0;
    uint32_t resultat;

    p = crit_entrer();
    t0 = CRIT_CYCLES();

    resultat = maximum;

    CRIT_MESURER(t0);
    crit_sortir(p);

    return resultat;
}

uint32_t evq_total(void)
{
    uint32_t p;
    uint32_t t0;
    uint32_t resultat;

    p = crit_entrer();
    t0 = CRIT_CYCLES();

    resultat = total;

    CRIT_MESURER(t0);
    crit_sortir(p);

    return resultat;
}

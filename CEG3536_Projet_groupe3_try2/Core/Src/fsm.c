/* ---------------------------------------------------------------------------
 * fsm.c — machine à états du véhicule en C (CEG 3536, laboratoire 3)
 *         — CORRIGÉ (remplace fsm.s du laboratoire 2)
 *
 * États et transitions du laboratoire 2, conservés :
 *   EV_USER   : ARRÊT -> AVANT / ARRIÈRE (alternance), AVANT / ARRIÈRE -> ARRÊT
 *   EV_ESTOP  : tout état -> ARRÊT_URGENCE (propulsion déjà coupée par l'ISR)
 *   EV_TOUCH  : en urgence, acquittement si E-Stop relâché ; sinon bascule
 *               touch_enabled + bip court (laboratoire 1, pour le laboratoire 4)
 *   EV_CONSIGNE (valeur = %) : mémorisée ; appliquée seulement en marche (E5)
 *   EV_VITESSE  (valeur = fronts) : conversion par la routine assembleur (E3)
 * Sorties (fsm_sorties, un seul point) : rampe 1 point / 10 ms, DEL (rouge
 * clignotante en urgence), buzzer_step.
 * Les variables etat, touch_enabled, compteur_transitions, consigne_pct et
 * pwm_pct déclarées dans lab1.h / lab2.h sont définies ici (fsm.s retiré).
 * ------------------------------------------------------------------------- */
#include "fsm.h"
#include "lab4.h"

/* variables déclarées extern volatile dans lab1.h / lab2.h */
volatile uint32_t etat;
volatile uint32_t touch_enabled;
volatile uint32_t compteur_transitions;
volatile uint32_t consigne_pct;
volatile uint32_t pwm_pct;

static uint32_t consigne_pot;       /* dernière position du potentiomètre (%) */
static uint32_t prochain_sens;      /* 0 : prochain départ en avant           */
static uint32_t rampe_compteur, clignote_compteur, clignote_phase;
static etat_vehicule_t expose;

static uint32_t mode;
static uint32_t cause;
static uint32_t plafond_pct;
static uint32_t drapeaux;

static uint32_t limitation_sw3;
static uint32_t limitation_env;

static const uint8_t etat_vers_del[4]  = { LED_ROUGE, LED_VERTE, LED_BLEUE, LED_ROUGE };
static const uint8_t etat_vers_dir[5]  = { MOTOR_ARRET, MOTOR_AVANT, MOTOR_ARRIERE, MOTOR_ARRET, MOTOR_ARRET };
static const uint8_t etat_vers_bips[5] = { 1u, 1u, 2u, 0u, 1u };

static void entree_etat(uint32_t nouvel_etat)
{
    etat = nouvel_etat;
    compteur_transitions++;
    pwm_pct = 0u;                               /* la rampe repart de 0        */
    rampe_compteur = 0u;
    (void)motor_set_dir(etat_vers_dir[nouvel_etat]);  /* accepté : CCR1 = 0   */
    if (nouvel_etat == ETAT_MARCHE_AVANT || nouvel_etat == ETAT_MARCHE_ARRIERE) {
        consigne_pct = (consigne_pot > plafond_pct) ? plafond_pct: consigne_pot;            /* prise en compte au départ   */
    } else {
        consigne_pct = 0u;
    }
    buzzer_bip(etat_vers_bips[nouvel_etat]);
}

static void maj_limitation(void)
{
    if (limitation_sw3 || limitation_env) {
        plafond_pct = LIMITATION_PCT;
        drapeaux |= DRAPEAU_LIMITATION;
    }
    else {
        plafond_pct = 100u;
        drapeaux &= ~DRAPEAU_LIMITATION;
    }

    if (etat == ETAT_MARCHE_AVANT || etat == ETAT_MARCHE_ARRIERE) {
        consigne_pct = (consigne_pot > plafond_pct)
                       ? plafond_pct
                       : consigne_pot;
    }
}

void fsm_init(void)
{
    touch_enabled = 0u;
    compteur_transitions = 0u;
    consigne_pot = 0u;
    prochain_sens = 0u;
    clignote_compteur = clignote_phase = 0u;
    expose.vitesse_rpm_q16 = 0u;
    expose.sens = SENS_IMMOBILE;

    mode = MODE_MANUEL;
    cause = CAUSE_AUCUNE;
    plafond_pct = 100u;
    drapeaux = 0u;

    limitation_sw3 = 0u;
    limitation_env = 0u;

    (void)motor_set_dir(MOTOR_ARRET);
    etat = ETAT_ARRET;
    pwm_pct = 0u;
    consigne_pct = 0u;
    compteur_transitions = 0u;                  /* fsm_init ne compte pas      */
    fsm_sorties();
}

void fsm_traiter(const evq_event_t *e)
{
    switch (e->type) {
    case EV_ESTOP:
        motor_stop_now();                       /* redondant avec l'ISR        */
        pwm_pct = 0u;
        consigne_pct = 0u;
        buzzer_continu = 1u;
        clignote_compteur = 0u;
        clignote_phase = 1u;
        if (etat != ETAT_ARRET_URGENCE) {
            etat = ETAT_ARRET_URGENCE;
            compteur_transitions++;
        }
        break;

    case EV_USER:
        if (etat == ETAT_ARRET) {
            entree_etat(prochain_sens ? ETAT_MARCHE_ARRIERE : ETAT_MARCHE_AVANT);
            prochain_sens ^= 1u;
        } else if (etat == ETAT_MARCHE_AVANT || etat == ETAT_MARCHE_ARRIERE) {
            entree_etat(ETAT_ARRET);
        }
        /* ARRÊT_URGENCE : User ignoré (E9) */
        else if (etat == ETAT_ARRET_EVENEMENT) {
            drapeaux &= ~DRAPEAU_OBSTACLE;
            cause = CAUSE_AUCUNE;
            entree_etat(ETAT_ARRET);
        }
        break;

    case EV_TOUCH:
        if (etat == ETAT_ARRET_URGENCE) {
            if (button_raw(BTN_ESTOP) == 0u) {  /* acquittement (E9)           */
                buzzer_continu = 0u;
                entree_etat(ETAT_ARRET);
            }
        } else {
            touch_enabled ^= 1u;                /* laboratoire 1, pour le lab. 4 */
            buzzer_bip(1u);
        }
        break;

    case EV_CONSIGNE:
        consigne_pot = (e->valeur > 100u) ? 100u : e->valeur;
        if (etat == ETAT_MARCHE_AVANT || etat == ETAT_MARCHE_ARRIERE) {
            consigne_pct = (consigne_pot > plafond_pct) ? plafond_pct: consigne_pot;        /* suivi en marche (E5)        */
        }
        break;

    case EV_VITESSE:
    	if (consigne_pct <= plafond_pct){
    		expose.vitesse_rpm_q16 = enc_fronts_vers_rpm_q16(e->valeur);  /* E3 */
    	} else{
    		expose.vitesse_rpm_q16 = enc_fronts_vers_rpm_q16(plafond_pct);
    	}
        expose.sens = sens_mesure;
        break;

    case EV_TOUCHE:
        if (!touch_enabled || etat == ETAT_ARRET_URGENCE) {
            break;
        }
        if (e->valeur == 0u) {
            plafond_pct = 100u;
        } else if (e->valeur <= 9u){
        	plafond_pct = e ->valeur * 10u;
        } else if (e->valeur == 11u){
        	if (mode == MODE_AUTONOME){
        		mode = MODE_MANUEL;
        	} else{
        		mode = MODE_AUTONOME;
        	}
        } else{
        	break;
        }
        buzzer_bip(1u);
        break;

    case EV_PIR:
        drapeaux |= DRAPEAU_OBSTACLE;
        cause = CAUSE_OBSTACLE;

        if(etat != ETAT_ARRET_URGENCE)
        {
        	entree_etat(ETAT_ARRET_EVENEMENT);
        }
        break;

    case EV_COMMUT:

        /*if(mode != MODE_AUTONOME)
        {
            break;
        }*/

        switch(e->valeur)
        {
        case SW_FEU:
            drapeaux |= DRAPEAU_FEU;
            cause = CAUSE_FEU;
            entree_etat(ETAT_ARRET_EVENEMENT);
            break;

        case SW_OBSTACLE:
            drapeaux |= DRAPEAU_OBSTACLE;
            cause = CAUSE_OBSTACLE;
            entree_etat(ETAT_ARRET_EVENEMENT);
            break;

        case SW_LIMITATION:
            /* SW3 activé */
            limitation_sw3 = 1u;
            maj_limitation();
            break;

        case SW_LIMITATION + 8u:
            /* SW3 désactivé */
            limitation_sw3 = 0u;
            maj_limitation();
            break;

        case SW_FIN:
            drapeaux |= DRAPEAU_FIN;
            cause = CAUSE_FIN;
            entree_etat(ETAT_ARRET);
            break;

        case SW_DEFAUT:
            drapeaux |= DRAPEAU_DEFAUT;
            cause = CAUSE_DEFAUT;
            entree_etat(ETAT_ARRET_EVENEMENT);
            break;

        default:
            break;
        }
        break;

        case EV_ENV:

            if (e->valeur >= HUM_SEUIL_PCT) {
                limitation_env = 1u;
            }
            else if (e->valeur < (HUM_SEUIL_PCT - HUM_HYSTERESIS_PCT)) {
                limitation_env = 0u;
            }

            maj_limitation();
            break;

        case EV_DEFAUT:

            drapeaux |= DRAPEAU_DEFAUT;
            cause = CAUSE_DEFAUT;

            if(etat != ETAT_ARRET_URGENCE)
            {
                entree_etat(ETAT_ARRET_EVENEMENT);
            }

            break;

    default:
        break;
    }
}

static void rampe(void)
{
    if (etat != ETAT_MARCHE_AVANT && etat != ETAT_MARCHE_ARRIERE) {
        return;
    }
    if (++rampe_compteur < RAMPE_PAS_MS) {
        return;
    }
    rampe_compteur = 0u;
    if (pwm_pct < consigne_pct) {
        pwm_pct++;
    } else if (pwm_pct > consigne_pct) {
        pwm_pct--;
    } else {
        return;
    }
    (void)motor_set_pwm(pwm_pct);
}

void fsm_sorties(void)
{
    rampe();
    if (etat == ETAT_ARRET_URGENCE) {
        if (++clignote_compteur >= CLIGNOTEMENT_DEMI_MS) {
            clignote_compteur = 0u;
            clignote_phase ^= 1u;
        }
        led_set(clignote_phase ? LED_ROUGE : LED_AUCUNE);
    } else if (etat <= ETAT_MARCHE_ARRIERE) {
        led_set(etat_vers_del[etat]);
    }
    else if (etat == ETAT_ARRET_EVENEMENT) {
        led_set(LED_ROUGE);
    }
    buzzer_step();
}

const etat_vehicule_t *fsm_etat(void)
{
    expose.etat = etat;
    expose.consigne_pct = consigne_pct;
    expose.pwm_pct = pwm_pct;
    expose.transitions = compteur_transitions;

    expose.mode = mode;
    expose.cause = cause;
    expose.plafond_pct = plafond_pct;
    expose.drapeaux = drapeaux;

    return &expose;
}

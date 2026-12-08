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
#include "automate_gen.h"
#include "projet.h"
#include "surv.h"

/* variables déclarées extern volatile dans lab1.h / lab2.h */
volatile uint32_t etat;
volatile uint32_t touch_enabled;
volatile uint32_t compteur_transitions;
volatile uint32_t consigne_pct;
volatile uint32_t pwm_pct;
volatile uint32_t val;
static uint32_t consigne_pot;       /* dernière position du potentiomètre (%) */
static uint32_t prochain_sens;      /* 0 : prochain départ en avant           */
static uint32_t rampe_compteur, clignote_compteur, clignote_phase;
static etat_vehicule_t expose;

static uint32_t mode;
static uint32_t cause;

static auto_etat_t auto_etat = AUTO_ETAT_INIT;
static auto_sorties_t auto_sorties;

static uint32_t plafond_pct;
static uint32_t drapeaux;

static uint32_t limitation_sw3;
static uint32_t limitation_env;

static uint32_t pwm_regulateur = 0u;
static uint8_t regulateur_actif = 0u;

static uint32_t buzzer_compteur = 0u;

static uint32_t plafond_touche_pct;

static uint8_t obstacle_sw2_actif = 0u;
static uint8_t obstacle_pir_actif = 0u;

volatile uint32_t debug_dir = 99u;
volatile uint32_t debug_entree = 0u;
volatile uint32_t debug_etat = 99u;
volatile uint32_t debug_rampe = 0u;
volatile uint32_t debug_pwm = 99u;

static const uint8_t etat_vers_del[4]  = { LED_ROUGE, LED_VERTE, LED_BLEUE, LED_ROUGE };
static const uint8_t etat_vers_dir[7]  = { MOTOR_ARRET, MOTOR_AVANT, MOTOR_ARRIERE, MOTOR_ARRET, MOTOR_ARRET, MOTOR_ARRET, MOTOR_ARRET };
static const uint8_t etat_vers_bips[7] = { 1u, 1u, 2u, 0u, 1u , 0u, 1u};

static void entree_etat(uint32_t nouvel_etat)
{
	debug_entree++;

    etat = nouvel_etat;
    compteur_transitions++;
    pwm_pct = 0u;                               /* la rampe repart de 0        */
    regulateur_actif = 0u;
    pwm_regulateur = 0u;
    rampe_compteur = 0u;
    debug_etat = nouvel_etat;
    debug_dir = motor_set_dir(etat_vers_dir[nouvel_etat]); /* accepté : CCR1 = 0   */
    if (nouvel_etat == ETAT_MARCHE_AVANT || nouvel_etat == ETAT_MARCHE_ARRIERE) {
    	uint32_t cible =
    	    (mode == MODE_AUTONOME)
    	    ? CONSIGNE_AUTO_PCT
    	    : consigne_pot;

    	consigne_pct =
    	    (cible > plafond_pct)
    	    ? plafond_pct
    	    : cible;
    } else {
        consigne_pct = 0u;
    }
    buzzer_bip(etat_vers_bips[nouvel_etat]);
}

static void maj_limitation(void)
{
    uint32_t plafond_limite = 100u;

    if (limitation_sw3 || limitation_env) {
        plafond_limite = LIMITATION_PCT;
        drapeaux |= DRAPEAU_LIMITATION;
    }
    else {
        drapeaux &= ~DRAPEAU_LIMITATION;
    }

    plafond_pct = (plafond_touche_pct < plafond_limite)
                ? plafond_touche_pct
                : plafond_limite;

    if (etat == ETAT_MARCHE_AVANT || etat == ETAT_MARCHE_ARRIERE) {
        uint32_t cible = (mode == MODE_AUTONOME)
                       ? CONSIGNE_AUTO_PCT
                       : consigne_pot;

        consigne_pct = (cible > plafond_pct)
                     ? plafond_pct
                     : cible;
    }
}

void fsm_pwm_regule(uint32_t pwm)
{
	if (mode != MODE_AUTONOME) {
	        regulateur_actif = 0u;
	        pwm_regulateur = 0u;
	        return;
	    }

	if (pwm > 100u) {
        pwm = 100u;
    }

    pwm_regulateur = pwm;
    regulateur_actif = 1u;
}

static void auto_appliquer(auto_entree_t entree)
{
    auto_etat = automate_transition(
        auto_etat,
        entree,
        &auto_sorties
    );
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

    plafond_touche_pct = 100u;

    drapeaux = 0u;

    limitation_sw3 = 0u;
    limitation_env = 0u;

    obstacle_sw2_actif = 0u;
    obstacle_pir_actif = 0u;

    (void)motor_set_pwm(0u);
    (void)motor_set_dir(MOTOR_ARRET);
    etat = ETAT_INIT;
    pwm_pct = 0u;
    consigne_pct = 0u;

    compteur_transitions = 0u;                  /* fsm_init ne compte pas      */

    auto_etat = AUTO_ETAT_INIT;
    /*auto_etat = automate_transition(
        auto_etat,
        AUTO_ENTREE_INITIALISATION,
        &auto_sorties
    );*/

    fsm_sorties();
}

void fsm_initialisation_resultat(uint32_t ok)
{
    if (etat != ETAT_INIT) {
        return;
    }

    if (ok) {
        auto_appliquer(AUTO_ENTREE_INITIALISATION);
        entree_etat(ETAT_ARRET);
    } else {
        cause = CAUSE_DEFAUT;
        drapeaux |= DRAPEAU_DEFAUT;
        auto_appliquer(AUTO_ENTREE_DEFAUT);
        entree_etat(ETAT_DEFAUT);
    }
}

void fsm_traiter(const evq_event_t *e)
{
    switch (e->type) {
    case EV_ESTOP:
        motor_stop_now();                       /* redondant avec l'ISR        */
        auto_appliquer(AUTO_ENTREE_ESTOP);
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

            /* Empêcher le démarrage si un obstacle est toujours actif */
            if (obstacle_pir_actif || obstacle_sw2_actif) {
                break;
            }

            if (mode == MODE_AUTONOME) {
                auto_appliquer(AUTO_ENTREE_DEMARRER_AUTONOME);
            } else {
                auto_appliquer(AUTO_ENTREE_DEMARRER_MANUEL);
            }

            entree_etat(prochain_sens ? ETAT_MARCHE_ARRIERE : ETAT_MARCHE_AVANT);
            prochain_sens ^= 1u;

        } else if (etat == ETAT_MARCHE_AVANT ||
                   etat == ETAT_MARCHE_ARRIERE) {

            auto_appliquer(AUTO_ENTREE_ARRET_USER);
            entree_etat(ETAT_ARRET);
        }

        /* ARRET_URGENCE : User ignoré (E9) */
        break;

    case EV_TOUCH:
        if (etat == ETAT_ARRET_URGENCE) {
            if (button_raw(BTN_ESTOP) == 0u) {  /* acquittement (E9)           */
                buzzer_continu = 0u;
                auto_appliquer(AUTO_ENTREE_ACQUIT_URGENCE);
                entree_etat(ETAT_ARRET);
            }
        } else {
            touch_enabled ^= 1u;                /* laboratoire 1, pour le lab. 4 */

            if (touch_enabled) {
                drapeaux |= DRAPEAU_TOUCH;
            }
            else {
                drapeaux &= ~DRAPEAU_TOUCH;
            }
            buzzer_bip(1u);
        }
        break;

    case EV_CONSIGNE:
        consigne_pot = (e->valeur > 100u) ? 100u : e->valeur;
        if (etat == ETAT_MARCHE_AVANT || etat == ETAT_MARCHE_ARRIERE) {
        	uint32_t cible =
        	        (mode == MODE_AUTONOME)
        	        ? CONSIGNE_AUTO_PCT
        	        : consigne_pot;

        	    consigne_pct =
        	        (cible > plafond_pct)
        	        ? plafond_pct
        	        : cible;
        }
        break;

    case EV_VITESSE:
    	expose.vitesse_rpm_q16 = enc_fronts_vers_rpm_q16(e->valeur);  /* E3 */
        expose.sens = sens_mesure;
        break;

    case EV_TOUCHE:
        if (!touch_enabled || etat == ETAT_ARRET_URGENCE) {
            break;
        }

        if (e->valeur == TOUCHE_FN) {

            if (etat == ETAT_ARRET_EVENEMENT|| etat == ETAT_DEFAUT) {

            	if (cause == CAUSE_FEU && (drapeaux & DRAPEAU_FEU)) {
            	    break;
            	}

            	if (cause == CAUSE_OBSTACLE &&
            	        (drapeaux & DRAPEAU_OBSTACLE)) {
            	        break;
            	    }

            	if (cause == CAUSE_DEFAUT) {
            	    surv_acquitter();

            	    if (surv_code() != DEFAUT_AUCUN) {
            	        break;
            	    }

            	    auto_appliquer(AUTO_ENTREE_ACQUIT_DEFAUT);
            	} else if (cause == CAUSE_THERMIQUE) {

            	    if (surv_thermique() != SURV_THERM_NORMAL) {
            	        break;
            	    }

            	    auto_appliquer(AUTO_ENTREE_ACQUIT_EVENEMENT);

            	} else {
            	    auto_appliquer(AUTO_ENTREE_ACQUIT_EVENEMENT);
            	}

                cause = CAUSE_AUCUNE;
                drapeaux &= ~(DRAPEAU_FEU |
                              DRAPEAU_OBSTACLE |
                              DRAPEAU_DEFAUT |
                              DRAPEAU_FIN);

                entree_etat(ETAT_ARRET);
            }

            break;
        }

        val = e->valeur;
        if (e->valeur == 0u) {
        	plafond_touche_pct = 100u;
            maj_limitation();
        } else if (e->valeur <= 9u) {
        	plafond_touche_pct = e->valeur * 10u;
            maj_limitation();
        } else if (e->valeur == TOUCHE_NEXT) {

            // Le changement de mode est permis uniquement à l'arrêt normal.
            if (etat != ETAT_ARRET) {
                break;
            }

            mode = (mode == MODE_AUTONOME) ? MODE_MANUEL : MODE_AUTONOME;

            auto_appliquer(AUTO_ENTREE_CHANGER_MODE);

            uint32_t cible = (mode == MODE_AUTONOME)
                           ? CONSIGNE_AUTO_PCT
                           : consigne_pot;

            consigne_pct = (cible > plafond_pct) ? plafond_pct : cible;

        } else {
            break;}

        buzzer_bip(1u);;
        break;

    case EV_PIR:

        if (e->valeur != 0u) {
            /* PIR actif : mouvement détecté */
            obstacle_pir_actif = 1u;

            drapeaux |= DRAPEAU_OBSTACLE;

            if (etat == ETAT_MARCHE_AVANT ||
                etat == ETAT_MARCHE_ARRIERE) {

                cause = CAUSE_OBSTACLE;
                auto_appliquer(AUTO_ENTREE_OBSTACLE);
                entree_etat(ETAT_ARRET_EVENEMENT);
            }
        }
        else {
            /* PIR inactif : aucun mouvement détecté */
            obstacle_pir_actif = 0u;

            /* SW2 peut encore maintenir l'obstacle actif */
            if (obstacle_sw2_actif == 0u) {
                drapeaux &= ~DRAPEAU_OBSTACLE;
            }
        }

        break;
    case EV_COMMUT:

        if(mode != MODE_AUTONOME)
        {
            break;
        }

        switch(e->valeur)
        {
        case SW_FEU:
            drapeaux |= DRAPEAU_FEU;
            cause = CAUSE_FEU;
            auto_appliquer(AUTO_ENTREE_FEU);
            entree_etat(ETAT_ARRET_EVENEMENT);
            break;

            obstacle_sw2_actif = 1u;

        case SW_OBSTACLE:
                drapeaux |= DRAPEAU_OBSTACLE;
                cause = CAUSE_OBSTACLE;

                auto_appliquer(AUTO_ENTREE_OBSTACLE);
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
            auto_appliquer(AUTO_ENTREE_FIN);
            entree_etat(ETAT_ARRET_EVENEMENT);
            break;

        case SW_DEFAUT:
            drapeaux |= DRAPEAU_DEFAUT;
            cause = CAUSE_DEFAUT;
            auto_appliquer(AUTO_ENTREE_DEFAUT);
            entree_etat(ETAT_DEFAUT);
            break;

        case SW_FEU + 8u:
            /* SW1 désactivé : feu éteint */
            drapeaux &= ~DRAPEAU_FEU;
            break;

        case SW_OBSTACLE + 8u:
            obstacle_sw2_actif = 0u;

            if (obstacle_pir_actif == 0u) {
                drapeaux &= ~DRAPEAU_OBSTACLE;
            }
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


        case EV_THERMIQUE:
            cause = CAUSE_THERMIQUE;
            auto_appliquer(AUTO_ENTREE_THERMIQUE);

            if (etat != ETAT_ARRET_URGENCE) {
                entree_etat(ETAT_ARRET_EVENEMENT);
            }
            break;

        case EV_DEFAUT:

            drapeaux |= DRAPEAU_DEFAUT;
            cause = CAUSE_DEFAUT;
            auto_appliquer(AUTO_ENTREE_DEFAUT);

            if(etat != ETAT_ARRET_URGENCE)
            {
                entree_etat(ETAT_DEFAUT);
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
    debug_rampe++;
    if (pwm_pct < consigne_pct) {
        pwm_pct++;
    } else if (pwm_pct > consigne_pct) {
        pwm_pct--;
    } else {
        return;
    }
    debug_pwm = motor_set_pwm(pwm_pct);
}

	void fsm_sorties(void)
	{
		if (etat == ETAT_MARCHE_AVANT || etat == ETAT_MARCHE_ARRIERE) {
			if (regulateur_actif) {
				pwm_pct = pwm_regulateur;
				motor_set_pwm(pwm_pct);
			} else {
				rampe();
			}
		} else {
			regulateur_actif = 0u;
			pwm_regulateur = 0u;
			rampe();
		}

		if (etat == ETAT_ARRET_URGENCE ||
			etat == ETAT_ARRET_EVENEMENT ||
			etat == ETAT_DEFAUT) {

			if (++clignote_compteur >= CLIGNOTEMENT_DEMI_MS) {
				clignote_compteur = 0u;
				clignote_phase ^= 1u;
			}

			if (etat == ETAT_ARRET_EVENEMENT) {
				if (cause == CAUSE_OBSTACLE) {
					led_set(DEL_R2);
				} else if (cause == CAUSE_FEU) {
					led_set(DEL_R1);
				} else if (cause == CAUSE_THERMIQUE) {
					led_set(clignote_phase ? DEL_R3 : LED_AUCUNE);
				} else {
					led_set(clignote_phase ? LED_ROUGE : LED_AUCUNE);
				}
			} else if (etat == ETAT_DEFAUT) {
				led_set(clignote_phase ? (LED_ROUGE | DEL_R3): LED_AUCUNE);
			} else {
				led_set(clignote_phase ? LED_ROUGE : LED_AUCUNE);
			}

		} else if (etat <= ETAT_MARCHE_ARRIERE) {
			clignote_compteur = 0u;
			clignote_phase = 0u;
			led_set(etat_vers_del[etat]);
		}

		buzzer_step();

		if (etat == ETAT_ARRET_EVENEMENT) {
			if (cause == CAUSE_OBSTACLE || cause == CAUSE_THERMIQUE) {
				if (++buzzer_compteur >= 1000u) {
					buzzer_compteur = 0u;
					buzzer_bip(1u);
				}
			} else {
				buzzer_compteur = 0u;
			}
		} else {
			buzzer_compteur = 0u;
		}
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

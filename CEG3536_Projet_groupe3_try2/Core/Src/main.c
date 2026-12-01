/* ---------------------------------------------------------------------------
 * main.c — programme principal en C (CEG 3536, laboratoire 3) — CORRIGÉ
 *
 * Remplace main.s : initialise la couche assembleur (laboratoires 1 et 2),
 * puis les pilotes C (ADC/DMA, LPUART1, DWT), et exécute une boucle cadencée
 * par tick_1ms (E1, E10) :
 *   production d'événements (boutons, E-Stop, encodeur, consigne, télémétrie)
 *   -> consommation par la machine à états -> sorties -> émission série.
 * Commandes série facultatives (un caractère) : z = remise à zéro des
 * compteurs ; t = 40 événements de test (saturation de la file, E12) ;
 * q = autotest de la file (E11) ; b = banc de comparaison L3-A (en ARRÊT).
 * ------------------------------------------------------------------------- */
#include "stm32l552xx.h"
#include "lab3.h"
#include "evq.h"
#include "evq_test.h"
#include "acq.h"
#include "adc_dma.h"
#include "telem.h"
#include "fsm.h"
#include "bench_l3a.h"

#include "lab4.h"
#include "i2c.h"
#include "ioexp.h"
#include "lcd.h"
#include "touchpad.h"
#include "spi.h"
#include "env.h"
#include "tableau.h"

/* tampon DMA : ADC_N_MOY échantillons par voie, entrelacés IN1, IN2, ... */
static volatile uint16_t tampon_adc[ADC_N_VOIES * ADC_N_MOY];
static acq_t acq_pot;      /* potentiomètre : 0..100 %                        */
static acq_t acq_temp;     /* température : dixièmes de degré Celsius         */
static ioexp_t x_del;
static ioexp_t x_commut;

static uint8_t commut_candidat = 0xFFu;
static uint8_t commut_stable = 0xFFu;
static uint32_t commut_changement_ms = 0u;
static uint32_t periode_commut = 0u;
static uint8_t commut_initialise = 0u;

volatile uint32_t compteur_pas;          /* passages dans la boucle (watch)    */

uint16_t tp_avant = 0u;
uint16_t tp_apres;

void SystemInit(void)
{
    /* horloge MSI 4 MHz de la réinitialisation : rien à faire (HORLOGE_HZ_C) */
}

static void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0u;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void reponse_u32(const char *etiquette, uint32_t v)
{
    char ligne[48];
    char *p = ligne;
    while (*etiquette) *p++ = *etiquette++;
    p = telem_fmt_u32(p, v);
    *p++ = '\r'; *p++ = '\n'; *p = '\0';
    telem_put(ligne);
}

int main(void)
{
    uint32_t fenetre = 0u, periode_telem = 0u;
    int32_t  derniere_consigne = -1;
    evq_event_t e;

    env_mesure_t mesure_env;

    /* couche assembleur (sorties en état sûr avant les interruptions) */
    gpio_init();
    buzzer_init();
    motor_init();
    encoder_init();
    estop_init();
    systick_init(1000u);
    /* couche C */
    dwt_init();
    evq_init();
    adc_dma_init(tampon_adc, ADC_N_MOY);
    /* potentiomètre : % = mv x 100 / 3300 ; version 2 : zone morte 3 %, hystérésis 2 */
    acq_init(&acq_pot, &tampon_adc[0], ADC_N_VOIES, ADC_N_MOY, 100, (int32_t)ADC_VREF_MV, 0);
    acq_config_filtre(&acq_pot, CONSIGNE_HYSTERESIS, POT_ZONE_MORTE_PCT, 0, 100);
    /* température : t10 = (mv - MV_REF) x (-10900) / 1000 ... en dixièmes :
     * t10 = mv x (-10000) / 10900 + (C10_REF + MV_REF x 10000 / 10900)        */
    acq_init(&acq_temp, &tampon_adc[1], ADC_N_VOIES, ADC_N_MOY,
             -10000, -TEMP_PENTE_UV_PAR_C,
             TEMP_C10_REF + (TEMP_MV_REF * 10000) / (-TEMP_PENTE_UV_PAR_C));
    telem_init(TELEM_BAUDS);
    fsm_init();

    /*initialisations lab4  */
    i2c_init();
    spi_init();
    exti_l4_init();

    ioexp_init(&x_del, I2C_ADR_DEL);
    ioexp_init(&x_commut, I2C_ADR_COMMUT);
    ioexp_ecrire(&x_commut, 0xFFu);

    tp_init();
    lcd_init();
    tableau_init();
    env_init();

    telem_entete();

    for (;;) {
        if (tick_1ms == 0u) {
            continue;                                   /* attente du tick    */
        }
        tick_1ms = 0u;
        compteur_pas++;
        uint32_t t = ticks_ms;

        /* Mise à jour du capteur environnemental */
        env_step();

        /* Envoyer une nouvelle mesure d'humidité à la FSM */
        if (env_mesure(&mesure_env) && mesure_env.valide) {
            evq_push(EV_ENV, mesure_env.h_x10 / 10u, t);
        }

        /* Lecture des commutateurs toutes les 10 ms */
        if (++periode_commut >= COMMUT_PERIODE_MS) {
            periode_commut = 0u;

            uint8_t lecture;

            if (ioexp_lire(&x_commut, &lecture)) {

                /* Première lecture : établir l'état initial */
            	if (!commut_initialise) {
            	    commut_candidat = lecture;
            	    commut_stable = lecture;
            	    commut_changement_ms = t;
            	    commut_initialise = 1u;

            	    /* SW3 est déjà activé au démarrage*/
            	    if ((lecture & (1u << (SW_LIMITATION - 1u))) == 0u) {
            	        evq_push(EV_COMMUT, SW_LIMITATION, t);
            	    }
            	}

                /* Un changement est détecté */
                else if (lecture != commut_candidat) {
                    commut_candidat = lecture;
                    commut_changement_ms = t;
                }

                /* Le changement est stable depuis 30 ms */
                else if ((commut_candidat != commut_stable) &&
                         ((t - commut_changement_ms) >= COMMUT_ANTIREBOND_MS)) {

                    uint8_t ancien = commut_stable;
                    commut_stable = commut_candidat;



                    /* Détecter les commutateurs qui viennent d'être activés */
                    /* Détecter les changements des commutateurs */
                    for (uint8_t i = 0u; i < 8u; i++) {
                        uint8_t masque = (uint8_t)(1u << i);

                    /* SW3 : détecter activation ET désactivation */
                        if (i == (SW_LIMITATION - 1u)) {

                            if ((ancien & masque) && !(commut_stable & masque)) {
                                /* SW3 activé : passage de 1 à 0 */
                                evq_push(EV_COMMUT, SW_LIMITATION, t);
                            }
                            else if (!(ancien & masque) && (commut_stable & masque)) {
                                /* SW3 désactivé : passage de 0 à 1 */
                                evq_push(EV_COMMUT, SW_LIMITATION + 8u, t);
                            }


                        /* Les autres commutateurs : comportement actuel */
                        else if ((ancien & masque) && !(commut_stable & masque)) {
                            evq_push(EV_COMMUT, i + 1u, t);
                        }
                    }
                    }
                }
            }
        }

        /* --- producteurs d'événements --- */
        if (button_pressed(BTN_USER))  { evq_push(EV_USER, 0u, t); }
        if (button_pressed(BTN_TOUCH)) { evq_push(EV_TOUCH, 0u, t); }
        if (estop_flag) {
            estop_flag = 0u;
            motor_stop_now();                           /* redondant avec l'ISR */
            evq_push(EV_ESTOP, 0u, t);
        }
        if (pir_flag)
        {
            pir_flag = 0u;
            evq_push(EV_PIR, 0u, pir_t_ms);
        }
        if (++fenetre >= FENETRE_VITESSE_MS) {
            fenetre = 0u;
            uint32_t fronts = encoder_read(&sens_mesure);
            evq_push(EV_VITESSE, fronts, t);
        }
        int32_t c = acq_valeur(&acq_pot);
        if (c != derniere_consigne) {
            derniere_consigne = c;
            evq_push(EV_CONSIGNE, (uint32_t)c, t);
        }
        if (++periode_telem >= TELEM_PERIODE_MS) {
            periode_telem = 0u;
            evq_push(EV_TELEM, 0u, t);
        }
        adc_dma_step();

        /* --- commandes série facultatives --- */
        int rx = telem_rx();
        if (rx == 'z') {
            evq_init();
            derniere_consigne = -1;
            telem_put("Z,ok\r\n");
        } else if (rx == 't') {
            for (uint32_t i = 0u; i < 40u; i++) { evq_push(EV_TEST, i, t); }
        } else if (rx == 'q') {
            reponse_u32("Q,echecs=", evq_autotest());
        } else if (rx == 'b') {
            if (etat == ETAT_ARRET) {
                reponse_u32("B,ecarts=", bench_l3a());
                reponse_u32("B,cycles_asm=", bench_cycles_asm);
                reponse_u32("B,cycles_c=", bench_cycles_c);
            } else {
                telem_put("B,refuse (ARRET requis)\r\n");
            }
        } else if (rx == 'a') {
            reponse_u32("A,pot_brut=", acq_brut(&acq_pot));
            reponse_u32("A,pot_mv=", acq_mv(&acq_pot));
            reponse_u32("A,temp_brut=", acq_brut(&acq_temp));
            reponse_u32("A,temp_mv=", acq_mv(&acq_temp));
            reponse_u32("A,tours_dma=", adc_dma_tours());
        }

        if (thi_flag)
        {
            thi_flag = 0u;

            if (tp_lire(&tp_apres))
            {
                int32_t touche = tp_touche(tp_avant, tp_apres);

                if (touche >= 0)
                {
                    evq_push(EV_TOUCHE, (uint32_t)touche, t);
                }

                tp_avant = tp_apres;
            }
        }

        /* --- consommateur : machine à états --- */
        while (evq_pop(&e)) {
            if (e.type == EV_TELEM) {
                telem_trame(fsm_etat(), acq_valeur(&acq_temp), evq_total(), evq_debordements());
            } else {
                fsm_traiter(&e);
            }
        }
        fsm_sorties();
        tableau_step();
        telem_step();
        lcd_step();
    }
}

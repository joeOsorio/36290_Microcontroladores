/*
 * SOLUCION - Ejercicio 2: Atenuador con modo respiracion (Timer2 PWM + Timer0 + ADC 8 bits + boton)
 * ATmega2560 @ 16 MHz
 *
 * LED:           OC2B = PH6 (D9)
 * Potenciometro: ADC8 = PK0 (A8)
 * Boton MODO:    PE5 (D3) a GND, pull-up interno
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

#define BTN_BIT PE5

volatile uint32_t ms_ticks = 0;

/* (10 pts) ADC a 8 bits (ADLAR) con AVCC y N = 128 */
void ADC_Init(void)
{
    ADMUX  = (1 << REFS0) | (1 << ADLAR);                               /* 0x60 */
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);  /* 0x87 */
    DIDR2  = (1 << ADC8D);
}

/* (10 pts) Lee el canal 0..15 y regresa 8 bits (solo ADCH) */
uint8_t ADC_Read8(uint8_t ch)
{
    ADMUX = (ADMUX & 0xE0) | (ch & 0x07);
    if (ch & 0x08)
        ADCSRB |=  (1 << MUX5);
    else
        ADCSRB &= ~(1 << MUX5);

    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC))
        ;
    return ADCH;
}

/* (15 pts) Timer2 Fast PWM (modo 3, TOP = 0xFF), no invertido en OC2B, ~976 Hz
 * f = F_CPU / (N * 256) = 16e6 / (64 * 256) = 976.56 Hz   -> N = 64 (CS22 en el Timer2)
 */
void Timer2_PWM_Init(void)
{
    DDRH  |= (1 << PH6);                                        /* OC2B salida */
    TCCR2A = (1 << COM2B1) | (1 << WGM21) | (1 << WGM20);       /* 0x23 */
    TCCR2B = (1 << CS22);                                       /* N = 64, WGM22 = 0   0x04 */
    OCR2B  = 0;
}

/* (10 pts) duty 0..255. Con Fast PWM, OCR2B = 0 todavia deja un pulso de 1 tick:
 * para apagar de verdad se desconecta OC2B y se deja el pin en 0. */
void Timer2_SetDuty(uint8_t duty)
{
    if (duty == 0) {
        TCCR2A &= ~(1 << COM2B1);
        PORTH  &= ~(1 << PH6);
    } else {
        OCR2B   = duty;
        TCCR2A |= (1 << COM2B1);
    }
}

/* (10 pts) Timer0 CTC 1 ms: OCR0A = 16e6 * 1e-3 / 64 - 1 = 249 */
void Timer0_Init(void)
{
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = 249;
    TIMSK0 = (1 << OCIE0A);
}

ISR(TIMER0_COMPA_vect)
{
    ms_ticks++;
}

/* (5 pts) lectura atomica: 32 bits no se leen en una sola instruccion */
uint32_t millis(void)
{
    uint32_t t;
    uint8_t sreg = SREG;
    cli();
    t = ms_ticks;
    SREG = sreg;
    return t;
}

/* (15 pts) Anti-rebote no bloqueante de 20 ms. Regresa 1 UNA vez por cada pulsacion. */
uint8_t checkButton(void)
{
    static uint8_t  crudo_ant = 0;
    static uint8_t  estable   = 0;
    static uint32_t t_cambio  = 0;
    uint8_t crudo = (PINE & (1 << BTN_BIT)) ? 0 : 1;   /* 1 = presionado */

    if (crudo != crudo_ant) {               /* hubo rebote o cambio: reinicia la ventana */
        crudo_ant = crudo;
        t_cambio  = millis();
    } else if ((millis() - t_cambio) >= 20 && crudo != estable) {
        estable = crudo;                    /* 20 ms sin cambios: es valido */
        if (estable)
            return 1;                       /* solo en la pulsacion, no al soltar */
    }
    return 0;
}

/* (25 pts) */
int main(void)
{
    uint8_t  modo = 0;          /* 0 = manual (pot), 1 = respiracion */
    uint8_t  duty = 0;
    int8_t   paso = 1;
    uint32_t t_adc = 0, t_resp = 0;

    DDRE  &= ~(1 << BTN_BIT);
    PORTE |=  (1 << BTN_BIT);   /* pull-up */

    ADC_Init();
    Timer2_PWM_Init();
    Timer0_Init();
    sei();

    while (1) {
        if (checkButton())
            modo ^= 1;

        if (modo == 0) {
            if (millis() - t_adc >= 20) {           /* pot cada 20 ms */
                t_adc = millis();
                Timer2_SetDuty(ADC_Read8(8));
            }
        } else {
            if (millis() - t_resp >= 4) {           /* 510 pasos * 4 ms = 2.04 s por ciclo */
                t_resp = millis();
                if (duty == 255) paso = -1;
                if (duty == 0)   paso =  1;
                duty = (uint8_t)(duty + paso);
                Timer2_SetDuty(duty);
            }
        }
    }
}

/*
 * SOLUCION - Ejercicio 5: Posicionador con driver A4988 (Timer2 CTC toggle en OC2A + ADC + Timer0)
 * ATmega2560 @ 16 MHz
 *
 * A4988: STEP = OC2A = PB4 (D10)   DIR = PB5 (D11)   /ENABLE = PB6 (D12, activo en bajo)
 * LED "moviendo": PB7 (D13, LED de la placa)
 * Potenciometro (posicion deseada): ADC8 = PK0 (A8)
 * Motor de 200 pasos/vuelta (1.8 grados), paso completo (MS1..MS3 = 0)
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

/* Cuentas:
 *   500 pasos/s -> la senal STEP es de 500 Hz -> OC2A debe cambiar (toggle) cada 1 ms
 *   CTC toggle: f_OC2A = F_CPU / (2 * N * (1 + OCR2A))
 *     500 = 16e6 / (2 * 64 * (1 + OCR2A))  ->  OCR2A = 249     (N = 64 -> CS22)
 *   1 paso = 2 cambios de OC2A (subida + bajada)
 */
volatile int16_t  posicion = 0;          /* pasos absolutos (0..199)               */
volatile uint16_t toggles_restantes = 0; /* 0 = detenido                           */
volatile int8_t   dir_actual = 1;
volatile uint8_t  flag_100ms = 0;

/* (10 pts) Pines del driver; driver habilitado, motor quieto */
void Stepper_Init(void)
{
    DDRB  |= (1 << PB4) | (1 << PB5) | (1 << PB6) | (1 << PB7);
    PORTB &= ~((1 << PB4) | (1 << PB5) | (1 << PB7));
    PORTB &= ~(1 << PB6);                  /* /ENABLE = 0 -> driver habilitado */
}

/* (15 pts) Timer2 en CTC a 1 ms por compare. OC2A desconectado (no hay pulsos todavia). */
void Timer2_Step_Init(void)
{
    TCCR2A = (1 << WGM21);                 /* CTC, COM2A = 00 (pin como GPIO = 0)  0x02 */
    TCCR2B = (1 << CS22);                  /* N = 64                                0x04 */
    OCR2A  = 249;
    TIMSK2 = 0;
}

/* (20 pts) Inicia un movimiento hacia 'destino' (0..199). Si ya se mueve, no hace nada. */
void Stepper_MoveTo(uint8_t destino)
{
    int16_t delta;
    uint8_t sreg = SREG;

    cli();                                 /* toggles_restantes y posicion son de 16 bits y */
                                           /* los cambia la ISR: se leen con interrupciones off */
    if (toggles_restantes) { SREG = sreg; return; }

    delta = (int16_t)destino - posicion;
    if (delta == 0) { SREG = sreg; return; }

    if (delta > 0) { dir_actual =  1; PORTB |=  (1 << PB5); }
    else           { dir_actual = -1; PORTB &= ~(1 << PB5); delta = -delta; }

    toggles_restantes = (uint16_t)delta * 2;
    PORTB |= (1 << PB7);                   /* LED moviendo */

    TCNT2  = 0;
    TIFR2  = (1 << OCF2A);                 /* limpia bandera vieja (se limpia escribiendo 1) */
    TCCR2A |= (1 << COM2A0);               /* conecta OC2A en toggle -> empiezan los pulsos */
    TIMSK2 = (1 << OCIE2A);
    SREG = sreg;                           /* restaura el estado de I */
}

/* (15 pts) Cuenta los cambios de OC2A; cada 2 cambios = 1 paso */
ISR(TIMER2_COMPA_vect)
{
    toggles_restantes--;
    if ((toggles_restantes & 1) == 0)      /* termino un pulso completo (bajada) */
        posicion += dir_actual;

    if (toggles_restantes == 0) {          /* llego: numero par de toggles -> OC2A quedo en 0 */
        TCCR2A &= ~(1 << COM2A0);
        TIMSK2 = 0;
        PORTB &= ~(1 << PB7);
    }
}

/* (10 pts) ADC 8 bits en ADC8 */
void ADC_Init(void)
{
    ADMUX  = (1 << REFS0) | (1 << ADLAR);
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
    DIDR2  = (1 << ADC8D);
}

uint8_t ADC_Read8(uint8_t ch)
{
    ADMUX = (ADMUX & 0xE0) | (ch & 0x07);
    if (ch & 0x08) ADCSRB |= (1 << MUX5); else ADCSRB &= ~(1 << MUX5);
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC))
        ;
    return ADCH;
}

/* (10 pts) Timer0 CTC 1 ms -> bandera cada 100 ms */
void Timer0_Init(void)
{
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = 249;
    TIMSK0 = (1 << OCIE0A);
}

ISR(TIMER0_COMPA_vect)
{
    static uint8_t ms = 0;
    if (++ms >= 100) {
        ms = 0;
        flag_100ms = 1;
    }
}

/* (20 pts) */
int main(void)
{
    uint8_t destino;
    int16_t dif, pos;

    Stepper_Init();
    ADC_Init();
    Timer2_Step_Init();
    Timer0_Init();
    sei();

    while (1) {
        if (flag_100ms) {
            flag_100ms = 0;

            /* destino = adc * 200 / 256 -> 0..199 pasos (0..358.2 grados) */
            destino = (uint8_t)(((uint16_t)ADC_Read8(8) * 200u) >> 8);

            cli();                         /* posicion es de 16 bits y la cambia la ISR */
            pos = posicion;
            sei();

            dif = (int16_t)destino - pos;
            if (dif >= 2 || dif <= -2)     /* histeresis: ignora el ruido de 1 cuenta */
                Stepper_MoveTo(destino);
        }
    }
}

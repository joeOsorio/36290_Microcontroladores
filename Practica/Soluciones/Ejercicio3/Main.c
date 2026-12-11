/*
 * SOLUCION - Ejercicio 3: Cronometro 0.0 - 9.9 s (Timer2 CTC + 2 displays de 7 segmentos + botones)
 * ATmega2560 @ 16 MHz
 *
 * Display de SEGUNDOS (izq): PORTC  PC0..PC6 = a..g, PC7 = dp  (D37..D30)
 * Display de DECIMAS (der):  PORTL  PL0..PL6 = a..g, PL7 = dp  (D49..D42)
 * Ambos de catodo comun (COM a GND): segmento encendido = 1
 * START/STOP: PE4 (D2)   RESET: PE5 (D3)   (a GND, pull-up interno)
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

/* Cuentas (se dejan escritas como pide el profe):
 *   Base de 4 ms con N = 256: ticks = 16e6 * 4e-3 / 256 = 250  ->  OCR2A = 249   (exacto)
 *   (10 ms no es exacto: N = 1024 -> 156.25 ticks; N = 256 -> 625 > 255)
 *   1 decima = 100 ms = 25 interrupciones
 *   El Timer2 se detiene/arranca solo con CS22:0 (sin tocar TCNT2 ni el modo).
 */
#define T2_CS_256  ((1 << CS22) | (1 << CS21))      /* N = 256 en el Timer2 (110) */

/* (10 pts) TIC() arranca el conteo y TOC() lo detiene sin perder TCNT2 */
#define TIC()  (TCCR2B |= T2_CS_256)
#define TOC()  (TCCR2B &= (uint8_t)~((1 << CS22) | (1 << CS21) | (1 << CS20)))

volatile uint8_t decimas = 0;      /* 0..99 -> s.d */
volatile uint8_t corriendo = 0;
volatile uint8_t flag_20ms = 0;

/* gfedcba, digitos 0..9 (catodo comun) */
static const uint8_t seg_tabla[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

/* (10 pts) */
void InitPorts(void)
{
    DDRC  = 0xFF;  PORTC = 0x00;
    DDRL  = 0xFF;  PORTL = 0x00;
    DDRE  &= ~((1 << PE4) | (1 << PE5));
    PORTE |=  ((1 << PE4) | (1 << PE5));
}

/* (15 pts) Escribe 'digito' (0..9) en el puerto dado; dp = 1 enciende el punto */
void Display7Seg(volatile uint8_t *puerto, uint8_t digito, uint8_t dp)
{
    *puerto = seg_tabla[digito % 10] | (dp ? 0x80 : 0x00);
}

/* (15 pts) CTC con interrupcion cada 4 ms. NO arranca el conteo. */
void Timer2_Stopwatch_Init(void)
{
    TCCR2A = (1 << WGM21);      /* modo 2 CTC, OC2A/OC2B desconectados   0x02 */
    TCCR2B = 0;                 /* sin reloj = detenido                      */
    TCNT2  = 0;
    OCR2A  = 249;
    TIMSK2 = (1 << OCIE2A);
}

/* (15 pts) */
ISR(TIMER2_COMPA_vect)
{
    static uint8_t cnt = 0;
    if (++cnt >= 25) {          /* 25 * 4 ms = 100 ms */
        cnt = 0;
        if (++decimas > 99)
            decimas = 0;        /* 9.9 -> 0.0 y sigue */
    }
}

/* Base de 20 ms para los botones con el Timer0 (para que funcione aun con el cronometro
 * detenido, ya que el Timer2 se para con TOC()). OCR0A = 16e6*1e-3/64 - 1 = 249 */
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
    if (++ms >= 20) {
        ms = 0;
        flag_20ms = 1;
    }
}

/* (5 pts) Reinicia la cuenta (solo tiene efecto con el cronometro detenido) */
void Stopwatch_Reset(void)
{
    if (!corriendo) {
        TCNT2   = 0;
        decimas = 0;
    }
}

/* (20 pts) */
int main(void)
{
    uint8_t ant = 0, act, d;

    InitPorts();
    Timer2_Stopwatch_Init();
    Timer0_Init();
    sei();

    while (1) {
        if (flag_20ms) {                        /* botones muestreados cada 20 ms = anti-rebote */
            flag_20ms = 0;
            act = (uint8_t)(~PINE) & ((1 << PE4) | (1 << PE5));   /* 1 = presionado */

            if ((act & (1 << PE4)) && !(ant & (1 << PE4))) {
                corriendo ^= 1;
                if (corriendo) TIC(); else TOC();
            }
            if ((act & (1 << PE5)) && !(ant & (1 << PE5)))
                Stopwatch_Reset();
            ant = act;
        }

        d = decimas;                            /* 8 bits: lectura atomica */
        Display7Seg(&PORTC, d / 10, 1);         /* segundos con punto decimal */
        Display7Seg(&PORTL, d % 10, 0);         /* decimas */
    }
}

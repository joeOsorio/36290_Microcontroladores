/*
 * SOLUCION - Ejercicio 6 (integrador estilo ordinario): Persiana automatica
 * ADC + Timer0 + Charlieplexing + motor a pasos por puerto + Timer2 PWM (buzzer) + switch
 * ATmega2560 @ 16 MHz
 *
 * Sensor de luz (pot en Wokwi): ADC3 = PF3 (A3)
 * Motor (medio paso):  PC0 = A+ (D37), PC1 = A- (D36), PC2 = B+ (D35), PC3 = B- (D34)
 * Charlieplex 6 LEDs:  L0 = PA0 (D22), L1 = PA1 (D23), L2 = PA2 (D24)
 * SW1 (AUTO):          PE4 (D2), slide switch a GND / 5V
 * Buzzer:              OC2B = PH6 (D9)
 *
 * Respuestas de las preguntas cortas al final del archivo.
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

#define PASOS_TOTAL 400     /* 1 vuelta en medio paso = 360 / 0.9 */
#define T_PASO_MS   5
#define BEEP_MS     200

static const uint8_t secuencia[8] = { 0x01, 0x05, 0x04, 0x06, 0x02, 0x0A, 0x08, 0x09 };
static const uint8_t led_tabla[6][2] = { {0,1}, {1,0}, {1,2}, {2,1}, {0,2}, {2,0} };

volatile int16_t posicion = 0;     /* medios pasos: 0 = abierta, 400 = cerrada */
volatile int16_t objetivo = 0;
volatile uint8_t beep_ms  = 0;
volatile uint8_t flag_250ms = 0;
static   uint8_t idx = 0;

/* ---------- ADC (10 pts) ---------- */
void ADC_Init(void)
{
    ADMUX  = (1 << REFS0);                                              /* AVCC, 10 bits  */
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);  /* N=128 -> 125 kHz */
    DIDR0  = (1 << ADC3D);
}

uint16_t ADC_Read(uint8_t ch)
{
    ADMUX = (ADMUX & 0xE0) | (ch & 0x07);
    if (ch & 0x08) ADCSRB |= (1 << MUX5); else ADCSRB &= ~(1 << MUX5);
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC))
        ;
    return ADC;
}

/* ---------- Charlieplexing (15 pts) ---------- */
void Charlie_SetLed(uint8_t n)
{
    DDRA  &= ~0x07;
    PORTA &= ~0x07;
    if (n == 0 || n > 6)
        return;
    DDRA  |= (1 << led_tabla[n - 1][0]) | (1 << led_tabla[n - 1][1]);
    PORTA |= (1 << led_tabla[n - 1][0]);
}

/* ---------- Motor a pasos (15 pts) ---------- */
void Stepper_Init(void)
{
    DDRC |= 0x0F;
    PORTC = (PORTC & 0xF0) | secuencia[idx];
}

void Stepper_Step(int8_t dir)
{
    idx = (uint8_t)((idx + dir) & 0x07);
    PORTC = (PORTC & 0xF0) | secuencia[idx];
}

/* ---------- Buzzer en OC2B (10 pts) ----------
 * Fast PWM modo 7 (TOP = OCR2A): f = F_CPU / (N * (1 + OCR2A))
 *   1000 = 16e6 / (64 * (1 + OCR2A)) -> OCR2A = 249 ; 50 % -> OCR2B = 124
 */
void Buzzer_Init(void)
{
    DDRH  |= (1 << PH6);
    PORTH &= ~(1 << PH6);
    TCCR2A = (1 << WGM21) | (1 << WGM20);   /* OC2B aun desconectado          0x03 */
    TCCR2B = (1 << WGM22) | (1 << CS22);    /* modo 7, N = 64                 0x0C */
    OCR2A  = 249;
    OCR2B  = 124;
}

#define Buzzer_On()   (TCCR2A |=  (1 << COM2B1))
#define Buzzer_Off()  do { TCCR2A &= ~(1 << COM2B1); PORTH &= ~(1 << PH6); } while (0)

/* ---------- Timer0: base de 1 ms (10 pts) ----------
 * OCR0A = 16e6 * 1e-3 / 64 - 1 = 249
 */
void Timer0_Init(void)
{
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = 249;
    TIMSK0 = (1 << OCIE0A);
}

ISR(TIMER0_COMPA_vect)
{
    static uint8_t led = 1, ms_paso = 0, ms_250 = 0;
    uint8_t nivel;

    /* 1) Motor: un medio paso cada 5 ms hacia el objetivo; beep al llegar */
    if (++ms_paso >= T_PASO_MS) {
        ms_paso = 0;
        if (posicion < objetivo) {
            Stepper_Step(1);  posicion++;
            if (posicion == objetivo) beep_ms = BEEP_MS;
        } else if (posicion > objetivo) {
            Stepper_Step(-1); posicion--;
            if (posicion == objetivo) beep_ms = BEEP_MS;
        }
    }

    /* 2) Buzzer */
    if (beep_ms) {
        Buzzer_On();
        if (--beep_ms == 0)
            Buzzer_Off();
    }

    /* 3) Barra de LEDs = posicion (redondeo hacia arriba: 1 LED en cuanto se mueve) */
    nivel = (uint8_t)(((uint16_t)posicion * 6u + (PASOS_TOTAL - 1)) / PASOS_TOTAL);
    Charlie_SetLed(led <= nivel ? led : 0);
    if (++led > 6) led = 1;

    /* 4) Base de 250 ms para el muestreo */
    if (++ms_250 >= 250) {
        ms_250 = 0;
        flag_250ms = 1;
    }
}

/* ---------- Programa (funcionamiento 25 pts) ---------- */
int main(void)
{
    uint32_t suma = 0;
    uint8_t  n = 0;
    uint16_t prom;
    int16_t  obj;

    DDRE  &= ~(1 << PE4);           /* SW1: el slide switch ya da 0/5 V, sin pull-up */

    Charlie_SetLed(0);
    Stepper_Init();
    Buzzer_Init();
    ADC_Init();
    Timer0_Init();
    sei();

    while (1) {
        if (flag_250ms) {
            flag_250ms = 0;

            suma += ADC_Read(3);    /* 1 muestra cada 250 ms ...           */
            if (++n >= 4) {         /* ... y el promedio cada 1 s          */
                prom = (uint16_t)(suma >> 2);
                suma = 0;
                n = 0;

                if (PINE & (1 << PE4))      /* AUTO: mas luz -> mas cerrada */
                    obj = (int16_t)(((uint32_t)prom * PASOS_TOTAL) / 1023u);
                else                         /* MANUAL: se abre por completo */
                    obj = 0;

                cli();                       /* 16 bits compartidos con la ISR */
                objetivo = obj;
                sei();
            }
        }
    }
}

/*
 * PREGUNTAS CORTAS (15 pts) - respuestas
 * 1) 1 kHz al 50 % en OC2B, Fast PWM modo 7, 16 MHz:
 *    N = 64, OCR2A = 249, OCR2B = 124  (16e6 / (64*250) = 1000 Hz)
 *    TCCR2A = 0x23 (COM2B1 | WGM21 | WGM20), TCCR2B = 0x0C (WGM22 | CS22)
 *    Con N = 8 seria OCR2A = 1999 -> no cabe en 8 bits; N = 32 -> 499 tampoco.
 * 2) Motor de 1.8 grados en medio paso = 0.9 grados/paso -> 90 / 0.9 = 100 medios pasos.
 *    A 1 medio paso cada 5 ms: 400 * 5 ms = 2 s por vuelta = 30 RPM.
 * 3) Charlieplexing con n lineas: n(n-1) LEDs -> 4 lineas = 12 LEDs.
 *    Las lineas que no se usan van como ENTRADA SIN pull-up (alta impedancia): con pull-up
 *    (~20-50 k) se cierra un camino de corriente y otros LEDs prenden tenues ("ghosting").
 */

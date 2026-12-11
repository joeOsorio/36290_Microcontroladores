/*
 * SOLUCION - Ejercicio 4: Motor a pasos bipolar manejado por puerto (Timer0 + ADC + botones)
 * ATmega2560 @ 16 MHz
 *
 * Bobinas: PC0 = A+ (D37), PC1 = A- (D36), PC2 = B+ (D35), PC3 = B- (D34)
 *          (en fisico van a un puente H: L293D/L298N/DRV8833; el micro NO alimenta bobinas)
 * Potenciometro (velocidad): ADC0 = PF0 (A0)
 * DIR:  PE4 (D2)   MODO (paso completo / medio paso): PE5 (D3)   (a GND, pull-up)
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

#define STEP_MASK 0x0F

/* Secuencia de MEDIO PASO (8 estados) sobre PC3..PC0 = B- B+ A- A+
 * Los indices impares son los de PASO COMPLETO con dos bobinas (mas par):
 *   idx:   0     1     2     3     4     5     6     7
 *         A+   A+B+   B+   A-B+   A-   A-B-   B-   A+B-
 */
static const uint8_t secuencia[8] = {
    0x01, 0x05, 0x04, 0x06, 0x02, 0x0A, 0x08, 0x09
};

volatile uint8_t idx = 1;          /* estado actual de la secuencia                 */
volatile uint8_t medio_paso = 0;   /* 0 = paso completo (avanza de 2), 1 = medio paso */
volatile int8_t  sentido = 1;      /* +1 horario, -1 antihorario                     */
volatile uint8_t periodo_ms = 100; /* tiempo entre pasos (2..100 ms)                 */
volatile uint8_t flag_50ms = 0;

/* (10 pts) Bobinas como salida (energizadas en el estado inicial) y botones con pull-up */
void Stepper_Init(void)
{
    DDRC  |= STEP_MASK;
    PORTC  = (PORTC & ~STEP_MASK) | secuencia[idx];

    DDRE  &= ~((1 << PE4) | (1 << PE5));
    PORTE |=  ((1 << PE4) | (1 << PE5));
}

/* (20 pts) Da UN paso en la direccion dir (+1/-1) respetando el modo.
 * Solo modifica PC3..PC0 (read-modify-write para no tocar PC7..PC4). */
void Stepper_Step(int8_t dir)
{
    uint8_t inc = medio_paso ? 1 : 2;

    if (dir > 0)
        idx = (uint8_t)((idx + inc) & 0x07);
    else
        idx = (uint8_t)((idx - inc) & 0x07);       /* & 7 hace el "mod 8" aun con negativo */

    PORTC = (PORTC & ~STEP_MASK) | secuencia[idx];
}

/* (10 pts) CTC 1 ms: OCR0A = 16e6 * 1e-3 / 64 - 1 = 249 */
void Timer0_Init(void)
{
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = 249;
    TIMSK0 = (1 << OCIE0A);
}

/* (15 pts) Cada periodo_ms da un paso; ademas base de 50 ms para main */
ISR(TIMER0_COMPA_vect)
{
    static uint8_t ms_paso = 0, ms_50 = 0;

    if (++ms_paso >= periodo_ms) {
        ms_paso = 0;
        Stepper_Step(sentido);
    }
    if (++ms_50 >= 50) {
        ms_50 = 0;
        flag_50ms = 1;
    }
}

/* (10 pts) ADC 10 bits, AVCC, N = 128 */
void ADC_Init(void)
{
    ADMUX  = (1 << REFS0);
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
    DIDR0  = (1 << ADC0D);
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

/* (10 pts) Mapea 0..1023 -> 100..2 ms (pot al maximo = mas rapido)
 * periodo = 100 - adc * 98 / 1023    (adc*98 = 100254 -> necesita 32 bits) */
uint8_t Map_Periodo(uint16_t adc)
{
    return (uint8_t)(100 - ((uint32_t)adc * 98u) / 1023u);
}

/* (25 pts) */
int main(void)
{
    uint8_t ant = 0, act;

    Stepper_Init();
    ADC_Init();
    Timer0_Init();
    sei();

    while (1) {
        if (flag_50ms) {
            flag_50ms = 0;

            periodo_ms = Map_Periodo(ADC_Read(0));   /* 8 bits: escritura atomica */

            act = (uint8_t)(~PINE) & ((1 << PE4) | (1 << PE5));
            if ((act & (1 << PE4)) && !(ant & (1 << PE4)))
                sentido = (int8_t)-sentido;
            if ((act & (1 << PE5)) && !(ant & (1 << PE5))) {
                cli();                          /* idx lo usa la ISR */
                medio_paso ^= 1;
                if (!medio_paso)
                    idx |= 1;                   /* paso completo: solo indices impares */
                sei();
            }
            ant = act;
        }
    }
}

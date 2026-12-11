/*
 * SOLUCION - Ejercicio 1: Vumetro charlieplexeado (Charlieplexing + Timer0 + ADC + puertos)
 * ATmega2560 @ 16 MHz
 *
 * Lineas charlieplex: L0 = PA0 (D22), L1 = PA1 (D23), L2 = PA2 (D24)
 * Potenciometro:      ADC0 = PF0 (A0)
 * Boton SW (modo):    PE4 (D2) a GND, pull-up interno
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

#define CHARLIE_MASK 0x07   /* PA2:PA0 */
#define SW_BIT       PE4

/* Tabla del diagrama: {linea del anodo, linea del catodo} para LED1..LED6 */
static const uint8_t led_tabla[6][2] = {
    {0, 1},   /* LED1: L0 -> L1 */
    {1, 0},   /* LED2: L1 -> L0 */
    {1, 2},   /* LED3: L1 -> L2 */
    {2, 1},   /* LED4: L2 -> L1 */
    {0, 2},   /* LED5: L0 -> L2 */
    {2, 0}    /* LED6: L2 -> L0 */
};

volatile uint8_t nivel = 0;      /* LEDs a mostrar (0..6), lo escribe main, lo lee la ISR   */
volatile uint8_t modo_punto = 0; /* 0 = barra, 1 = punto                                   */
volatile uint8_t flag_50ms = 0;  /* la ISR avisa a main cada 50 ms                          */

/* (10 pts) Lineas charlieplex en alta impedancia (entrada sin pull-up) y SW con pull-up */
void InitPorts(void)
{
    DDRA  &= ~CHARLIE_MASK;     /* entradas -> Hi-Z ...                         */
    PORTA &= ~CHARLIE_MASK;     /* ... sin pull-up (si no, prende LEDs tenues)  */

    DDRE  &= ~(1 << SW_BIT);    /* SW entrada                                   */
    PORTE |=  (1 << SW_BIT);    /* pull-up: suelto = 1, presionado = 0          */
}

/* (20 pts) Enciende SOLO el LED NumLED (1..6). 0 = todos apagados */
void SetLed(uint8_t NumLED)
{
    uint8_t a, c;

    /* 1) Todo a Hi-Z primero (evita encender otro LED durante el cambio) */
    DDRA  &= ~CHARLIE_MASK;
    PORTA &= ~CHARLIE_MASK;

    if (NumLED == 0 || NumLED > 6)
        return;

    a = led_tabla[NumLED - 1][0];
    c = led_tabla[NumLED - 1][1];

    /* 2) Solo las dos lineas del LED son salida: anodo = 1, catodo = 0, la tercera queda Hi-Z */
    DDRA  |= (1 << a) | (1 << c);
    PORTA |= (1 << a);
}

/* (5 pts) 1 si SW esta presionado */
uint8_t ScanSw(void)
{
    return (PINE & (1 << SW_BIT)) ? 0 : 1;   /* activo en bajo */
}

/* (15 pts) Timer0 en CTC con interrupcion cada 1 ms
 * OCR0A = F_CPU * T / N - 1 = 16e6 * 1e-3 / 64 - 1 = 250 - 1 = 249
 */
void Timer0_Init(void)
{
    TCCR0A = (1 << WGM01);                  /* modo 2: CTC, TOP = OCR0A        0x02 */
    TCCR0B = (1 << CS01) | (1 << CS00);     /* N = 64                          0x03 */
    OCR0A  = 249;
    TIMSK0 = (1 << OCIE0A);                 /* coincide con TIMER0_COMPA_vect  0x02 */
}

/* (15 pts) Multiplexeo: cada 1 ms se atiende un LED distinto (6 ms por barrido = 166 Hz,
 * el ojo los ve encendidos a la vez). Ademas lleva la base de 50 ms. */
ISR(TIMER0_COMPA_vect)
{
    static uint8_t led = 1;
    static uint8_t ms  = 0;

    if (modo_punto)
        SetLed(nivel);                      /* solo el LED del nivel (0 = nada) */
    else
        SetLed(led <= nivel ? led : 0);     /* barra: LEDs 1..nivel           */

    if (++led > 6)
        led = 1;

    if (++ms >= 50) {
        ms = 0;
        flag_50ms = 1;
    }
}

/* (10 pts) ADC a 10 bits, referencia AVCC, prescaler 128 -> 125 kHz (50..200 kHz) */
void ADC_Init(void)
{
    ADMUX  = (1 << REFS0);                              /* AVCC, ADLAR = 0          0x40 */
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);  /* N=128   0x87 */
    DIDR0  = (1 << ADC0D);                              /* apaga buffer digital de A0  */
}

/* (10 pts) Lee el canal 0..15 y regresa 0..1023 */
uint16_t ADC_Read(uint8_t ch)
{
    ADMUX = (ADMUX & 0xE0) | (ch & 0x07);       /* MUX4:0 (conserva REFS y ADLAR) */
    if (ch & 0x08)
        ADCSRB |=  (1 << MUX5);
    else
        ADCSRB &= ~(1 << MUX5);

    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC))
        ;
    return ADC;                                  /* ADCL y luego ADCH (lo hace el compilador) */
}

/* (10 pts) */
int main(void)
{
    uint8_t sw_ant = 0, sw;
    uint16_t adc;

    InitPorts();
    ADC_Init();
    Timer0_Init();
    sei();

    while (1) {
        if (flag_50ms) {
            flag_50ms = 0;

            /* nivel = adc * 7 / 1024 -> 0..6 (1023*7 = 7161 cabe en 16 bits) */
            adc   = ADC_Read(0);
            nivel = (uint8_t)((adc * 7u) >> 10);

            /* muestrear el boton cada 50 ms ya hace de anti-rebote; flanco de bajada = cambio */
            sw = ScanSw();
            if (sw && !sw_ant)
                modo_punto ^= 1;
            sw_ant = sw;
        }
    }
}

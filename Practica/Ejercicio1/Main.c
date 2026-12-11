/*
 * Ejercicio 1 (100 pts) - Vumetro charlieplexeado
 * Temas: Charlieplexing, puertos (DDR/PORT/PIN), Timer0 CTC, ADC 10 bits
 * ATmega2560 @ 16 MHz  -  ver Descripcion.md y Figura1.png
 *
 * Conexiones:
 *   L0 = PA0 (D22)   L1 = PA1 (D23)   L2 = PA2 (D24)   -> 6 LEDs con 3 lineas (Figura1)
 *   Potenciometro -> ADC0 = PF0 (A0)
 *   SW (modo)     -> PE4 (D2) a GND
 *
 * Funcionamiento:
 *   - El potenciometro controla cuantos LEDs se ven encendidos: 0 V = ninguno, 5 V = los 6.
 *   - Como con charlieplexing solo puede encenderse UN LED a la vez, la barra se refresca
 *     por multiplexeo desde la interrupcion del Timer0 (1 ms por LED).
 *   - El ADC se lee cada 50 ms (base de tiempo tomada de la misma interrupcion).
 *   - Cada pulsacion de SW cambia entre modo BARRA (LED1..LEDn) y modo PUNTO (solo LEDn).
 *
 * Restricciones:
 *   - Prohibido usar delay_ms()/_delay_ms() dentro del while(1).
 *   - Deja escritas en comentarios las cuentas del Timer0 y del prescaler del ADC.
 */

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/interrupt.h>
#include <avr/io.h>
/* Verifica que funcione */
#include <util/delay.h>

/* Variables compartidas con la ISR (agrega las que necesites) */
volatile uint8_t nivel = 0;      /* LEDs a mostrar: 1..6 */
volatile uint8_t modo_punto = 0; /* 0 = barra, 1 = punto */
volatile uint8_t flag_50ms = 0;

/* Configura L0..L2 en alta impedancia (todos los LEDs apagados) y SW como entrada con pull-up. (10 pts)
 */

#define LED_LINE_0 PA0
#define LED_LINE_1 PA1
#define LED_LINE_2 PA2
#define NUM_LED 6

#define BTN_GPIO PE4
#define POTEN_ADC ADC0

#define PORTA_MASK ((1 << LED_LINE_0) | (1 << LED_LINE_1) | (1 << LED_LINE_2))

#define NUM_LINES 3

static const uint8_t ledMap[NUM_LED][2] = {
    /* {0, 0}, {Anodo, Catodo} ejemplo para que coincidan los leds  */
    {1, 0}, /* LED1 */
    {0, 1}, /* LED2 */
    {2, 1}, /* LED3 */
    {1, 2}, /* LED4 */
    {2, 0}, /* LED5 */
    {0, 2} /* LED6 */};

typedef struct {
  volatile uint8_t *ddr;
  volatile uint8_t *port;
  uint8_t bit;
} sLine_t;

static const sLine_t lines[NUM_LINES] = {{&DDRA, &PORTA, LED_LINE_0}, /*  */
                                         {&DDRA, &PORTA, LED_LINE_1}, /*  */
                                         {&DDRA, &PORTA, LED_LINE_2} /*  */};

void InitPorts(void) {
  /* Solo colocar los pines de interes en modo tri-state*/
  DDRA &= (uint8_t)~(PORTA_MASK);
  PORTA &= (uint8_t)~(PORTA_MASK);

  /* Para el botton */
  DDRE &= (uint8_t)~(1 << BTN_GPIO);
  PORTE |= (1 << BTN_GPIO);
}

static void LedOff(void) {
  DDRA &= ~(PORTA_MASK);
  PORTA &= ~(PORTA_MASK);
}

/* Lee SW y retorna 1 si esta presionado. (5 pts) */
uint8_t ScanSw(void) { return (PINE & (1 << BTN_GPIO)) ? 0 : 1; }

/* Enciende UNICAMENTE el LED NumLED (1..6) segun la Figura1; NumLED = 0 apaga todos. (20 pts)
 * Nota: la linea que no participa debe quedar en alta impedancia. */
void SetLed(uint8_t NumLED) {
  if (!NumLED) {
    LedOff();
    return;
  }
  uint8_t an = ledMap[(NumLED - 1)][1];
  uint8_t ca = ledMap[(NumLED - 1)][0];

  LedOff();
  *lines[an].port |= (uint8_t)(1 << lines[an].bit);
  *lines[ca].port &= (uint8_t)~(1 << lines[ca].bit);
  *lines[an].ddr |= (uint8_t)(1 << lines[an].bit);
  *lines[ca].ddr |= (uint8_t)(1 << lines[ca].bit);
}

#define TICKS_CTC(freq) ((uint8_t)(F_CPU / (T1_PRESCALER * (uint8_t)(freq)) - 1))
/* Configura el Timer0 para generar una interrupcion cada 1 ms (modo CTC). (15 pts) */
/* #define PS_T0 64UL
#define T0_TIME 1UL
#define FREQ_T0 ((F_CPU(T0_TIME)) /)
#define TIMER0_TOP ()
 */

static volatile uint64_t mSecCnt;
static uint64_t nextSec = 1000;

uint64_t millis(void) {
  uint64_t ms;
  uint8_t sreg = SREG;
  cli();
  ms = mSecCnt;
  SREG = sreg;
  return ms;
}

void Timer0_Init(void) {
  TCCR0B = 0;
  TCNT0 = 0;
  OCR0A = 249; /* (uint8_t)(F_CPU * (1m))/(PS_T0) -> (16000000 * (1m))/(64)*/
  TCCR0A |= (1 << WGM01);
  TCCR0B |= (1 << CS00) | (1 << CS01); /* PRESCALING 64 */
  TIMSK0 = (1 << OCIE0A);              /*  Overflow Interrupt Enable */
  TIFR0 = (1 << OCF0A) |
          (1 << TOV0); /* (Output Compare A Match Flag) y (Bit 0 – TOV0: Timer/Counter0 Overflow Flag) */
  nextSec = millis() + 1000;
  sei();
}

static volatile uint8_t sigLed = 0;

/* Cada 1 ms enciende el siguiente LED de la barra (multiplexeo) y genera la bandera de 50 ms. (15 pts) */
ISR(TIMER0_COMPA_vect) {
  mSecCnt++;
  sigLed = (sigLed < NUM_LED) ? (sigLed + 1) : 0;
  SetLed(sigLed);

  /* if ((mSecCnt == 50) && (0 <= sigLed) && (sigLed < 5)) */
}

/* Enciende y configura el ADC a 10 bits, referencia AVCC, reloj entre 50 y 200 kHz. (10 pts) */
void ADC_Init(void) {}

/* Convierte el canal ch (0..15) y regresa el resultado de 10 bits. (10 pts) */
uint16_t ADC_Read(uint8_t ch) {}

/* Invoca las funciones anteriores: cada 50 ms lee el pot, calcula nivel (0..6)
 * y revisa SW para cambiar de modo (una vez por pulsacion). (15 pts) */
int main(void) {
  int i = 0;
  InitPorts();

  DDRB |= (1 << PB7); /* JALA */
  while (1) {
    ScanSw() ? (PORTB |= (1 << PB7)) : (PORTB &= (uint8_t)~(1 << PB7));
    /* PORTB ^= (1 << PB7); */ /*  JALA  */
                               /*     for (uint8_t sig = 0; sig < 7;) {
                                 } */
                               /*     for (i = 0; i < NUM_LED; i++) {
                                     SetLed(i);
                                     _delay_ms(500);
                                   } */
  }
}

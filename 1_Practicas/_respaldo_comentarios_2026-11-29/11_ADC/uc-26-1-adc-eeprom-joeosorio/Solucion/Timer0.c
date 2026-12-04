/* Practica 8 - Temporizador 0 del ATmega1280/2560 en modo CTC
 *
 * Base de tiempo de 1 ms:
 *   F_CPU = 16 MHz, prescalador = 64  ->  f_timer = 250 kHz (4 us por cuenta)
 *   1 ms / 4 us = 250 cuentas  ->  OCR0A = 250 - 1 = 249
 *
 * En modo CTC (WGM02:0 = 010) el hardware regresa TCNT0 a 0 al llegar a
 * OCR0A y activa OCF0A, por lo que ya no hace falta recargar TCNT0 en la
 * ISR (como en el modo normal con TCNT0 += 0x06).
 */

#include "Timer0.h"

#define TIMER0_TOP 249 /* (16 MHz / 64 / 1000 Hz) - 1 */

static volatile uint64_t mSecCnt; /* contador de milisegundos (64 bits) */
static uint64_t nextSec = 1000;   /* siguiente segundo por reportar */

void Timer0_Ini(void) {
  TCCR0B = 0;                         /* detiene el timer mientras se configura */
  TCNT0 = 0;                          /* inicia la cuenta en 0 */
  OCR0A = TIMER0_TOP;                 /* valor de comparacion: 1 ms */
  TCCR0A = (1 << WGM01);              /* modo 2: CTC (TOP = OCR0A) */
  TIFR0 = (1 << OCF0A) | (1 << TOV0); /* limpia banderas pendientes */
  TIMSK0 = (1 << OCIE0A);             /* habilita interrupcion por comparacion A */
  TCCR0B = (1 << CS01) | (1 << CS00); /* fuente: osc. interno, prescalador 64 */
  nextSec = millis() + 1000;
  sei(); /* habilita interrupciones (global) */
}

/* Lectura atomica del contador de 64 bits: la ISR podria modificarlo a la
 * mitad de la copia (son 8 bytes), por eso se deshabilitan interrupciones
 * y despues se restaura el estado anterior de SREG (bit I). */
uint64_t millis(void) {
  uint64_t ms;
  uint8_t sreg = SREG;

  cli();
  ms = mSecCnt;
  SREG = sreg;
  return ms;
}

/* La ISR ya no maneja la bandera; el segundo se detecta comparando millis()
 * contra el siguiente multiplo de 1000 ms. Si se atrasa la consulta, nextSec
 * avanza de 1000 en 1000, por lo que no se acumula error. */
uint8_t Timer0_SecFlag(void) {
  if (millis() >= nextSec) {
    nextSec += 1000;
    return 1;
  } else {
    return 0;
  }
}

ISR(TIMER0_COMPA_vect) { /* TIMER0_COMPA_vect: ocurre cada 1 ms */
  mSecCnt++;             /* Incrementa contador de milisegundos */
}

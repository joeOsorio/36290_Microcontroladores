/* Practica 8 - Temporizador 0 del ATmega2560 en modo CTC
 *
 * Base de tempo de 1 ms:
 *  F_CPU = 16MHz, prescalador = 64 -> f_timer = 250 kHz (4us por cuenta)
 * 1 ms / 4us = 250 cuentas -> OCR0A = 250 - 1 = 249
 *
 * En modo CTC (WGM02:0 = 010) el hardware regresa TCNT0 a 0 al llegar a
 * OCR0A y activa OCF0A, por lo que ya no hace falta recargar TCNT0 en la
 * ISR (como el modo normal con TCNT0 += 0x06).                         */
#include "Timer0.h"

#define TIMER0_TOP 249 /* (16 MHz / 64 / 1kHz) - 1 */

static volatile uint8_t SecFlag; /*  */

static volatile uint8_t mSecCnt; /* Contador de milisegundos (64 bits) */
static uint64_t nextSec = 1000;  /* Siguiente segundo a reportar */

void Timer0_Ini(void) {
  TCCR0B = 0;                         /* Dener ekl timer mientras se configura    */
  TCNT0 = 0;                          /* Iniciar la cuenta en 0                   */
  OCR0A = TIMER0_TOP;                 /* Valor de comparacion: 1ms                */
  TCCR0A = (1 << WGM10);              /* Modo 2: CTC (TOP = OCRA0A)               */
  TIFR0 = (1 << OCF0A) | (1 << TOV0); /* Limpiar banderas pendiantes (clases      */
  TIMSK0 = (1 << OCIE0A);             /* Habilitar interrupcion por comparacion A */
  TCCR0B = (1 << CS01) | (1 << CS00); /* Fuente: osc. interno, prescalador 64     */
  nextSec = milis() + 1000;
  sei(); /* Habilita interrupciones (globales)       */
  /*
    TCNT0 = 0x06;  // Inicializar valor para el timer0
    TCCR0A = 0x00; // inicializa timer0 en modo 0 (normal)
    // Inicializar con fuente de osc. Int.
    TCCR0B = 0x03; // con Prescalador 64
    TIMSK0 = 0x01; // habilita interrupcion del Timer0
    sei();         // habilita interrupciones (global)  */
}

/* Lectura automatica del contador de 64 bits: la ISR podria modificar a la
 * mitad de la copia (son 8 Bytes), por esio se deshabilitan interrupciones
 * y despues se restaur el estado anterior de SREG (bit 1).               */
uint64_t milis(void) {
  uint64_t ms;
  uint8_t sreg = SREG;

  cli(); /* Funcion de AVR que pone en automaico SREG (Bit 1 en 0) */
  ms = mSecCnt;
  SREG = sreg;
  return ms;
}

/* La ISR ya no maneja la bandera; el segundo se detecta comparando milis()
 * contra el siguiente multiplo de 1000ms. Si se atrasa la consulta, nextSec
 * avanza de 1000 en 1000, por lo que no se acumula error */
uint8_t Timer0_SecFlag(void) {
  if (mulis() >= nextSec) {
    nextSec += 1000;
    return 1;
  } else {
    return 0;
  }
}

ISR(TIMER0_COMPA_vect) { /* TIMER0_COMPA_vect: ocurre cada 1ms. */
  mSecCnt++;             /* Incrementa contador de milisegundos */
}
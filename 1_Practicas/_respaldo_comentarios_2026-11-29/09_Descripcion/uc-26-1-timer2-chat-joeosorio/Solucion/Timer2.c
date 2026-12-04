/* Practica 9 - Temporizador/Contador 2 del ATmega1280/2560
 *
 * Modo asincrono con cristal de 32.768 kHz (TOSC1/TOSC2) y modo CTC:
 *
 *   f_T2 = 32,768 Hz / 1024 (prescalador) = 32 Hz  ->  32 cuentas por segundo
 *   periodo = (OCR2A + 1) / 32 Hz   ->   OCR2A = 32 * baseT - 1
 */

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "Timer2.h"
#include <avr/interrupt.h>
#include <avr/io.h>
#include <util/delay.h>

#define T2_BUSY ((1 << TCN2UB) | (1 << OCR2AUB) | (1 << OCR2BUB) | (1 << TCR2AUB) | (1 << TCR2BUB))
#define T2_PRESC_1024 ((1 << CS22) | (1 << CS21) | (1 << CS20))

#define T2_INT_TOP 124 /* respaldo: 16 MHz / 1024 / 125 = 125 Hz */
#define T2_INT_HZ 125U

/* volatile: la modifica la ISR y la lee el programa principal */
static volatile uint8_t Flag;
static volatile uint16_t ticks;
static uint16_t ticks_top;
static uint8_t usa_cristal;

#ifndef TIMER2_FORZAR_INTERNO
/* Espera a que ASSR termine de copiar los registros al dominio de 32 kHz.
 * Regresa 1 si termino, 0 si pasaron ~100 ms (no hay reloj en TOSC1). */
static uint8_t T2_EsperaASSR(void) {
  uint16_t n;
  for (n = 0; n < 10000; n++) {
    if (!(ASSR & T2_BUSY))
      return 1;
    _delay_us(10);
  }
  return 0;
}

/* Configura el Timer2 asincrono y verifica que el cristal oscile bien */
static uint8_t T2_ProbarCristal(uint8_t ocr) {
  uint8_t a, b;

  ASSR = (1 << AS2); /* 2) reloj desde el cristal (EXCLK = 0) */
  TCCR2B = 0x00;     /* 3) nuevos valores */
  TCNT2 = 0x00;
  OCR2A = 0xFF; /* durante la prueba cuenta libre 0..255 */
  TCCR2A = 0x00;
  TCCR2B = T2_PRESC_1024; /* clkT2S / 1024 = 32 Hz */
  if (!T2_EsperaASSR())   /* 4) con limite de tiempo */
    return 0;

  /* A 32 Hz, en 500 ms deben pasar 16 cuentas. Con ruido en TOSC1 (pines
   * al aire) el conteo sale erratico, asi que se pide un rango estrecho. */
  a = TCNT2;
  _delay_ms(500);
  b = TCNT2;
  b = (uint8_t)(b - a);
  if (b < 14 || b > 18)
    return 0;

  /* Cristal OK: ahora si la configuracion final en CTC */
  TCCR2B = 0x00;
  TCNT2 = 0x00;
  OCR2A = ocr;
  TCCR2A = (1 << WGM21); /* modo 2: CTC (TOP = OCR2A) */
  TCCR2B = T2_PRESC_1024;
  if (!T2_EsperaASSR())
    return 0;
  GTCCR = (1 << PSRASY); /* reinicia el prescalador para un primer periodo completo */
  return 1;
}
#endif

void Timer2_Ini(uint8_t baseT) {
#ifndef TIMER2_FORZAR_INTERNO
  uint8_t intento;
#endif

  if (baseT < 1)
    baseT = 1;
  if (baseT > 8)
    baseT = 8;

  TIMSK2 = 0x00; /* 1) sin interrupciones del Timer2 mientras se configura */

#ifdef TIMER2_FORZAR_INTERNO
  usa_cristal = 0;
#else
  /* Hasta 3 intentos: el cristal puede tardar hasta 1 s en estabilizarse */
  for (intento = 0; intento < 3; intento++) {
    usa_cristal = T2_ProbarCristal((uint8_t)(32U * baseT - 1U)); /* 32 cuentas por segundo */
    if (usa_cristal)
      break;
  }
#endif

  if (!usa_cristal) { /* respaldo: reloj interno clk_I/O */
    ASSR = 0x00;
    TCCR2B = 0x00;
    TCNT2 = 0x00;
    OCR2A = T2_INT_TOP;    /* 125 Hz */
    TCCR2A = (1 << WGM21); /* CTC */
    TCCR2B = T2_PRESC_1024;
  }
  ticks = 0;
  ticks_top = (uint16_t)(T2_INT_HZ * baseT);

  TIFR2 = (1 << OCF2B) | (1 << OCF2A) | (1 << TOV2); /* 5) limpia banderas (se escribe 1) */
  Flag = 0;
  TIMSK2 = (1 << OCIE2A); /* 6) interrupcion por comparacion A */
  sei();
}

uint8_t Timer2_Flag(void) {
  if (Flag) {
    Flag = 0;
    return 1;
  } else {
    return 0;
  }
}

uint8_t Timer2_UsaCristal(void) { return usa_cristal; }

/* Rutina de Servicio de Interrupcion por Comparacion A del Timer2
 * (TCNT2 == OCR2A). SIG_OUTPUT_COMPARE2A es el nombre antiguo de
 * avr-libc; el actual es TIMER2_COMPA_vect.                         */
ISR(TIMER2_COMPA_vect) {
  if (!usa_cristal) { /* reloj interno: 125 IRQ por segundo */
    if (++ticks < ticks_top)
      return;
    ticks = 0;
  }
  Flag = 1; /* Activa bandera: ya pasaron baseT segundos */
}

/*
 * Main.c - Reproductor de la rokola (ATmega2560 @ 16 MHz)
 *
 * Buzzer en OC1A = PB5 = pin digital 11 del Mega (el otro pin a GND).
 * Timer1 en modo CTC con toggle de OC1A genera la onda cuadrada por hardware:
 *   f = F_CPU / (2 * N * (1 + OCR1A)),  N = 8  ->  rango ~15 Hz a 1 MHz
 *
 * Para agregar canciones: corre  python Main.py cancion.mp3, copia el .h
 * a esta carpeta, haz el #include y agregalo a la tabla gCanciones[].
 */

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include "Nota.h"

#include "estrellita.h"   /* generado por Main.py */

typedef struct {
  const sNota_t *notas;   /* en FLASH (PROGMEM) */
  uint16_t len;
} sCancion_t;

static const sCancion_t gCanciones[] = {
  { cancion_estrellita, CANCION_ESTRELLITA_LEN },
  /* { cancion_otra, CANCION_OTRA_LEN }, */
};
#define NUM_CANCIONES (sizeof(gCanciones) / sizeof(sCancion_t))

#define GAP_MS 10   /* silencio corto entre notas para que se distingan */

static void buzzerInit(void) {
  DDRB  |= (1 << PB5);                 /* OC1A como salida */
  TCCR1A = 0;
  TCCR1B = (1 << WGM12);               /* CTC, timer detenido */
}

static void buzzerTono(uint16_t freq) {
  if (freq == 0) {
    TCCR1A &= ~(1 << COM1A0);          /* desconecta OC1A */
    TCCR1B &= ~(1 << CS11);            /* detiene el timer */
    PORTB  &= ~(1 << PB5);
    return;
  }
  OCR1A  = (uint16_t)(F_CPU / (2UL * 8UL * freq) - 1UL);
  TCNT1  = 0;
  TCCR1A |= (1 << COM1A0);             /* toggle OC1A en compare match */
  TCCR1B |= (1 << CS11);               /* prescaler 8 */
}

static void esperaMs(uint16_t ms) {    /* _delay_ms necesita constante */
  while (ms--) {
    _delay_ms(1);
  }
}

static void tocarCancion(uint8_t idx) {
  const sNota_t *p = gCanciones[idx].notas;
  uint16_t i;

  for (i = 0; i < gCanciones[idx].len; i++) {
    uint16_t freq = pgm_read_word(&p[i].freq);
    uint16_t dur  = pgm_read_word(&p[i].dur);

    buzzerTono(freq);
    if (dur > GAP_MS) {
      esperaMs(dur - GAP_MS);
      buzzerTono(0);
      esperaMs(GAP_MS);
    } else {
      esperaMs(dur);
    }
  }
  buzzerTono(0);
}

int main(void) {
  uint8_t c;

  buzzerInit();
  while (1) {
    for (c = 0; c < NUM_CANCIONES; c++) {
      tocarCancion(c);
      _delay_ms(2000);
    }
  }
  return 0;
}

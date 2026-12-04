/* Practica 12 - Generador de frecuencia con Timer0 + Timer1
 * (parte del Timer0 viene de la Practica 8)
 *
 * Timer0 -> base de tiempo de 1 ms (CTC). En su ISR se lleva la DURACION de
 *           cada nota y el SILENCIO de 10 ms entre notas.
 * Timer1 -> genera la FRECUENCIA de la nota en OC1A (PB5 = pin 11 del Mega).
 *
 * Base de tiempo de 1 ms:
 *   F_CPU = 16 MHz, prescalador = 64  ->  f_timer = 250 kHz (4 us por cuenta)
 *   1 ms / 4 us = 250 cuentas  ->  OCR0A = 250 - 1 = 249
 *
 * En modo CTC (WGM02:0 = 010) el hardware regresa TCNT0 a 0 al llegar a
 * OCR0A y activa OCF0A, por lo que ya no hace falta recargar TCNT0 en la
 * ISR (como en el modo normal con TCNT0 += 0x06).
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "Timer0.h"

/* ------------------------------------------------------------------------ */
/*                          Generador (Timer1)                               */
/* ------------------------------------------------------------------------ */
/* Timer1 en Fast PWM modo 14 (TOP = ICR1), prescalador 8:
 *   f_salida = F_CPU / (N * (TOP + 1))  ->  TOP = F_CPU / (N * f) - 1
 *   ej. a = 440 Hz -> 16e6 / (8 * 440) - 1 = 4544
 * Se usa modo 14 (y no CTC con toggle) porque asi OCR1A queda libre para el
 * CICLO DE TRABAJO, que es lo que controla el volumen.
 * Nota: la hoja pide uint8_t ticks (venia del Timer2 de 8 bits), pero con el
 * Timer1 de 16 bits se usa uint16_t: si no, las notas graves (cL = 131 Hz)
 * no caben y se pierde resolucion en la frecuencia. */
#define T1_PRESCALER 8UL

/*	Definir el macro que calcula los ticks en base
	a al parametro de frecuencia (f). */
#define TICKS(freq) ((uint16_t)(F_CPU / (T1_PRESCALER * (uint32_t)(freq)) - 1))

#define TIMER0_TOP 249 /* (16 MHz / 64 / 1000 Hz) - 1 */

static volatile uint64_t mSecCnt; /* contador de milisegundos (64 bits) */
static uint64_t nextSec = 1000;   /* siguiente segundo por reportar */

/* Estado del reproductor (lo usa la ISR, por eso volatile) */
static const struct note *volatile song_ptr; /* arreglo en FLASH */
static volatile uint16_t song_len;
static volatile uint16_t song_idx;  /* siguiente nota por tocar */
static volatile uint16_t note_ms;   /* ms que le quedan a la nota/silencio */
static volatile uint8_t in_silence; /* 1 = estamos en el silencio de 10 ms */
static volatile uint8_t playing;

/* Volumen logaritmico: duty = TOP >> (8 - volume)
 *   7 -> 50 %, 6 -> 25 %, 5 -> 12.5 % ... 1 -> 0.8 %, 0 -> mudo
 * Cada paso divide la potencia ~a la mitad (-6 dB), por eso es logaritmico. */
#define VOL_MAX 7
static volatile uint8_t volume = VOL_MAX; /* inicia al maximo (50 %) */
static volatile uint16_t cur_ticks; /* TOP de la nota que esta sonando */

/* Datos de la ultima nota cargada (solo para mostrarlos en la terminal) */
static volatile uint16_t last_freq;
static volatile uint16_t last_delay;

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
  uint16_t freq;

  /* 	Código para actualizar bandera de segundos */
  mSecCnt++; /* Incrementa contador de milisegundos */

  /*	Agregar las instrucciones necesarias para reproducir
	la siguiente nota en el arreglo dependiendo de la duración,
	e insertar los silencios entre cada nota. */
  if (!playing)
    return;

  if (note_ms > 1) { /* la nota (o silencio) actual aun no termina */
    note_ms--;
    return;
  }

  if (!in_silence) { /* termino la nota -> 10 ms de silencio */
    Timer1_Freq_Gen(0);
    in_silence = 1;
    note_ms = SILENCE;
  } else { /* termino el silencio -> siguiente nota */
    in_silence = 0;
    if (song_idx >= song_len) { /* fin de la cancion */
      playing = 0;
      return;
    }
    /* el arreglo esta en FLASH: se lee con LPM (pgm_read_word) */
    freq = pgm_read_word(&song_ptr[song_idx].freq);
    note_ms = pgm_read_word(&song_ptr[song_idx].delay);
    song_idx++;
    last_freq = freq;
    last_delay = note_ms;
    Timer1_Freq_Gen(freq ? TICKS(freq) : 0); /* freq = 0 -> silencio */
  }
}

void Timer1_Freq_Gen(uint16_t ticks) {
  /* 	Si "ticks" es mayor que 0 entonces, inicializa y habilita el Generador
	de Frecuencia del Timer1 con el tope dado por "ticks".
	De lo contrario se requiere deshabilitar el Generador, generando de
	esta forma el silencio (0 lógico). */
  TCCR1B = 0; /* detiene el Timer1 */
  cur_ticks = ticks;

  if (ticks > 0 && volume > 0) {
    DDRB |= (1 << PB5); /* OC1A como salida */
    TCNT1 = 0;          /* evita que TCNT1 quede arriba del nuevo TOP */
    ICR1 = ticks;       /* TOP -> frecuencia */
    OCR1A = ticks >> (8 - volume); /* ciclo de trabajo -> volumen */
    /* Clear OC1A en compare match, set en BOTTOM (no invertido), modo 14 */
    TCCR1A = (1 << COM1A1) | (1 << WGM11);
    TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS11); /* prescalador 8 */
  } else {
    TCCR1A = 0;            /* desconecta OC1A del timer */
    PORTB &= ~(1 << PB5);  /* silencio = 0 logico */
  }
}

void Timer1_Play(const struct note song[], uint16_t len) {
  /*	Función que establece las condiciones necesarias para que
	el generador recorra el arreglo de notas. */
  uint8_t sreg = SREG;

  cli(); /* la ISR no debe leer el estado a medias */
  song_ptr = song;
  song_len = len;
  song_idx = 0;
  in_silence = 1; /* en el siguiente ms la ISR carga la primera nota */
  note_ms = 0;
  playing = (len > 0);
  last_freq = 0;
  last_delay = 0;
  Timer1_Freq_Gen(0);
  SREG = sreg;
}

void Timer1_Stop(void) {
  uint8_t sreg = SREG;

  cli();
  playing = 0;
  Timer1_Freq_Gen(0);
  SREG = sreg;
}

uint8_t Timer1_IsPlaying(void) { return playing; }

void Timer1_Volume(int8_t direction) {
  /* 	Ajusta el ciclo de trabajo para incrementar o decrementar, de forma
	logarítmica, el volumen de las notas que se estan generando.

	Solo se cambia la variable: el nuevo ciclo de trabajo se aplica cuando
	la ISR del Timer0 carga la SIGUIENTE nota (despues del silencio de 10 ms).
	Si se cambiara OCR1A a media nota, el salto de amplitud a la mitad del
	sonido se escucha como un "click"/distorsion en la bocina. */
  if (direction > 0 && volume < VOL_MAX)
    volume++;
  else if (direction < 0 && volume > 0)
    volume--;
}

uint8_t Timer1_GetVolume(void) { return volume; }

/* Consulta del estado para la interfaz: se copia todo con interrupciones
 * deshabilitadas para que los 3 valores sean del mismo instante. */
void Timer1_GetStatus(uint16_t *pos, uint16_t *freq, uint16_t *delay) {
  uint8_t sreg = SREG;

  cli();
  *pos = song_idx;
  *freq = last_freq;
  *delay = last_delay;
  SREG = sreg;
}

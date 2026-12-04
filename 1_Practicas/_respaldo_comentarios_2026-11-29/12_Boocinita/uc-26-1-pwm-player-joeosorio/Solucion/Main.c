/*
 * Main.c
 * Practica 12 - Generador de Frecuencia mediante los Temporizadores
 *
 *  Timer0 (CTC, 1 ms) -> duracion de cada nota + silencio de 10 ms  (Timer0.c)
 *  Timer1 (Fast PWM 14) -> frecuencia de la nota en OC1A             (Timer0.c)
 *  Canciones de songs.c guardadas en memoria de programa (PROGMEM)  (Songs.c)
 *
 * Interfaz en la terminal (115200 8N1, 80x25):
 *   La pantalla se dibuja UNA vez (marco, etiquetas, menu y lista) y despues
 *   solo se reescriben los campos que cambian, posicionando el cursor con
 *   secuencias ANSI (ESC[fila;colH) y borrando el resto del campo (ESC[K).
 *
 * Teclas:
 *   p/P -> tocar la cancion actual     s/S -> detener
 *   n/N -> siguiente cancion           b/B -> cancion anterior
 *   V   -> subir volumen               v   -> bajar volumen
 *   r/R -> redibujar la pantalla (p. ej. si se abrio la terminal despues)
 *
 * Conexion (Figura 3):
 *   OC1A (PB5, pin 11) -- 120R -- (+)100uF(-) -- bocina 8R -- GND
 *
 * Archivos: Main.c, Timer0.c/.h, Timer.h, Songs.c/.h, UART.c/.h (P7)
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <inttypes.h>
#include "UART.h"
#include "Timer0.h" /* incluye Timer.h (notas) al final */
#include "Songs.h"

#define COM_PC 0
#define UART_BAUD 115200UL

#define REFRESH_MS 50 /* cada cuanto se revisa si algo cambio */
#define BAR_LEN 30    /* caracteres de la barra de avance */

/* ------------------------------------------------------------------------ */
/*                        Posiciones de la pantalla                         */
/* ------------------------------------------------------------------------ */
/* Todo lo que no cambia (etiquetas, corchetes, "Hz", "/7", etc.) se dibuja
 * una sola vez en draw_static(). Despues cada campo dinamico se reescribe
 * en su columna fija y con ancho fijo (rellenando con espacios), asi nunca
 * se borra ni se reimprime una linea completa. */
#define ROW_SONG 5
#define ROW_STATE 6
#define ROW_NOTE 7
#define ROW_PROG 8
#define ROW_VOL 9
#define ROW_LIST 15 /* primera cancion de la lista */

#define X_VAL 15         /* columna donde empiezan los valores */
#define W_NAME 16        /* ancho del nombre de la cancion */
#define X_SONG_NUM 34    /* "(n/5, nnn notas)" */
#define X_SONG_LEN 39
#define W_STATE 18
#define X_FREQ X_VAL     /* "nnnn Hz   nnnn ms" */
#define X_MS 25
#define X_BAR (X_VAL + 1)          /* despues de '[' */
#define X_POS (X_BAR + BAR_LEN + 3) /* "]  nnn/nnn" */
#define X_VBAR (X_VAL + 1)
#define X_VNUM (X_VBAR + VOL_STEPS + 3) /* "]  n/7   (ciclo de trabajo xxxxxx)" */
#define X_DUTY (X_VNUM + 24)

#define VOL_STEPS 7

/* Estados que se muestran */
#define ST_STOP 0
#define ST_PLAY 1
#define ST_END 2

/* ------------------------------------------------------------------------ */
/*                          Utilerias de terminal                           */
/* ------------------------------------------------------------------------ */
static void puts_s(char *str) { UART_puts(COM_PC, str); }

static void color_off(void) { puts_s("\x1B[0m"); }

static void at(uint8_t x, uint8_t y) { UART_gotoxy(COM_PC, x, y); }

static void put_repeat(char ch, uint8_t n) {
  while (n--)
    UART_putchar(COM_PC, ch);
}

static void put_num(uint16_t num) {
  char str[6];

  itoa(num, str, 10);
  puts_s(str);
}

/* Numero alineado a la derecha en 'width' caracteres */
static void put_num_w(uint16_t num, uint8_t width) {
  char str[6];
  uint8_t len = 0;

  itoa(num, str, 10);
  while (str[len])
    len++;
  if (len < width)
    put_repeat(' ', (uint8_t)(width - len));
  puts_s(str);
}

/* Texto alineado a la izquierda en 'width' caracteres (tapa lo anterior) */
static void put_str_w(const char *str, uint8_t width) {
  while (*str && width) {
    UART_putchar(COM_PC, *str++);
    width--;
  }
  put_repeat(' ', width);
}

/* ------------------------------------------------------------------------ */
/*                      Parte estatica (se dibuja 1 vez)                    */
/* ------------------------------------------------------------------------ */
static void draw_line(uint8_t row) {
  at(2, row);
  UART_putchar(COM_PC, '+');
  put_repeat('-', 60);
  UART_putchar(COM_PC, '+');
}

static void draw_static(void) {
  uint8_t i;

  color_off();
  UART_clrscr(COM_PC);
  puts_s("\x1B[?25l"); /* oculta el cursor */

  draw_line(1);
  at(2, 2);
  UART_setColor(COM_PC, CYAN);
  puts_s("|     PRACTICA 12 - REPRODUCTOR                              |");
  color_off();
  draw_line(3);

  at(3, ROW_SONG);
  puts_s("Cancion  :");
  at(X_SONG_NUM - 1, ROW_SONG);
  puts_s("( /");
  put_num(NUM_SONGS);
  puts_s(",     notas)");

  at(3, ROW_STATE);
  puts_s("Estado   :");

  at(3, ROW_NOTE);
  puts_s("Nota     :");
  at(X_FREQ + 4, ROW_NOTE);
  puts_s(" Hz");
  at(X_MS + 4, ROW_NOTE);
  puts_s(" ms");

  at(3, ROW_PROG);
  puts_s("Avance   :");
  at(X_VAL, ROW_PROG);
  UART_putchar(COM_PC, '[');
  put_repeat('.', BAR_LEN);
  UART_putchar(COM_PC, ']');
  at(X_POS + 3, ROW_PROG);
  UART_putchar(COM_PC, '/');

  at(3, ROW_VOL);
  puts_s("Volumen  :");
  at(X_VAL, ROW_VOL);
  UART_putchar(COM_PC, '[');
  put_repeat(' ', VOL_STEPS);
  UART_putchar(COM_PC, ']');
  at(X_VNUM + 1, ROW_VOL);
  puts_s("/7   (ciclo de trabajo ");
  at(X_DUTY + 6, ROW_VOL);
  UART_putchar(COM_PC, ')');

  draw_line(11);
  at(3, 12);
  puts_s("[p] Tocar   [s] Detener   [n] Siguiente   [b] Anterior");
  at(3, 13);
  puts_s("[V] Subir volumen   [v] Bajar volumen   [r] Redibujar");
  draw_line(14);

  for (i = 0; i < NUM_SONGS; i++) {
    at(6, (uint8_t)(ROW_LIST + i));
    put_num((uint16_t)(i + 1));
    puts_s(". ");
    puts_s((char *)song_names[i]);
  }
  draw_line((uint8_t)(ROW_LIST + NUM_SONGS));
}

/* ------------------------------------------------------------------------ */
/*                Campos dinamicos (solo lo que cambia)                     */
/* ------------------------------------------------------------------------ */
/* Lo ultimo que se mostro de cada campo */
static uint8_t shown_state = ST_STOP;
static uint16_t shown_pos;
static uint8_t shown_fill;
static uint8_t shown_vol;

static void show_song(uint8_t idx, uint8_t old_idx) {
  at(X_VAL, ROW_SONG); /* nombre (ancho fijo) */
  UART_setColor(COM_PC, CYAN);
  put_str_w(song_names[idx], W_NAME);
  color_off();
  at(X_SONG_NUM, ROW_SONG); /* solo el digito de "(n/5" */
  put_num((uint16_t)(idx + 1));
  at(X_SONG_LEN, ROW_SONG); /* numero de notas */
  put_num_w(songs[idx].len, 3);
  at(X_POS + 4, ROW_PROG); /* total del avance "/nnn" */
  put_str_w("", 3);
  at(X_POS + 4, ROW_PROG);
  put_num(songs[idx].len);

  /* marcador '>' en la lista: se borra el viejo y se pone el nuevo */
  at(4, (uint8_t)(ROW_LIST + old_idx));
  UART_putchar(COM_PC, ' ');
  at(4, (uint8_t)(ROW_LIST + idx));
  UART_setColor(COM_PC, GREEN);
  UART_putchar(COM_PC, '>');
  color_off();
}

static void show_state(uint8_t st) {
  at(X_VAL, ROW_STATE);
  switch (st) {
  case ST_PLAY:
    UART_setColor(COM_PC, GREEN);
    put_str_w("> Reproduciendo", W_STATE);
    break;
  case ST_END:
    UART_setColor(COM_PC, YELLOW);
    put_str_w("Fin de la cancion", W_STATE);
    break;
  default:
    UART_setColor(COM_PC, RED);
    put_str_w("Detenido", W_STATE);
    break;
  }
  color_off();
  shown_state = st;
}

static void show_note(uint16_t freq, uint16_t ms) {
  at(X_FREQ, ROW_NOTE);
  if (ms == 0 || freq == 0)
    puts_s("  --"); /* sin nota o nota de silencio */
  else
    put_num_w(freq, 4);
  at(X_MS, ROW_NOTE);
  if (ms == 0)
    puts_s("  --");
  else
    put_num_w(ms, 4);
}

/* Barra de avance: solo se escriben los '#' nuevos */
static void show_progress(uint16_t pos, uint16_t len) {
  uint8_t fill = (uint8_t)(len ? ((uint32_t)pos * BAR_LEN) / len : 0);

  if (fill < shown_fill) { /* empezo otra cancion: se limpia la barra */
    at(X_BAR, ROW_PROG);
    put_repeat('.', shown_fill);
    shown_fill = 0;
  }
  if (fill > shown_fill) {
    at((uint8_t)(X_BAR + shown_fill), ROW_PROG);
    UART_setColor(COM_PC, GREEN);
    put_repeat('#', (uint8_t)(fill - shown_fill));
    color_off();
    shown_fill = fill;
  }
  at(X_POS, ROW_PROG);
  put_num_w(pos, 3);
  shown_pos = pos;
}

/* Volumen: solo la rayita que se agrega/quita, el digito y el porcentaje */
static void show_volume(void) {
  static const char *const duty[] = {"  mudo", " 0.8 %", " 1.6 %", " 3.1 %",
                                     " 6.3 %", "12.5 %", "  25 %", "  50 %"};
  uint8_t vol = Timer1_GetVolume();

  UART_setColor(COM_PC, YELLOW);
  while (shown_vol < vol) { /* sube: agrega '|' */
    at((uint8_t)(X_VBAR + shown_vol), ROW_VOL);
    UART_putchar(COM_PC, '|');
    shown_vol++;
  }
  color_off();
  while (shown_vol > vol) { /* baja: quita '|' */
    shown_vol--;
    at((uint8_t)(X_VBAR + shown_vol), ROW_VOL);
    UART_putchar(COM_PC, ' ');
  }
  at(X_VNUM, ROW_VOL);
  put_num(vol);
  at(X_DUTY, ROW_VOL);
  puts_s((char *)duty[vol]);
}

/* ------------------------------------------------------------------------ */
/*                                   Main                                   */
/* ------------------------------------------------------------------------ */
static void redraw_all(uint8_t idx) {
  uint16_t pos, freq, ms;

  draw_static();
  shown_fill = 0; /* la barra y el volumen se dibujaron vacios */
  shown_vol = 0;
  show_song(idx, idx);
  show_state(shown_state);
  Timer1_GetStatus(&pos, &freq, &ms);
  show_note(freq, ms);
  show_progress(pos, songs[idx].len);
  show_volume();
}

static void play(uint8_t idx) {
  Timer1_Play(songs[idx].notes, songs[idx].len);
  show_state(ST_PLAY);
  shown_pos = 0xFFFF; /* fuerza refrescar nota y avance */
}

int main(void) {
  uint8_t idx = 0; /* cancion actual */
  uint8_t old;
  uint16_t pos, freq, ms;
  uint64_t next_refresh;

  UART_Ini(COM_PC, UART_BAUD, 8, 0, 1); /* 8N1, habilita interrupciones */
  Timer0_Ini();
  Timer1_Freq_Gen(0); /* inicia en silencio (PB5 = 0) */

  redraw_all(idx);
  next_refresh = millis();

  while (1) {
    /* ---- teclado ---- */
    if (UART_available(COM_PC)) {
      switch (UART_getchar(COM_PC)) {
      case 'p':
      case 'P': /* Play Song */
        play(idx);
        break;
      case 's':
      case 'S': /* Stop */
        Timer1_Stop();
        show_state(ST_STOP);
        break;
      case 'V': /* Increase Volume */
        Timer1_Volume(1);
        show_volume();
        break;
      case 'v': /* Decrease Volume */
        Timer1_Volume(-1);
        show_volume();
        break;
      case 'n':
      case 'N': /* Next song */
        old = idx;
        idx = (uint8_t)((idx + 1) % NUM_SONGS);
        show_song(idx, old);
        play(idx);
        break;
      case 'b':
      case 'B': /* Previous song */
        old = idx;
        idx = (uint8_t)(idx ? idx - 1 : NUM_SONGS - 1);
        show_song(idx, old);
        play(idx);
        break;
      case 'r':
      case 'R': /* Redibujar todo */
        redraw_all(idx);
        break;
      default:
        break;
      }
    }

    /* ---- refresco de campos dinamicos (no bloqueante) ---- */
    if (millis() >= next_refresh) {
      next_refresh += REFRESH_MS;

      Timer1_GetStatus(&pos, &freq, &ms);
      if (pos != shown_pos) { /* cambio de nota: nota y avance */
        shown_pos = pos;
        show_note(freq, ms);
        show_progress(pos, songs[idx].len);
      }
      if (shown_state == ST_PLAY && !Timer1_IsPlaying()) {
        show_state(ST_END); /* la cancion termino sola */
      }
    }
  }
  return 0;
}

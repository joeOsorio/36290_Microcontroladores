/*
 * Main.c
 * Practica 8 - Uso del Temporizador/Contador 0 del ATmega2560
 *
 *  a) Timer0 en modo CTC como base de tiempo de 1 ms   (Timer0.c)
 *  b) ISR que solo cuenta milisegundos en 64 bits + millis()   (Timer0.c)
 *  c) UART0_AutoBaudRate(): ajusta el baud rate midiendo con el Timer0 la
 *     duracion del bit de inicio (8,000 .. 200,000 bauds)
 *  d) Reloj UNIX: Clock_Ini() y Clock_Date_Display() "hh:mm:ss dd/mm/aaaa"
 *
 * Archivos del proyecto: Main.c, Timer0.c, Timer0.h, UART.c, UART.h
 * (UART.c/UART.h: manejador por interrupciones de la Practica 7)
 */
/* F_CPU va ANTES de los #include (util/delay.h lo necesita) y el #ifndef
 * solo protege al #define: si compilar.sh ya lo pasa con -DF_CPU, no se
 * redefine, pero los #include se procesan SIEMPRE. */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "Timer0.h"
#include "UART.h" /* UART0: UART_Ini, UART_puts, UART_gotoxy, itoa, ... */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <inttypes.h>
#include <util/delay.h>

/* ------------------------------------------------------------------------ */
/*                           Auto Baud Rate (UART0)                          */
/* ------------------------------------------------------------------------ */
/* Limites en ciclos de reloj (prescalador 1 -> 1 ciclo = 62.5 ns) para la
 * duracion de un bit:
 *    200,000 bauds -> 16e6 / 200e3 =   80 ciclos
 *      8,000 bauds -> 16e6 /   8e3 = 2000 ciclos
 * Se deja ~10 % de margen y fuera de ese rango la medicion se descarta.     */
#define ABR_MIN_TICKS 72U
#define ABR_MAX_TICKS 2200U
#define ABR_MAX_OVF 9U /* 9 * 256 = 2304 > ABR_MAX_TICKS: pulso demasiado largo */

/* Ajuste por latencia de los ciclos de sondeo (ver reporte). El flanco de
 * subida se detecta con un ciclo de sondeo mas largo (revisa TOV0) que el de
 * bajada, por lo que en promedio se miden ~2 ciclos de mas. */
#define ABR_LATENCY 2U

#define RXD0_IS_HIGH() (PINE & (1 << PE0)) /* RXD0 = PE0 (pin digital 0) */

static uint16_t abr_ticks; /* ultima duracion medida del bit de inicio */

void UART0_AutoBaudRate(void) {
  uint8_t ovf;
  uint8_t tcnt;
  uint16_t ticks;
  uint32_t baud;

  /* RXD0 como entrada digital normal mientras se mide */
  UCSR0B = 0x00; /* apaga receptor/transmisor del UART0 */
  DDRE &= (uint8_t)~(1 << PE0);
  PORTE |= (1 << PE0); /* pull-up: linea en reposo = '1' */

  cli();         /* sin interrupciones: la medicion es por sondeo */
  TIMSK0 = 0x00; /* sin interrupciones del Timer0 */
  TCCR0A = 0x00; /* modo 0 (normal), cuenta 0x00..0xFF */
  TCCR0B = 0x00; /* timer detenido */

  do {
    ovf = 0;
    TCNT0 = 0x00;
    TIFR0 = (1 << TOV0); /* limpia bandera de desborde (se escribe 1) */

    while (!RXD0_IS_HIGH())
      ; /* 1) espera a que la linea este en reposo (alto) */
    while (RXD0_IS_HIGH())
      ; /* 2) espera el flanco de bajada: inicia el bit de inicio */

    TCCR0B = (1 << CS00); /* 3) arranca Timer0 con prescalador 1 (16 MHz) */

    while (!RXD0_IS_HIGH()) {    /* 4) cuenta mientras dure el bit de inicio (y el bit 0 es '1') */
      if (TIFR0 & (1 << TOV0)) { /* el Timer0 es de 8 bits: se extiende por software */
        TIFR0 = (1 << TOV0);
        if (++ovf >= ABR_MAX_OVF)
          break; /* demasiado largo (< 8,000 bauds o "break") */
      }
    }

    tcnt = TCNT0;  /* 5) captura la cuenta en el flanco de subida */
    TCCR0B = 0x00; /*    y detiene el timer */
    /* Carrera con el desborde: si TOV0 quedo activo y la cuenta leida es
     * pequena, el desborde ocurrio ANTES de leer TCNT0 y aun no se conto.
     * Si la cuenta es grande, el desborde fue despues de leerla. */
    if ((TIFR0 & (1 << TOV0)) && tcnt < 128)
      ovf++;

    ticks = (uint16_t)(((uint16_t)ovf << 8) | tcnt);
    if (ticks > ABR_LATENCY)
      ticks -= ABR_LATENCY;
  } while (ticks < ABR_MIN_TICKS || ticks > ABR_MAX_TICKS);

  abr_ticks = ticks;

  /* baud = F_CPU / ciclos_por_bit (redondeado). UART_Ini() calcula
   * UBRR0 = F_CPU / (8 * baud) - 1 con U2X0 = 1 (redondeado). */
  baud = (F_CPU + (ticks >> 1)) / ticks;
  UART_Ini(0, baud, 8, 0, 1); /* 8N1, habilita interrupciones (sei) */

  /* El resto del caracter de sincronizacion sigue llegando: se espera a
   * que termine (1 trama a 8,000 bauds = 1.25 ms) y se descarta lo que
   * haya alcanzado a entrar a la cola de recepcion. */
  _delay_ms(5);
  while (UART_available(0))
    (void)UART_getchar(0);
}

/* ------------------------------------------------------------------------ */
/*                                 Reloj                                     */
/* ------------------------------------------------------------------------ */
static uint64_t clk_epoch_ms; /* tiempo UNIX (ms) dado en Clock_Ini() */
static uint64_t clk_ref_ms;   /* valor de millis() en ese momento     */

static const uint8_t days_in_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static uint8_t is_leap(uint16_t year) {
  return (uint8_t)(((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0));
}

/* Nota: el parametro se llama epoch_ms (y no "millis") porque un parametro
 * con ese nombre ocultaria a la funcion millis() dentro de Clock_Ini(). */
void Clock_Ini(uint64_t epoch_ms) {
  clk_epoch_ms = epoch_ms;
  clk_ref_ms = millis();
}

/* Escribe un numero con 'width' digitos (relleno con ceros a la izquierda) */
static void put_num(uint16_t num, uint8_t width) {
  char str[6];
  uint8_t len = 0;

  itoa(num, str, 10);
  while (str[len])
    len++;
  while (len < width) {
    UART_putchar(0, '0');
    width--;
  }
  UART_puts(0, str);
}

/* Escribe un entero de 64 bits en decimal */
static void put_u64(uint64_t num) {
  char str[21];
  uint8_t i = 20;

  str[i] = '\0';
  do {
    str[--i] = (char)('0' + (uint8_t)(num % 10));
    num /= 10;
  } while (num);
  UART_puts(0, &str[i]);
}

void Clock_Date_Display(void) {
  uint64_t now_ms;
  uint32_t secs, rem;
  uint16_t days, year;
  uint8_t month, dim;

  now_ms = clk_epoch_ms + (millis() - clk_ref_ms);
  secs = (uint32_t)(now_ms / 1000); /* segundos UNIX (valido hasta 2106) */

  days = (uint16_t)(secs / 86400UL); /* dias completos desde 01/01/1970 */
  rem = secs % 86400UL;              /* segundos del dia actual */

  /* Ano: se restan anos completos (365 o 366 dias) */
  year = 1970;
  while (days >= (uint16_t)(365 + is_leap(year))) {
    days -= (uint16_t)(365 + is_leap(year));
    year++;
  }
  /* Mes: se restan meses completos (febrero 29 en ano bisiesto) */
  month = 0;
  while (1) {
    dim = days_in_month[month];
    if (month == 1 && is_leap(year))
      dim++;
    if (days < dim)
      break;
    days -= dim;
    month++;
  }

  /* "hh:mm:ss dd/mm/aaaa" */
  put_num((uint16_t)(rem / 3600UL), 2);
  UART_putchar(0, ':');
  put_num((uint16_t)((rem % 3600UL) / 60), 2);
  UART_putchar(0, ':');
  put_num((uint16_t)(rem % 60), 2);
  UART_putchar(0, ' ');
  put_num((uint16_t)(days + 1), 2);
  UART_putchar(0, '/');
  put_num((uint16_t)(month + 1), 2);
  UART_putchar(0, '/');
  put_num(year, 4);
}

/* ------------------------------------------------------------------------ */
static void IO_Ini(void) { DDRB |= 1 << PB7; /* LED L (pin 13) como salida */ }

int main(void) {
  char str[8];

  IO_Ini(); /* inicializa puertos E/S */

  /* El UART0 se inicializa dentro de la funcion de auto baud rate:
   * se espera un caracter con LSB = '1' (p.ej. 'U', 'a' o ENTER). */
  UART0_AutoBaudRate();

  UART_clrscr(0);
  UART_gotoxy(0, 5, 1);
  UART_puts(0, "Autobauding done. UBRR0=");
  itoa(UBRR0, str, 10);
  UART_puts(0, str);
  UART_puts(0, "  (bit de inicio = ");
  itoa(abr_ticks, str, 10);
  UART_puts(0, str);
  UART_puts(0, " ciclos)\n\r");

  Timer0_Ini();                /* Inicializar contador de millis (CTC, 1 ms) */
  Clock_Ini(1792522800000ULL); /* 20/10/2026 12:00:00 Tijuana = 19:00:00 UTC */

  while (1) {               /* == main loop == */
    if (Timer0_SecFlag()) { /* ¿ha pasado un Segundo? */
      UART_gotoxy(0, 5, 2);
      Clock_Date_Display();
      UART_gotoxy(0, 5, 3);
      UART_puts(0, "millis = ");
      put_u64(millis());
      /* Parpadea LED L */
      PINB = 1 << PB7;
    }
  } /* fin del loop principal */
  return 0; /* <-- no se llega aqui */
}

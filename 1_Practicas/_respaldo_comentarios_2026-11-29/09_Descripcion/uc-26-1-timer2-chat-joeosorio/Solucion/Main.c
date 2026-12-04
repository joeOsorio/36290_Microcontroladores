/* Practica 9 - Uso del Temporizador2/Contador2 del ATmega1280/2560 y chat
 *
 * Parte 1:
 *  a) Timer2_Ini(baseT): Timer2 con cristal de 32.768 kHz, IRQ cada 1..8 s (Timer2.c)
 *  b) Reloj de 24 h "hh:mm:ss" desplegado por UART0
 *  c) Clock_Ini(), Clock_Update(), Clock_Display()
 *  d) Comparacion contra millis() (Timer0, cristal de 16 MHz)
 *
 * Parte 2: chat UART0 ("Yo", la PC) <-> UART2 ("Invitado", la otra tarjeta)
 *  SendPacket() / ReceivePacket() con la trama:
 *    0xC0 0xD1 0xCE | Length N | Chksm8 | Data 0 .. Data N-1 | Chksm16_L Chksm16_H
 *     preambulo       encabezado          carga util
 *
 * Archivos del proyecto: Main.c, Timer0.c/.h (P8), Timer2.c/.h, UART.c/.h (P7)
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "Timer0.h"
#include "Timer2.h"
#include "UART.h" /* UART_Ini, UART_puts, UART_gotoxy, itoa, ... */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <inttypes.h>
#include <util/delay.h>

#define TIME_INTERVAL 7 /* base de tiempo del Timer2 en segundos (1..8) */

#define COM_PC 0   /* UART0: terminal de la PC ("Yo")          */
#define COM_CHAT 2 /* UART2: la otra tarjeta ("Invitado")       */
#define CHAT_BAUD 115200UL

/* ------------------------------------------------------------------------ */
/*                       Pantalla (secuencias VT100)                         */
/* ------------------------------------------------------------------------ */
#define ROW_ABR 1    /* mensaje de autobauding          */
#define ROW_CLOCK 2  /* reloj hh:mm:ss                  */
#define ROW_MILLIS 3 /* millis y diferencia             */
#define ROW_STATUS 5 /* "Online/Offline"                */
#define ROW_CHAT0 6  /* primera linea del historial     */
#define ROW_CHAT1 17 /* ultima linea del historial      */
#define ROW_SEP 18   /* separador                       */
#define ROW_INPUT 19 /* linea de captura                */
#define COL_INPUT 7  /* despues de "Yo > "              */

#define MSG_MAX 48 /* caracteres maximos por mensaje que escribe el usuario */

static void clr_eol(void) { UART_puts(COM_PC, "\x1B[K"); }    /* borra hasta fin de linea */
static void color_off(void) { UART_puts(COM_PC, "\x1B[0m"); } /* atributos por defecto */

/* Escribe un numero con 'width' digitos (relleno con ceros a la izquierda) */
static void put_num(uint16_t num, uint8_t width) {
  char str[6];
  uint8_t len = 0;

  itoa(num, str, 10);
  while (str[len])
    len++;
  while (len < width) {
    UART_putchar(COM_PC, '0');
    width--;
  }
  UART_puts(COM_PC, str);
}

/* Escribe un entero de 64 bits en decimal (itoa() solo maneja 16 bits) */
static void put_u64(uint64_t num) {
  char str[21];
  uint8_t i = 20;

  str[i] = '\0';
  do {
    str[--i] = (char)('0' + (uint8_t)(num % 10));
    num /= 10;
  } while (num);
  UART_puts(COM_PC, &str[i]);
}

static void put_i32(int32_t num) {
  if (num < 0) {
    UART_putchar(COM_PC, '-');
    put_u64((uint64_t)(-(int64_t)num));
  } else {
    UART_putchar(COM_PC, '+');
    put_u64((uint64_t)num);
  }
}

/* ------------------------------------------------------------------------ */
/*                    Auto Baud Rate (UART0) - Practica 8                    */
/* ------------------------------------------------------------------------ */
#define ABR_MIN_TICKS 72U   /* 200,000 bauds -> 80 ciclos por bit   */
#define ABR_MAX_TICKS 2200U /*   8,000 bauds -> 2000 ciclos por bit */
#define ABR_MAX_OVF 9U
#define ABR_LATENCY 2U
#define RXD0_IS_HIGH() (PINE & (1 << PE0)) /* RXD0 = PE0 */

void UART0_AutoBaudRate(void) {
  uint8_t ovf;
  uint8_t tcnt;
  uint16_t ticks;
  uint32_t baud;

  UCSR0B = 0x00; /* RXD0 como entrada digital mientras se mide */
  DDRE &= (uint8_t)~(1 << PE0);
  PORTE |= (1 << PE0);

  cli();
  TIMSK0 = 0x00;
  TCCR0A = 0x00; /* Timer0 en modo normal */
  TCCR0B = 0x00;

  do {
    ovf = 0;
    TCNT0 = 0x00;
    TIFR0 = (1 << TOV0);

    while (!RXD0_IS_HIGH())
      ; /* espera reposo */
    while (RXD0_IS_HIGH())
      ; /* flanco de bajada: bit de inicio */

    TCCR0B = (1 << CS00); /* prescalador 1 */

    while (!RXD0_IS_HIGH()) {
      if (TIFR0 & (1 << TOV0)) {
        TIFR0 = (1 << TOV0);
        if (++ovf >= ABR_MAX_OVF)
          break;
      }
    }

    tcnt = TCNT0;
    TCCR0B = 0x00;
    if ((TIFR0 & (1 << TOV0)) && tcnt < 128)
      ovf++;

    ticks = (uint16_t)(((uint16_t)ovf << 8) | tcnt);
    if (ticks > ABR_LATENCY)
      ticks -= ABR_LATENCY;
  } while (ticks < ABR_MIN_TICKS || ticks > ABR_MAX_TICKS);

  baud = (F_CPU + (ticks >> 1)) / ticks;
  UART_Ini(COM_PC, baud, 8, 0, 1); /* 8N1, habilita interrupciones (sei) */

  _delay_ms(5); /* descarta el resto del caracter de sincronizacion */
  while (UART_available(COM_PC))
    (void)UART_getchar(COM_PC);
}

/* ------------------------------------------------------------------------ */
/*                            Reloj de 24 horas                              */
/* ------------------------------------------------------------------------ */
static uint8_t clk_hr, clk_min, clk_seg;

void Clock_Ini(uint8_t hr, uint8_t min, uint8_t seg) {
  clk_hr = (uint8_t)(hr % 24);
  clk_min = (uint8_t)(min % 60);
  clk_seg = (uint8_t)(seg % 60);
}

/* Avanza el reloj 'seg' segundos (la base de tiempo del Timer2) con acarreo
 * a minutos y horas; despues de 23:59:59 sigue 00:00:00. */
void Clock_Update(uint8_t seg) {
  uint16_t s, m;

  s = (uint16_t)(clk_seg + seg);
  clk_seg = (uint8_t)(s % 60);
  m = (uint16_t)(clk_min + s / 60); /* acarreo a minutos */
  clk_min = (uint8_t)(m % 60);
  clk_hr = (uint8_t)((clk_hr + m / 60) % 24); /* acarreo a horas, formato 24 h */
}

/* "hh:mm:ss" en la posicion actual del cursor */
void Clock_Display(void) {
  put_num(clk_hr, 2);
  UART_putchar(COM_PC, ':');
  put_num(clk_min, 2);
  UART_putchar(COM_PC, ':');
  put_num(clk_seg, 2);
}

/* ------------------------------------------------------------------------ */
/*                  Trama: preambulo, encabezado y carga util                */
/* ------------------------------------------------------------------------ */
#define PRE0 0xC0
#define PRE1 0xD1 /* "0xDI" en la hoja: C0 D1 CE = "CODICE" */
#define PRE2 0xCE
#define PKT_TIMEOUT_MS 100 /* tiempo maximo entre bytes de una misma trama */

/* Transmite por UART2: preambulo, Length, Chksm8, datos y Chksm16.
 *   Chksm8  = complemento a 2 de Length          -> Length + Chksm8 = 0x00
 *   Chksm16 = complemento a 2 de la suma de datos -> suma + Chksm16 = 0x0000 */
void SendPacket(uint8_t *data, uint8_t len) {
  uint16_t sum = 0;
  uint8_t i;

  if (len == 0)
    return; /* no se envian tramas vacias */

  UART_putchar(COM_CHAT, (char)PRE0);
  UART_putchar(COM_CHAT, (char)PRE1);
  UART_putchar(COM_CHAT, (char)PRE2);
  UART_putchar(COM_CHAT, (char)len);
  UART_putchar(COM_CHAT, (char)(uint8_t)(0U - len)); /* Chksm8 */

  for (i = 0; i < len; i++) {
    UART_putchar(COM_CHAT, (char)data[i]);
    sum = (uint16_t)(sum + data[i]);
  }

  sum = (uint16_t)(0U - sum);                        /* complemento a 2 de 16 bits */
  UART_putchar(COM_CHAT, (char)(uint8_t)sum);        /* Chksm16_L */
  UART_putchar(COM_CHAT, (char)(uint8_t)(sum >> 8)); /* Chksm16_H */
}

/* Estados de la maquina de recepcion */
enum { ST_PRE0, ST_PRE1, ST_PRE2, ST_LEN, ST_CHK8, ST_DATA, ST_CHK16L, ST_CHK16H };

static uint16_t rx_bad;   /* tramas descartadas por checksum */
static uint16_t rx_bytes; /* diagnostico: bytes recibidos por UART2 */

/* No bloqueante: procesa los bytes que haya en la cola de UART2. Regresa la
 * cantidad de datos cuando termina de recibir una trama integra (y los copia
 * en 'data', de al menos 255 bytes); regresa 0 si aun no hay trama completa
 * o si la trama recibida estaba corrupta. */
uint8_t ReceivePacket(uint8_t *data) {
  static uint8_t state = ST_PRE0;
  static uint8_t buf[255]; /* los datos se juntan aqui entre llamadas */
  static uint8_t len, idx, chk_l;
  static uint16_t sum;
  static uint64_t t_last;
  uint8_t b, i;

  /* Si la trama se quedo a medias (se desconecto el cable, se perdio un
   * byte), se descarta y se vuelve a buscar el preambulo. */
  if (state != ST_PRE0 && (millis() - t_last) > PKT_TIMEOUT_MS)
    state = ST_PRE0;

  while (UART_available(COM_CHAT)) {
    b = (uint8_t)UART_getchar(COM_CHAT);
    rx_bytes++;
    t_last = millis();

    switch (state) {
    case ST_PRE0:
      if (b == PRE0)
        state = ST_PRE1;
      break;
    case ST_PRE1:
      state = (b == PRE1) ? ST_PRE2 : (b == PRE0 ? ST_PRE1 : ST_PRE0);
      break;
    case ST_PRE2:
      state = (b == PRE2) ? ST_LEN : (b == PRE0 ? ST_PRE1 : ST_PRE0);
      break;
    case ST_LEN:
      len = b;
      state = ST_CHK8;
      break;
    case ST_CHK8: /* integridad del encabezado: Length + Chksm8 = 0 */
      if (len != 0 && (uint8_t)(len + b) == 0) {
        idx = 0;
        sum = 0;
        state = ST_DATA;
      } else {
        rx_bad++;
        state = (b == PRE0) ? ST_PRE1 : ST_PRE0;
      }
      break;
    case ST_DATA:
      buf[idx++] = b;
      sum = (uint16_t)(sum + b);
      if (idx == len)
        state = ST_CHK16L;
      break;
    case ST_CHK16L:
      chk_l = b;
      state = ST_CHK16H;
      break;
    case ST_CHK16H: /* integridad de los datos: suma + Chksm16 = 0  <=>  Chksm16 = -suma */
      state = ST_PRE0;
      /* Se compara byte por byte contra el checksum esperado. No se arma el
       * valor con ((uint16_t)b << 8): el avr-gcc de AVR Studio 5.1 compila mal
       * esa expresion aqui (pierde b) y todas las tramas salian invalidas. */
      sum = (uint16_t)(0U - sum);
      if (chk_l == (uint8_t)sum && b == (uint8_t)(sum >> 8)) {
        for (i = 0; i < len; i++)
          data[i] = buf[i];
        return len;
      }
      rx_bad++;
      break;
    }
  }
  return 0;
}

/* ------------------------------------------------------------------------ */
/*                                   Chat                                    */
/* ------------------------------------------------------------------------ */
#define WHO_YO 0
#define WHO_INVITADO 1

static uint8_t in_buf[MSG_MAX]; /* lo que el usuario va escribiendo */
static uint8_t in_len;
static uint8_t chat_row = ROW_CHAT0; /* siguiente renglon libre del historial */

/* Deja el cursor al final de lo que se esta escribiendo */
static void Input_Cursor(void) { UART_gotoxy(COM_PC, (uint8_t)(COL_INPUT + in_len), ROW_INPUT); }

static void Input_Redraw(void) {
  UART_gotoxy(COM_PC, 1, ROW_INPUT);
  UART_puts(COM_PC, "Yo > ");
  clr_eol();
  Input_Cursor();
}

static void Chat_Ini(void) {
  UART_gotoxy(COM_PC, 5, ROW_STATUS);
  UART_puts(COM_PC, "Online/Offline"); /* por ahora estatico */
  UART_gotoxy(COM_PC, 1, ROW_SEP);
  UART_puts(COM_PC, "------------------------------------------------------------");
  /* Region de desplazamiento (DECSTBM): solo el historial hace scroll */
  UART_puts(COM_PC, "\x1B[");
  put_num(ROW_CHAT0, 1);
  UART_putchar(COM_PC, ';');
  put_num(ROW_CHAT1, 1);
  UART_putchar(COM_PC, 'r');
  Input_Redraw();
}

/* Agrega "HH:MM:SS - Quien : Mensaje" al historial */
static void Chat_AddLine(uint8_t who, uint8_t *msg, uint8_t len) {
  uint8_t i;

  if (chat_row <= ROW_CHAT1) {
    UART_gotoxy(COM_PC, 1, chat_row++);
  } else { /* historial lleno: sube una linea dentro de la region */
    UART_gotoxy(COM_PC, 1, ROW_CHAT1);
    UART_puts(COM_PC, "\n\r");
  }
  UART_setColor(COM_PC, who == WHO_YO ? CYAN : GREEN);
  Clock_Display();
  UART_puts(COM_PC, who == WHO_YO ? " - Yo : " : " - Invitado: ");
  for (i = 0; i < len; i++) /* solo caracteres imprimibles en pantalla */
    UART_putchar(COM_PC, (msg[i] >= ' ' && msg[i] < 0x7F) ? (char)msg[i] : '?');
  color_off();
  clr_eol();
  Input_Cursor();
}

/* No bloqueante: revisa lo que el usuario escribe en UART0 para formar un
 * paquete y revisa si llego un paquete por UART2. */
void ProcessChat(void) {
  static uint8_t rx[255];
  uint8_t n;
  char c;

  while (UART_available(COM_PC)) {
    c = UART_getchar(COM_PC);
    if (c == '\r' || c == '\n') { /* ENTER: se envia el mensaje */
      if (in_len) {
        SendPacket(in_buf, in_len);
        Chat_AddLine(WHO_YO, in_buf, in_len);
        in_len = 0;
        Input_Redraw();
      }
    } else if (c == '\b' || c == 0x7F) { /* BACKSPACE / DEL */
      if (in_len) {
        in_len--;
        UART_puts(COM_PC, "\b \b");
      }
    } else if (c >= ' ' && c < 0x7F && in_len < MSG_MAX) {
      in_buf[in_len++] = (uint8_t)c;
      UART_putchar(COM_PC, c); /* eco */
    }
  }

  n = ReceivePacket(rx);
  if (n)
    Chat_AddLine(WHO_INVITADO, rx, n);
}

/* ------------------------------------------------------------------------ */
int main(void) {
  char str[8];
  uint64_t ms0;       /* millis() al arrancar el Timer2 */
  uint32_t t2_ms = 0; /* tiempo medido con el Timer2 (ms) */
  int32_t diff;

  UART_Ini(COM_CHAT, CHAT_BAUD, 8, 0, 1); /* UART2: chat con la otra tarjeta */
  /* Pull-up en RXD2 (PH0): si el cable del otro TX2 se suelta, la entrada ya no
   * queda al aire captando al TX2 vecino (uno se "escuchaba" a si mismo como
   * Invitado); la linea se queda en reposo ('1') y simplemente no llega nada. */
  PORTH |= (1 << PH0);
  UART0_AutoBaudRate(); /* UART0: teclear 'U' o ENTER en la terminal */

  UART_clrscr(COM_PC);
  UART_gotoxy(COM_PC, 5, ROW_ABR);
  UART_puts(COM_PC, "Autobauding done. UBRR0=");
  itoa(UBRR0, str, 10);
  UART_puts(COM_PC, str);

  Timer0_Ini();              /* Inicializar contador de millis (16 MHz)   */
  Timer2_Ini(TIME_INTERVAL); /* Inicializar Timer2 para 7 s (detecta el cristal) */
  UART_gotoxy(COM_PC, 5, 4);
  UART_puts(COM_PC, Timer2_UsaCristal() ? "Timer2: cristal 32.768 kHz"
                                        : "Timer2: reloj interno 16 MHz (sin cristal)");
  ms0 = millis();
  Clock_Ini(23, 59, 50);

  UART_gotoxy(COM_PC, 5, ROW_CLOCK);
  Clock_Display();
  Chat_Ini();

  while (1) {            /* == main loop == */
    if (Timer2_Flag()) { /* ¿Ya expiro el Timer2? */
      Clock_Update(TIME_INTERVAL);
      t2_ms += TIME_INTERVAL * 1000UL;
      diff = (int32_t)((millis() - ms0) - t2_ms); /* Timer0 - Timer2 */

      UART_gotoxy(COM_PC, 5, ROW_CLOCK);
      Clock_Display();
      UART_gotoxy(COM_PC, 5, ROW_MILLIS);
      UART_puts(COM_PC, "millis=");
      put_u64(millis());
      UART_puts(COM_PC, "  Timer2=");
      put_u64(t2_ms);
      /*       UART_puts(COM_PC, " ms  dif=");
            put_i32(diff);
            UART_puts(COM_PC, " ms");
            UART_puts(COM_PC, "  RX2=");
            put_u64(rx_bytes);
            UART_puts(COM_PC, " malas=");
            put_u64(rx_bad); */
      clr_eol();
      Input_Cursor(); /* regresa el cursor a la linea de captura */
    }
    ProcessChat(); /* atiende el chat sin bloquear */
  } /* fin del loop principal */
  return 0; /* <-- no se llega aqui */
}

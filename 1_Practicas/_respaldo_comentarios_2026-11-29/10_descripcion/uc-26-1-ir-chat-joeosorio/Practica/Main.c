/*
 * Main.c
 * Practica 10 - Transmision/Recepcion serie a traves de luz infrarroja
 *
 * Reutiliza el chat de la P9, pero ahora la otra tarjeta no va por cable:
 *   TX: Timer2 genera la portadora de ~38 kHz (PWM en OC2B) y la prende /
 *       apaga bit por bit para mandar la trama (Timer2.c).
 *   RX: el receptor HX1838/VS1838 demodula y su salida DATA entra a RXD2,
 *       que recibe como un UART normal a IR_BAUD (4,273 baud).
 *
 *  IR_SendPacket() / IR_ReceivePacket() con la misma trama de la P9:
 *    0xC0 0xD1 0xCE | Length N | Chksm8 | Data 0 .. Data N-1 | Chksm16_L Chksm16_H
 *     preambulo       encabezado          carga util
 *
 * Conexiones (Mega 2560):
 *   OC2B (PH6, pin 9)  -> R3 -> LED IR -> GND
 *   RXD2 (PH0, pin 17) <- DATA del VS1838 (VCC con R2 = 100 ohm, GND)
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

/* #include <avr/io.h>
   incluir lo necesario para usar UART, Timers, etc */

#define COM_PC 0 /* UART0: terminal de la PC ("Yo")                 */
#define COM_IR 2 /* UART2: solo recibe, lo que llega del VS1838     */

/* 1 -> mientras transmito apago el receptor (RXEN2) para no leer mi propio
 *      LED rebotado ("eco").
 * 0 -> prueba con UNA sola tarjeta: apunto el LED a mi propio receptor y
 *      lo que mando me llega como "Invitado".                            */
#define IR_NO_ECHO 1
#define IR_RX_GUARD_MS 3 /* espera despues de transmitir antes de escuchar */

/* ------------------------------------------------------------------------ */
/*                       Pantalla (secuencias VT100)                         */
/* ------------------------------------------------------------------------ */
#define ROW_ABR 1    /* mensaje de autobauding          */
#define ROW_CLOCK 2  /* reloj hh:mm:ss                  */
#define ROW_IRINFO 3 /* baudrate IR y contadores        */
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
/* En la P10 el Timer2 ya es la portadora, asi que el reloj avanza con el
 * segundo del Timer0 (Timer0_SecFlag) en lugar de la IRQ de 7 s del Timer2. */
static uint8_t clk_hr, clk_min, clk_seg;

void Clock_Ini(uint8_t hr, uint8_t min, uint8_t seg) {
  clk_hr = (uint8_t)(hr % 24);
  clk_min = (uint8_t)(min % 60);
  clk_seg = (uint8_t)(seg % 60);
}

/* Avanza el reloj 'seg' segundos con acarreo a minutos y horas;
 * despues de 23:59:59 sigue 00:00:00. */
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
#define PKT_TIMEOUT_MS 100 /* tiempo maximo entre bytes (a 4273 baud un byte = 2.3 ms) */

static uint16_t ir_tx_cnt; /* tramas enviadas                     */
static uint16_t ir_rx_cnt; /* tramas recibidas integras           */
static uint16_t rx_bad;    /* tramas descartadas por checksum     */
static uint16_t ir_raw;    /* P10 diag: bytes crudos que llegaron a RX2   */
static uint8_t ir_last[8]; /* P10 diag: ultimos 8 bytes crudos            */
static uint8_t ir_last_i;
#if IR_NO_ECHO
static uint8_t rx_off; /* 1 mientras el receptor esta apagado por TX */
#endif

/* Transmite por IR: preambulo, Length, Chksm8, datos y Chksm16.
 *   Chksm8  = complemento a 2 de Length          -> Length + Chksm8 = 0x00
 *   Chksm16 = complemento a 2 de la suma de datos -> suma + Chksm16 = 0x0000
 * Los bytes se encolan en el modulador del Timer2, que los saca solo por
 * interrupcion; aqui unicamente se arma la trama. */
void IR_SendPacket(uint8_t *data, uint8_t len) {
  uint16_t sum = 0;
  uint8_t i;

  if (len == 0)
    return; /* no se envian tramas vacias */

#if IR_NO_ECHO
  UCSR2B &= (uint8_t)~(1 << RXEN2); /* Apago el receptor: no quiero oir mi eco */
  rx_off = 1;
#endif

  Timer2_putchar(PRE0);
  Timer2_putchar(PRE1);
  Timer2_putchar(PRE2);
  Timer2_putchar(len);
  Timer2_putchar((uint8_t)(0U - len)); /* Chksm8 */

  for (i = 0; i < len; i++) {
    Timer2_putchar(data[i]);
    sum = (uint16_t)(sum + data[i]);
  }

  sum = (uint16_t)(0U - sum);          /* complemento a 2 de 16 bits */
  Timer2_putchar((uint8_t)sum);        /* Chksm16_L */
  Timer2_putchar((uint8_t)(sum >> 8)); /* Chksm16_H */
  ir_tx_cnt++;

  /* Implementar, empaqueta los datos de acuerdo a la especificacion y lo envia por OC2B,
     Estos datos tendran que ser modulados a la frecuencia portadora del foto transistor
     mediante el PWM del Timer2. */
}

/* Estados de la maquina de recepcion */
enum { ST_PRE0, ST_PRE1, ST_PRE2, ST_LEN, ST_CHK8, ST_DATA, ST_CHK16L, ST_CHK16H };

/* No bloqueante: procesa los bytes que haya en la cola de UART2 (lo que
 * demodulo el VS1838). Regresa la cantidad de datos cuando termina de
 * recibir una trama integra (y los copia en 'data', de al menos 255 bytes);
 * regresa 0 si aun no hay trama completa o si llego corrupta.            */
uint8_t IR_ReceivePacket(uint8_t *data) {
  static uint8_t state = ST_PRE0;
  static uint8_t buf[255]; /* los datos se juntan aqui entre llamadas */
  static uint8_t len, idx, chk_l;
  static uint16_t sum;
  static uint64_t t_last;
  uint8_t b, i;

  /* Si la trama se quedo a medias (alguien tapo el LED, se perdio un byte
   * por luz ambiental), se descarta y se vuelve a buscar el preambulo. */
  if (state != ST_PRE0 && (millis() - t_last) > PKT_TIMEOUT_MS)
    state = ST_PRE0;

  while (UART_available(COM_IR)) {
    b = (uint8_t)UART_getchar(COM_IR);
    ir_raw++;                        /* diagnostico: cuento todo lo que llega */
    ir_last[ir_last_i++ & 0x07] = b; /* y guardo los ultimos 8 bytes          */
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
    case ST_CHK16H: /* integridad de los datos: suma + Chksm16 = 0 */
      state = ST_PRE0;
      /* OJO: antes era if ((uint16_t)(sum + (((uint16_t)b << 8) | chk_l)) == 0)
       * y el avr-gcc de AVR Studio 5.1 lo compila mal: al armar (b << 8)
       * copia un registro equivocado al byte alto (queda 0x00), asi que TODA
       * trama salia con Err aunque los bytes llegaran perfectos.
       * Ahora calculo el Chksm16 esperado (igual que en IR_SendPacket, que si
       * compila bien) y lo comparo byte por byte, sin corrimientos a la izq. */
      sum = (uint16_t)(0U - sum); /* Chksm16 que deberia haber llegado */
      if ((uint8_t)sum == chk_l && (uint8_t)(sum >> 8) == b) {
        for (i = 0; i < len; i++)
          data[i] = buf[i];
        ir_rx_cnt++;
        return len;
      }
      rx_bad++;
      break;
    }
  }
  return 0;
  /* Implementar, procesa RXD2 un paquete de acuerdo a la especificación */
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

/* "IR 4273 baud  TX=n  RX=n  Err=n" */
/* Escribe un byte en hexadecimal con 2 digitos */
static void put_hex(uint8_t v) {
  const char hx[] = "0123456789ABCDEF";
  UART_putchar(COM_PC, hx[v >> 4]);
  UART_putchar(COM_PC, hx[v & 0x0F]);
}

/* Linea 2 (diagnostico): "Bytes=n  FE=n  Ult: xx xx xx xx xx xx xx xx" */
static void IR_Info(void) {
  uint8_t i;

  UART_gotoxy(COM_PC, 5, ROW_IRINFO);
  UART_puts(COM_PC, "IR ");
  put_num((uint16_t)IR_BAUD, 1);
  UART_puts(COM_PC, " baud  TX=");
  put_num(ir_tx_cnt, 1);
  UART_puts(COM_PC, "  RX=");
  put_num(ir_rx_cnt, 1);
  UART_puts(COM_PC, "  Err=");
  put_num(rx_bad, 1);
  clr_eol();

  /* Diagnostico: si Bytes no sube -> no llega nada al pin 17 (cable/receptor).
   * Si sube FE -> llega senal pero a otro baudrate (cargar las 2 placas igual)
   * o el VS1838 deforma los bits. Si Bytes sube y RX no -> bytes corruptos. */
  UART_gotoxy(COM_PC, 5, ROW_IRINFO + 1);
  UART_puts(COM_PC, "Bytes=");
  put_num(ir_raw, 1);
  UART_puts(COM_PC, "  FE=");
  put_num(UART_rxErrors(COM_IR), 1);
  UART_puts(COM_PC, "  Ult:");
  for (i = 0; i < 8; i++) { /* del mas viejo al mas nuevo */
    UART_putchar(COM_PC, ' ');
    put_hex(ir_last[(uint8_t)(ir_last_i + i) & 0x07]);
  }
  clr_eol();
}

static void Chat_Ini(void) {
  UART_gotoxy(COM_PC, 5, ROW_STATUS);
  UART_puts(COM_PC, "Online/Offline"); /* por ahora estatico (igual que en la P9) */
  UART_gotoxy(COM_PC, 1, ROW_SEP);
  UART_puts(COM_PC, "------------------------------------------------------------");
  /* Region de desplazamiento (DECSTBM): solo el historial hace scroll */
  UART_puts(COM_PC, "\x1B[");
  put_num(ROW_CHAT0, 1);
  UART_putchar(COM_PC, ';');
  put_num(ROW_CHAT1, 1);
  UART_putchar(COM_PC, 'r');
  IR_Info();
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
  IR_Info();
  Input_Cursor();
}

/* No bloqueante: revisa lo que el usuario escribe en UART0 para formar un
 * paquete y revisa si llego un paquete por IR (UART2). */
void ProcessChat(void) {
  static uint8_t rx[255];
#if IR_NO_ECHO
  static uint64_t t_txend;
#endif
  uint8_t n;
  char c;

  while (UART_available(COM_PC)) {
    c = UART_getchar(COM_PC);
    if (c == '\r' || c == '\n') { /* ENTER: se envia el mensaje */
      if (in_len) {
        IR_SendPacket(in_buf, in_len);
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

#if IR_NO_ECHO
  /* Cuando el Timer2 termina de modular, espero unos ms (el VS1838 tarda en
   * soltar su salida) y vuelvo a prender el receptor de UART2. */
  if (rx_off) {
    if (Timer2_TxBusy()) {
      t_txend = millis();
    } else if ((millis() - t_txend) > IR_RX_GUARD_MS) {
      UCSR2B |= (1 << RXEN2);
      rx_off = 0;
    }
  }
#endif

  n = IR_ReceivePacket(rx);
  if (n)
    Chat_AddLine(WHO_INVITADO, rx, n);
}

/* ------------------------------------------------------------------------ */
int main(void) {
  char str[8];

  UART_Ini(COM_IR, IR_BAUD, 8, 0, 1); /* UART2: solo RX del receptor IR (~4273 baud) */
  UART0_AutoBaudRate();               /* UART0: teclear 'U' o ENTER en la terminal   */

  UART_clrscr(COM_PC);
  UART_gotoxy(COM_PC, 5, ROW_ABR);
  UART_puts(COM_PC, "Autobauding done. UBRR0=");
  itoa(UBRR0, str, 10);
  UART_puts(COM_PC, str);

  Timer0_Ini(); /* Inicializar contador de millis.            */
  Timer2_Ini(); /* Portadora de 38 kHz en OC2B (apagada)      */
  Clock_Ini(23, 59, 50);

  UART_gotoxy(COM_PC, 5, ROW_CLOCK);
  Clock_Display();
  Chat_Ini();

  while (1) {               /* == main loop ==              */
    if (Timer0_SecFlag()) { /* ¿Ya paso un segundo?         */
      Clock_Update(1);
      UART_gotoxy(COM_PC, 5, ROW_CLOCK);
      Clock_Display();
      IR_Info();      /* refresca contadores cada segundo (antes solo con el chat) */
      Input_Cursor(); /* regresa el cursor a la linea de captura */
    }
    /* Handle any incoming packets or user input */
    ProcessChat();
  } /* fin del loop principal           */
  return 0; /* <-- no se llega aqui             */

  /* --- main original del profe ---
   * UART_Ini(0,12345,8,0,1)  -> lo reemplaza UART0_AutoBaudRate()
   * UART_Ini(2,4250,8,0,1)   -> IR_BAUD = 4273 (sale de la portadora / 9)
   * clrscr(0); gotoxy(0,5,1) -> UART_clrscr(); UART_gotoxy() de mi UART.c
   * UART_puts(0,'\n\r')      -> era un char, no una cadena (no compila)
   *
  UART_Ini(0,12345,8,0,1);
  UART_Ini(2,4250,8,0,1);
  UART0_AutoBaudRate();

  clrscr(0);
  gotoxy(0,5,1);
  UART_puts(0,"Autobauding done. UBRR0=");
  itoa(UBRR0,str,10);
  UART_puts(0,str);
  UART_puts(0,'\n\r');

  Timer0_Ini();
  Clock_Ini(23,59,50);

  while(1){
      ProcessChat();
  }
  return 0;
  */
}

/* Practica 7 - Periferico de comunicacion serie (UART0..UART3) ATmega1280/2560
 *
 * Esquema por INTERRUPCIONES con una cola circular de transmision y otra de
 * recepcion por cada UART:
 *
 *  TX (Figura 1):
 *    UART_putchar() -> [cola TX] -> ISR(USARTn_UDRE_vect) -> UDRn
 *    UART_putchar() mete el dato en la cola (si esta llena espera a que la
 *    ISR libere un lugar) y habilita UDRIEn. La ISR de "registro de datos
 *    vacio" saca un dato por cada interrupcion y lo escribe en UDRn; cuando
 *    la cola queda vacia deshabilita UDRIEn para no ser invocada sin parar.
 *
 *  RX (Figura 2):
 *    UDRn -> ISR(USARTn_RX_vect) -> [cola RX] -> UART_getchar()
 *    La ISR de "recepcion completa" mete el dato recibido en la cola.
 *    UART_available() indica si hay datos y UART_getchar() los saca
 *    (esperando si la cola esta vacia).
 *
 * Nota: en avr-libc los nombres SIG_USARTx_DATA / SIG_USARTx_RECV de la hoja
 * son los antiguos; los actuales son USARTx_UDRE_vect / USARTx_RX_vect.
 */

/* Frecuencia del ATmega2560 a 16 MHz; si se utiliza otro MCU se cambia.
 * De igual forma, mi script de compilacion la define con -DF_CPU. */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "UART.h"
#include <avr/interrupt.h>
#include <avr/io.h>

#define NUM_UARTS 4
#define BUF_MASK (BUFFER_SIZE - 1)
#define NEXT(i) ((unsigned char)(((i) + 1) & BUF_MASK))

#if (BUFFER_SIZE & BUF_MASK) != 0
#error "BUFFER_SIZE debe ser potencia de 2"
#endif

/* Los 4 USART del ATmega2560 tienen el mismo mapa de registros:
 * UCSRnA, UCSRnB, UCSRnC, (reservado), UBRRnL, UBRRnH, UDRn
 * Solo cambia la direccion base: 0xC0, 0xC8, 0xD0 y 0x130.
 * El campo "reserved" rellena el hueco (base + 3) para que UBRRnL caiga
 * en base + 4 y UDRn en base + 6. */
typedef struct {
  volatile uint8_t ucsrna;
  volatile uint8_t ucsrnb;
  volatile uint8_t ucsrnc;
  volatile uint8_t reserved;
  volatile uint8_t ubrrnl;
  volatile uint8_t ubrrnh;
  volatile uint8_t udrn;
} uart_reg_t;

/* Arreglo de apuntadores: cada casilla apunta al inicio (UCSRnA) de un UART */
static uart_reg_t *const uart_regs[NUM_UARTS] = {(uart_reg_t *)&UCSR0A, (uart_reg_t *)&UCSR1A,
                                                 (uart_reg_t *)&UCSR2A, (uart_reg_t *)&UCSR3A};

/* Colas circulares: una de TX y otra de RX por UART */
static ring_buffer_t tx_buf[NUM_UARTS];
static ring_buffer_t rx_buf[NUM_UARTS];

/* P10 (diagnostico): bytes descartados por error de trama (FE) o paridad.
 * Si el baudrate del que manda no coincide, aqui se acumulan.            */
static volatile uint16_t rx_err[NUM_UARTS];

/* ----------------------------- Inicializacion ----------------------------- */
void UART_Ini(uint8_t com, uint32_t baudrate, uint8_t size, uint8_t parity, uint8_t stop) {
  uart_reg_t *u;
  uint16_t ubrr;
  uint8_t ucsrNc = 0; /* Arranca en 0 (no basura) y le voy encendiendo bits con |= */

  /* Valido que el UART este dentro del rango de 0 a 3,
   * y que no se genere una division entre cero. */
  if (NUM_UARTS <= com || baudrate == 0)
    return;
  u = uart_regs[com];

  /* Apagamos el UART mientras lo configuramos */
  u->ucsrnb = 0;
  /* Limpiamos las colas colocando sus indices en cero (in == out -> vacia) */
  tx_buf[com].in_idx = tx_buf[com].out_idx = 0;
  rx_buf[com].in_idx = rx_buf[com].out_idx = 0;

  /* Baudrate con doble velocidad (U2X = 1):
   *   UBRRn = (F_CPU / (8 * baud)) - 1
   * Redondeo al entero mas cercano para soportar valores no estandar:
   * se suma la mitad del divisor (4 * baud) antes de dividir.
   * Se utiliza unsigned long (UL) para forzar las operaciones a 32 bits.
   * Ej.: 12345 baud -> UBRR = 161, real = 12345.68 baud, error = 0.0055 %
   */
  ubrr = (uint16_t)(((F_CPU + 4UL * baudrate) / (8UL * baudrate)) - 1UL);

  u->ucsrna = (1 << U2X0);
  u->ubrrnh = (uint8_t)(ubrr >> 8); /* byte alto */
  u->ubrrnl = (uint8_t)(ubrr);      /* byte bajo */

  /* Tamano de dato 5..8 bits -> UCSZn1:0 = size - 5
   * (UCSZn2 = 0) */
  if (size < 5)
    size = 5;
  if (size > 8)
    size = 8;
  ucsrNc |= (uint8_t)((size - 5) << UCSZ00);

  /* Paridad: 0 = ninguna, 1 = impar (UPM = 11), 2 = par (UPM = 10) */
  if (parity == 1)
    ucsrNc |= (1 << UPM01) | (1 << UPM00);
  else if (parity == 2)
    ucsrNc |= (1 << UPM01);

  /* Bits de paro: con 1 bit no hace falta configurar nada, porque
   * ucsrNc se inicializo en 0 (USBS = 0). Solo se enciende para 2. */
  if (stop == 2)
    ucsrNc |= (1 << USBS0);

  u->ucsrnc = ucsrNc; /* modo asincrono (UMSEL = 00) */

  /* Habilitar receptor, transmisor e interrupcion de recepcion completa.
   * UDRIE se habilita hasta que haya algo en la cola de TX. */
  u->ucsrnb = (1 << RXCIE0) | (1 << RXEN0) | (1 << TXEN0);

  /* Habilita interrupciones globales (bit I de SREG).
   * Va al final para que, si llega un dato, la ISR encuentre todo listo. */
  sei();
}

/* --------------------------------- Envio ---------------------------------- */
void UART_putchar(uint8_t com, char data) {
  ring_buffer_t *q;
  unsigned char next;

  if (NUM_UARTS <= com)
    return;
  q = &tx_buf[com];
  next = NEXT(q->in_idx);

  while (next == q->out_idx)
    ; /* La cola se me lleno: tengo que esperar a que la ISR libere un lugar */

  q->buffer[q->in_idx] = data; /* Primero guardo el dato...           */
  q->in_idx = next;            /* ...y despues avanzo. Solo esto modifica in_idx */

  /* Activar la interrupcion de registro vacio para que la ISR envie */
  uart_regs[com]->ucsrnb |= (1 << UDRIE0);
}

void UART_puts(uint8_t com, char *str) {
  /* Se movera hasta encontrar el cero ('\0') de fin de cadena */
  while (*str)
    UART_putchar(com, *str++);
}

/* ------------------------------- Recepcion -------------------------------- */
uint8_t UART_available(uint8_t com) {
  if (NUM_UARTS <= com)
    return 0;
  /* Si los indices son distintos hay dato(s) en la cola; si son iguales esta vacia */
  return (rx_buf[com].in_idx != rx_buf[com].out_idx) ? 1 : 0;
}

char UART_getchar(uint8_t com) {
  ring_buffer_t *q;
  char c;

  if (NUM_UARTS <= com)
    return 0;
  q = &rx_buf[com];

  while (!UART_available(com))
    ; /* Tengo la cola vacia: espero a que la ISR me meta un dato */

  c = q->buffer[q->out_idx];
  q->out_idx = NEXT(q->out_idx); /* Solo esta funcion modifica el indice de salida out_idx */
  return c;
}

/* Lee una cadena hasta ENTER. Hace eco y soporta borrar; lo que sobra es imaginacion */
void UART_gets(uint8_t com, char *str) {
  char c;
  uint8_t idx = 0;

  while (1) {
    c = UART_getchar(com);

    if (c == '\r' || c == '\n') /* CARRIAGE RETURN o LINE FEED */
    {
      break;
    } else if (c == '\b' || c == 0x7F) /* BACKSPACE o DEL (127) */
    {
      if (idx > 0) {
        idx--;
        UART_puts(com, "\b \b"); /* Retrocede, borra con espacio y vuelve a retroceder */
      }
    } else if (c >= ' ') /* Todo caracter desde el espacio en adelante es imprimible */
    {
      str[idx++] = c;
      UART_putchar(com, c);
    }
  }
  str[idx] = '\0'; /* Fin de cadena */
}

/* P10: errores de trama/paridad acumulados en el UART 'com' */
uint16_t UART_rxErrors(uint8_t com) {
  uint16_t n;
  uint8_t sreg = SREG;

  if (NUM_UARTS <= com)
    return 0;
  cli(); /* son 16 bits: la ISR podria cambiarlo a la mitad de la lectura */
  n = rx_err[com];
  SREG = sreg;
  return n;
}

/* ---------------------------- Escape sequences ---------------------------- */
void UART_clrscr(uint8_t com) {
  UART_puts(com, "\x1B[2J"); /* Borrar pantalla  */
  UART_puts(com, "\x1B[H");  /* Cursor a (1,1)   */
}

void UART_setColor(uint8_t com, uint8_t color) {
  UART_puts(com, "\x1B[3"); /* ESC[3<color>m */
  UART_putchar(com, (char)('0' + (color & 0x07)));
  UART_putchar(com, 'm');
}

void UART_gotoxy(uint8_t com, uint8_t x, uint8_t y) {
  char num[6];

  UART_puts(com, "\x1B["); /* ESC[<fila>;<columna>H */
  itoa(y, num, 10);
  UART_puts(com, num);
  UART_putchar(com, ';');
  itoa(x, num, 10);
  UART_puts(com, num);
  UART_putchar(com, 'H');
}

/* ---------------------------------- Utils ---------------------------------- */
void itoa(uint16_t number, char *str, uint8_t base) {
  char tmp[17]; /* 16 bits en base 2 + '\0' */
  uint8_t i = 0, j = 0;
  uint8_t digit;

  if (base < 2 || base > 16)
    base = 10;

  do {
    digit = (uint8_t)(number % base);
    tmp[i++] = (char)((digit < 10) ? ('0' + digit) : ('A' + digit - 10));
    number /= base;
  } while (number);

  while (i) /* Invertir el orden de los digitos */
    str[j++] = tmp[--i];
  str[j] = '\0';
}

uint16_t atoi(char *str) {
  uint16_t value = 0;

  while (*str == ' ')
    str++;

  while (*str >= '0' && *str <= '9') {
    value = (uint16_t)(value * 10 + (uint16_t)(*str - '0'));
    str++;
  }
  return value;
}

/* ------------------------ Rutinas de servicio (ISR) ------------------------ */

/* Recepcion completa y correcta: mete en la cola RX el valor recibido */
static inline void rx_isr(uint8_t com) {
  uart_reg_t *u = uart_regs[com];
  ring_buffer_t *q = &rx_buf[com];

  uint8_t status = u->ucsrna; /* El estado se lee ANTES que UDR        */
  char c = (char)u->udrn;     /* Leer UDR limpia RXC (siempre se lee)  */
  unsigned char next = NEXT(q->in_idx);

  /* Descartar el dato si hubo un error de trama/paridad o si la cola esta llena */
  if (status & ((1 << FE0) | (1 << UPE0)))
    rx_err[com]++; /* P10: cuento el byte malo para verlo en pantalla */

  if (!(status & ((1 << FE0) | (1 << UPE0))) && next != q->out_idx) {
    q->buffer[q->in_idx] = c; /* Se guarda donde apunta la ENTRADA */
    q->in_idx = next;
  }
}

/* Registro de datos vacio: saca un dato de la cola TX hacia UDR */
static inline void udre_isr(uint8_t com) {
  uart_reg_t *u = uart_regs[com];
  ring_buffer_t *q = &tx_buf[com];

  if (q->in_idx != q->out_idx) {
    u->udrn = (uint8_t)q->buffer[q->out_idx];
    q->out_idx = NEXT(q->out_idx);
  } else {
    u->ucsrnb &= (uint8_t)~(1 << UDRIE0); /* Tienes la cola vacia: apagamos la interrupcion */
  }
}

ISR(USART0_RX_vect) { rx_isr(0); }
ISR(USART0_UDRE_vect) { udre_isr(0); }
ISR(USART1_RX_vect) { rx_isr(1); }
ISR(USART1_UDRE_vect) { udre_isr(1); }
ISR(USART2_RX_vect) { rx_isr(2); }
ISR(USART2_UDRE_vect) { udre_isr(2); }
ISR(USART3_RX_vect) { rx_isr(3); }
ISR(USART3_UDRE_vect) { udre_isr(3); }
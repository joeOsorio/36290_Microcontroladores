/* Practica 7 - Periferico de comunicacion serie ATmega2560
 * Manejo por interrupciones con colas circulares de TX y RX.
 * Prototipos e inicializacion.
 */
#ifndef UART_h
#define UART_h

#include <stdint.h>

/* Colores en ANSI, se envian como ESC[3<color>m */
#define BLACK 0
#define RED 1
#define GREEN 2
#define YELLOW 3
#define BLUE 4
#define MAGENTA 5
#define CYAN 6
#define WHITE 7

/* COLA CIRCULAR
 * BUFFER_SIZE debe ser potencia de 2 para poder avanzar los indices con una
 * mascara: (idx + 1) & (BUFFER_SIZE - 1).
 * Es mas rapido que utilizar modulo (%), porque el AVR no tiene division.
 * Guarda como maximo (BUFFER_SIZE - 1) datos: un lugar queda libre para
 * distinguir entre:
 *   llena -> (in + 1 == out)
 *   vacia -> (in == out)
 */
/* P9: se subio de 64 a 128 para que una trama del chat (hasta 255+7 bytes)
 * no desborde la cola de UART2 mientras se escribe en la terminal. */
#define BUFFER_SIZE 128

typedef struct {
  volatile char buffer[BUFFER_SIZE]; /* Espacio del buffer         */
  volatile unsigned char in_idx;     /* Indice de entrada (head)   */
  volatile unsigned char out_idx;    /* Indice de salida  (tail)   */
} ring_buffer_t;

/* INITIALIZATION
 * com:         0..3
 * baudrate:    cualquier valor. Utilizo uint32_t para que quepa 115200
 * size:        5..8 bits de datos
 * parity:      0 = sin paridad, 1 = impar, 2 = par
 * stop:        1 o 2 bits de paro
 * Habilita las interrupciones globales (sei).
 */
void UART_Ini(uint8_t com, uint32_t baudrate, uint8_t size, uint8_t parity, uint8_t stop);

/* Send */
void UART_puts(uint8_t com, char *str);
void UART_putchar(uint8_t com, char data);

/* Received */
uint8_t UART_available(uint8_t com);
char UART_getchar(uint8_t com);
void UART_gets(uint8_t com, char *str);
uint16_t UART_rxErrors(uint8_t com); /* P10: bytes con error de trama/paridad */

/* Escape sequences */
void UART_clrscr(uint8_t com);
void UART_setColor(uint8_t com, uint8_t color);
void UART_gotoxy(uint8_t com, uint8_t x, uint8_t y);

/* Utils */
void itoa(uint16_t number, char *str, uint8_t base);
uint16_t atoi(char *str);

#endif

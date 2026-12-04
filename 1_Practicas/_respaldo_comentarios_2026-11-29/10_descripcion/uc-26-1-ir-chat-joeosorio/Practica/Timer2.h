#ifndef _TIMER2_H
#define _TIMER2_H

#include <inttypes.h>

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

/* Practica 10 - El Timer2 ya NO se usa como reloj de 32.768 kHz (P9):
 * ahora genera por PWM la portadora de ~38 kHz del LED IR en OC2B (PH6,
 * pin digital 9 de la Mega) y, con su interrupcion de desborde, modula
 * los bytes en formato serie 8N1 (UART "por software" sobre la luz IR).
 *
 * Fast PWM modo 7 (TOP = OCR2A, tope variable), prescalador 8:
 *   f_portadora = F_CPU / (N * (1 + TOP))
 *               = 16 MHz / (8 * 52) = 38,462 Hz
 *   baudrate    = f_portadora / IR_CYCLES_PER_BIT
 *               = 38,462 / 9 = 4,273 baud  (~ los 4250 del profe)       */
#define T2_PRESC 8UL /* prescalador del Timer2 (CS22:0 = 010)  */
#define T2_TOP 51    /* OCR2A: TOP del PWM -> 38.46 kHz        */
#define T2_DUTY 17   /* OCR2B: duty = (17+1)/(51+1) = 35 %     */
/* El VS1838B (hoja de datos, Fig. 1) se caracteriza con rafagas de 600 us y
 * su pulso de salida puede variar de 400 a 800 us. Con 9 ciclos el bit dura
 * 235 us, asi que si llegan muchos errores (Err en pantalla) subirlo a 16
 * (2,404 baud) o 32 (1,202 baud): el receptor UART2 se ajusta solo (IR_BAUD). */
#define IR_CYCLES_PER_BIT 32 /* periodos de portadora por cada bit     */

/* Baudrate resultante (para inicializar el receptor UART2 igual) */
#define IR_BAUD (F_CPU / (T2_PRESC * (T2_TOP + 1UL) * IR_CYCLES_PER_BIT))

/* Cola de transmision IR (potencia de 2, igual que en UART.h) */
#define IR_TX_SIZE 128

/* Inicializa el Timer2 en Fast PWM (modo 7, TOP = OCR2A) con la portadora
 * apagada (OC2B desconectado, pin en 0).                                */
void Timer2_Ini(void);

/* Mete un byte a la cola; la ISR lo manda modulado: inicio, 8 datos
 * (LSB primero) y paro. Si la cola esta llena espera a que haya lugar.  */
void Timer2_putchar(uint8_t data);

/* Regresa 1 mientras queden bits por modular (cola o byte en curso) */
uint8_t Timer2_TxBusy(void);

/* --- P9 (ya no se usa): Timer2 con cristal de 32.768 kHz ---
void Timer2_Ini( uint8_t baseT );
uint8_t Timer2_Flag ( void );                                            */

#endif /* _TIMER2_H */

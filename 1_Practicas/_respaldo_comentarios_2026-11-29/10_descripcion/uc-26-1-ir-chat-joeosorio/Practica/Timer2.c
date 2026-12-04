/* Practica 10 - Timer2 como portadora IR (PWM) + modulador serie 8N1
 *
 * Conexion (hoja de la practica): OC2B -> R3 -> LED IR -> GND
 *   OC2B = PH6 = pin digital 9 de la Mega 2560.
 *
 * El receptor HX1838/VS1838 solo "ve" luz que parpadea a ~38 kHz y su
 * salida DATA es activa en BAJO:
 *   portadora presente  -> DATA = 0
 *   sin portadora       -> DATA = 1  (reposo)
 * Que es justo como se ve la linea de un UART. Entonces, para mandar:
 *   bit 0 (y el bit de inicio) -> prendo la portadora (conecto OC2B)
 *   bit 1 (y el bit de paro)   -> apago la portadora (OC2B desconectado)
 * y del otro lado DATA va directo a RXD2, que recibe como UART normal.
 *
 * Fast PWM, modo 7 (WGM22:0 = 111, TOP = OCR2A), prescalador 8:
 *   Se usa el 7 para poder tener tope variable: con el modo 3 (TOP = 0xFF)
 *   la frecuencia queda fija en 16 MHz / (N * 256) y ningun prescalador da 38 kHz.
 *   f = 16 MHz / (8 * (1 + 51)) = 38,462 Hz   (T = 26 us)
 *   OCR2B = 17 -> duty = (17 + 1) / 52 = 35 %  (no inversor: COM2B1:0 = 10)
 *   (con prescalador 1 haria falta TOP = 420, que no cabe en 8 bits)
 *
 * TOV2 se activa en TOP, una vez por periodo de portadora. La ISR cuenta
 * IR_CYCLES_PER_BIT periodos (9) para cada bit -> 4,273 baud. Asi el tiempo
 * de bit sale de la misma portadora y cada bit trae 9 pulsos completos.
 * La interrupcion solo esta habilitada mientras se transmite.
 */

#include "Timer2.h"
#include <avr/interrupt.h>
#include <avr/io.h>

#define TX_MASK (IR_TX_SIZE - 1)
#define TX_NEXT(i) ((uint8_t)(((i) + 1) & TX_MASK))

#if (IR_TX_SIZE & TX_MASK) != 0
#error "IR_TX_SIZE debe ser potencia de 2"
#endif

/* Conectar/desconectar OC2B del comparador. Desconectado, el pin toma
 * el valor de PORTH6 (que dejo en 0) -> LED apagado.                  */
#define CARRIER_ON() (TCCR2A |= (1 << COM2B1))
#define CARRIER_OFF() (TCCR2A &= (uint8_t) ~((1 << COM2B1) | (1 << COM2B0)))

static volatile uint8_t tx_q[IR_TX_SIZE]; /* cola circular de bytes por mandar */
static volatile uint8_t tx_in, tx_out;    /* in: lo mueve putchar, out: la ISR */

static volatile uint8_t busy;  /* 1 mientras se esta modulando           */
static volatile uint8_t cyc;   /* periodos de portadora que le quedan al bit */
static volatile uint8_t bitn;  /* 0 = inicio, 1..8 = datos, 9 = paro     */
static volatile uint8_t shreg; /* byte en curso (se va corriendo a la der.) */

void Timer2_Ini(void) {
  TIMSK2 = 0x00;           /* sin interrupciones mientras configuro      */
  ASSR = 0x00;             /* reloj interno clk_I/O (ya no el de 32 kHz) */
  TCCR2B = 0x00;           /* detenido mientras se carga                 */
  TCNT2 = 0x00;
  OCR2A = T2_TOP;          /* TOP -> frecuencia de la portadora          */
  OCR2B = T2_DUTY;         /* ciclo de trabajo del LED IR                */

  PORTH &= (uint8_t)~(1 << PH6); /* OC2B en 0 cuando esta desconectado  */
  DDRH |= (1 << PH6);            /* OC2B como salida                    */

  TCCR2A = (1 << WGM21) | (1 << WGM20); /* modo 7: Fast PWM, TOP = OCR2A */
  TCCR2B = (1 << WGM22) | (1 << CS21);   /* prescalador 8: 2 MHz          */
  CARRIER_OFF();                      /* arranca apagado (reposo = 1)    */

  tx_in = tx_out = 0;
  busy = 0;
  TIFR2 = (1 << OCF2B) | (1 << OCF2A) | (1 << TOV2); /* limpia banderas */
  sei();
}

void Timer2_putchar(uint8_t data) {
  uint8_t next = TX_NEXT(tx_in);

  while (next == tx_out)
    ; /* Cola llena: espero a que la ISR saque un byte */

  tx_q[tx_in] = data; /* Primero guardo el dato...   */
  tx_in = next;       /* ...y despues avanzo         */

  if (!busy) { /* Estaba parado: arranco el modulador */
    busy = 1;
    bitn = 10;  /* "ya termino el paro" -> en el siguiente TOV2 toma el byte */
    cyc = 1;
    TIFR2 = (1 << TOV2);
    TIMSK2 = (1 << TOIE2);
  }
}

uint8_t Timer2_TxBusy(void) { return busy; }

/* Desborde (TOP) del Timer2: ocurre una vez por periodo de portadora */
ISR(TIMER2_OVF_vect) {
  uint8_t bit;

  if (--cyc)
    return; /* aun no se cumplen los 9 periodos del bit actual */
  cyc = IR_CYCLES_PER_BIT;

  if (bitn >= 10) {         /* ya salio el bit de paro: siguiente byte */
    if (tx_in == tx_out) {  /* Tengo la cola vacia: apagamos todo      */
      CARRIER_OFF();
      TIMSK2 = 0x00;
      busy = 0;
      return;
    }
    shreg = tx_q[tx_out];
    tx_out = TX_NEXT(tx_out);
    bitn = 0;
  }

  if (bitn == 0) {          /* bit de inicio: siempre 0          */
    bit = 0;
  } else if (bitn <= 8) {   /* datos: el LSB sale primero        */
    bit = shreg & 0x01;
    shreg >>= 1;
  } else {                  /* bit de paro: siempre 1            */
    bit = 1;
  }
  bitn++;

  if (bit)
    CARRIER_OFF(); /* 1 -> sin luz -> DATA del receptor en alto */
  else
    CARRIER_ON();  /* 0 -> rafaga de 38 kHz -> DATA en bajo     */
}

/* --- Codigo de la P9 (Timer2 con cristal de 32.768 kHz) ---
 * Ya no se usa: el Timer2 no puede ser reloj asincrono y PWM a la vez.
 *
static uint8_t Flag;

void Timer2_Ini( uint8_t baseT )
{
    // Configurar Timer2 para usar cristal externo según
    // secuencia dada por la hoja de especificaciones
}

uint8_t Timer2_Flag ( void )
{
    if( Flag ) { Flag=0; return 1; }
    else       { return 0; }
}

ISR(SIG_OUTPUT_COMPARE2A)
{
    Flag = 1;   // Activa Bandera para indicar los 1 segundos
}
*/

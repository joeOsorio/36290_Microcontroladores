/*
 * Main.c
 * Practica 11 - Uso del Convertidor Analogico Digital del ATmega1280/2560
 *
 *  a) ADC_Ini(): ADC habilitado (AVCC, 125 kHz) y offset medido en GND  (ADC.c)
 *  b) ADC_Read(channel): lectura del canal compensando el offset          (ADC.c)
 *  c) Process_ADC_Sampling(value): grafica en "cascada" por UART0:
 *        nnnn|<50 columnas con el '*'>|x.x
 *     columna 25 = 2.5 V, columna 30 = 3.0 V ... (0.1 V por columna)
 *     verde si V >= 2.5 V, rojo si es menor
 *  d) Velocidad de muestreo configurable con '+'/'-' y persistente (EEPROM.c)
 *  e) Puntos extra: el LED D2 (PK7/ADC15 - PB4) se usa como SENSOR: se carga
 *     en inversa como capacitor y se mide cuanto se descarga con la luz;
 *     al "presionarlo" (taparlo con el dedo) inicia/detiene las lecturas.
 *
 * Figura 2 (esquematico):
 *   ADC1 (PF1, A1) <- divisor: +5V - R(pot) - ADC1 - 1K - GND
 *   PK7 (ADC15, A15) - 1K - anodo D2 ; catodo D2 - PB4 (pin 10)
 *
 * Archivos del proyecto: Main.c, ADC.c/.h, EEPROM.c/.h,
 *                        Timer0.c/.h (P8, millis), UART.c/.h (P7)
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "ADC.h"
#include "EEPROM.h"
#include "Timer0.h"
#include "UART.h"
#include <avr/io.h>
#include <inttypes.h>
#include <util/delay.h>

#define COM_PC 0
#define UART_BAUD 1000000UL /* 1 Mbaud (UBRR = 1 exacto con U2X): una linea
                             * (~80 caracteres) tarda ~0.8 ms y alcanza el
                             * muestreo de 1 ms. A 115200 tardaria ~7 ms. */

#define ADC_CHANNEL 1 /* ADC1 = PF1 (A1) */

/* Puntos extra: 1 -> las lecturas se inician/detienen "presionando" D2
 *               0 -> como el ejemplo del profe: cualquier tecla inicia */
#ifndef USE_LED_TRIGGER
#define USE_LED_TRIGGER 1
#endif

/* ------------------------------------------------------------------------ */
/*                       Velocidad de muestreo (EEPROM)                      */
/* ------------------------------------------------------------------------ */
#define DEFAULT_SAMPLING_SPEED 3
#define NUM_SPEEDS (sizeof(sampling_speed_ms) / sizeof(sampling_speed_ms[0]))
const uint16_t sampling_speed_ms[] = {1, 5, 25, 100, 500, 1000}; /* ms */
static uint8_t speed_index = DEFAULT_SAMPLING_SPEED;

/* Estructura que se guarda en la EEPROM (idea de la clase, Salon4_EEPROM):
 *   firma "UABC" + version -> saber si la EEPROM ya tiene MI configuracion
 *                             (de fabrica viene en 0xFF)
 *   chksum                 -> complemento a 2 de la suma de todos los bytes
 *                             anteriores: si la suma total no da 0, esta corrupta */
#define EEPROM_ADDR 0 /* Direccion donde quiero que inicie en memoria */
#define CFG_VERSION 1

typedef struct
{
    char sign[4];
    uint8_t version;
    uint8_t speed_index;
    uint8_t chksum;
} eeprom_cfg_t;

static uint8_t cfg_sum(eeprom_cfg_t *cfg)
{
    uint8_t *p = (uint8_t *)cfg;
    uint8_t i, sum = 0;

    for (i = 0; i < sizeof(eeprom_cfg_t) - 1; i++) /* todo menos el chksum */
        sum = (uint8_t)(sum + p[i]);
    return sum;
}

static void Config_Save(void)
{
    eeprom_cfg_t cfg;

    cfg.sign[0] = 'U';
    cfg.sign[1] = 'A';
    cfg.sign[2] = 'B';
    cfg.sign[3] = 'C';
    cfg.version = CFG_VERSION;
    cfg.speed_index = speed_index;
    cfg.chksum = (uint8_t)(0U - cfg_sum(&cfg));
    /* update: solo se escriben los bytes que cambiaron (normalmente 2:
     * speed_index y chksum -> ~7 ms) */
    EEPROM_update_block(EEPROM_ADDR, &cfg, sizeof(cfg));
}

/* Regresa 1 si la configuracion de la EEPROM era valida, 0 si se cargaron
 * los valores por defecto (y se escribieron). */
static uint8_t Config_Load(void)
{
    eeprom_cfg_t cfg;

    EEPROM_read_block(EEPROM_ADDR, &cfg, sizeof(cfg));

    if (cfg.sign[0] == 'U' && cfg.sign[1] == 'A' && cfg.sign[2] == 'B' &&
        cfg.sign[3] == 'C' && cfg.version == CFG_VERSION &&
        (uint8_t)(cfg_sum(&cfg) + cfg.chksum) == 0 && cfg.speed_index < NUM_SPEEDS)
    {
        speed_index = cfg.speed_index;
        return 1;
    }
    speed_index = DEFAULT_SAMPLING_SPEED; /* EEPROM virgen o corrupta */
    Config_Save();
    return 0;
}

/* ------------------------------------------------------------------------ */
/*                              Utilerias UART                               */
/* ------------------------------------------------------------------------ */
static void color_off(void) { UART_puts(COM_PC, "\x1B[0m"); } /* atributos por defecto */

/* Numero alineado a la derecha en 'width' columnas (relleno con espacios) */
static void put_num_right(uint16_t num, uint8_t width)
{
    char str[6];
    uint8_t len = 0;

    itoa(num, str, 10);
    while (str[len])
        len++;
    while (len < width)
    {
        UART_putchar(COM_PC, ' ');
        width--;
    }
    UART_puts(COM_PC, str);
}

static void put_spaces(uint8_t n)
{
    while (n--)
        UART_putchar(COM_PC, ' ');
}

static void Show_Speed(void)
{
    char str[6];

    UART_setColor(COM_PC, YELLOW);
    UART_puts(COM_PC, "\n\r[ Muestreo cada ");
    itoa(sampling_speed_ms[speed_index], str, 10);
    UART_puts(COM_PC, str);
    UART_puts(COM_PC, " ms ]");
    color_off();
}

/* ------------------------------------------------------------------------ */
/*                       Despliegue de la muestra (Fig. 1)                   */
/* ------------------------------------------------------------------------ */
#define GRAPH_COLS 50    /* espacio para el marcador '*' */
#define MAX_SAMPLE 9999U /* numero de muestra de hasta 4 digitos */
#define THRESHOLD_DV 25  /* 2.5 V en decimas de volt */

static uint16_t sample_num = 0;

/* value: lectura del ADC (0..1023) ya compensada */
void Process_ADC_Sampling(uint16_t value)
{
    uint16_t mv;
    uint8_t dv, col, color;

    /* Cuentas -> milivolts:  V = value * Vref / 1023  (redondeado).
     * Se usa uint32_t porque 1023 * 5000 no cabe en 16 bits. */
    mv = (uint16_t)(((uint32_t)value * ADC_VREF_MV + ADC_MAX / 2) / ADC_MAX);

    /* Decimas de volt (redondeado): 0..50. La columna, el color y el valor
     * impreso salen del MISMO numero, asi nunca se contradicen. */
    dv = (uint8_t)((mv + 50U) / 100U);
    col = dv;
    if (col < 1)
        col = 1; /* 0.0 V se marca en la primera columna */
    if (col > GRAPH_COLS)
        col = GRAPH_COLS;
    color = (dv >= THRESHOLD_DV) ? GREEN : RED;

    if (++sample_num > MAX_SAMPLE)
        sample_num = 1;

    UART_puts(COM_PC, "\n\r"); /* cada impresion inicia con nueva linea: cascada */
    put_num_right(sample_num, 4);
    UART_putchar(COM_PC, '|');

    put_spaces((uint8_t)(col - 1));
    UART_setColor(COM_PC, color);
    UART_putchar(COM_PC, '*');
    color_off();
    put_spaces((uint8_t)(GRAPH_COLS - col));

    UART_putchar(COM_PC, '|');
    UART_setColor(COM_PC, color);
    UART_putchar(COM_PC, (char)('0' + dv / 10)); /* x.x */
    UART_putchar(COM_PC, '.');
    UART_putchar(COM_PC, (char)('0' + dv % 10));
    color_off();
}

/* ------------------------------------------------------------------------ */
/*              Puntos extra: LED D2 como sensor (carga / descarga)          */
/* ------------------------------------------------------------------------ */
/* El LED polarizado en inversa se comporta como un capacitor (capacitancia de
 * la union, unos pF) en paralelo con un fotodiodo:
 *
 *   1) CARGA:    catodo PB4 = 1 (5 V) fijo y anodo PK7 = salida en 0
 *                -> la union queda cargada con 5 V en inversa.
 *   2) SUELTA:   PK7 pasa a entrada SIN pull-up (alta impedancia).
 *   3) DESCARGA: la fotocorriente (de catodo a anodo) va descargando la union,
 *                o sea, el voltaje del anodo SUBE de 0 V hacia 5 V.
 *                Con luz sube rapido; con sombra (LED "presionado") casi no.
 *   4) LEE:      despues de un tiempo fijo T se lee el anodo con ADC15.
 *
 *   luz    -> lectura ALTA          sombra/dedo -> lectura BAJA
 *
 * Ojo: se mide en el anodo, por eso con sombra el voltaje queda BAJO (si se
 * midiera en el catodo seria al reves: quedaria alto).
 *
 * T se calibra al arrancar: se duplica (1, 2, 4 ... 64 ms) hasta que la luz
 * del cuarto de una lectura de al menos LED_TARGET cuentas.
 *
 * Detalle del ADC: el capacitor de muestreo (S/H, ~14 pF) es del mismo orden
 * que la union del LED y le "presta" carga. Antes de leer el LED siempre se
 * convierte el canal de GND, asi el S/H empieza en 0 V en TODAS las lecturas
 * y el error es el mismo siempre (lo absorbe la calibracion). Mientras el
 * LED se descarga el ADC puede leer ADC1 sin problema: el multiplexor tiene
 * desconectado a PK7. */
#ifndef LED_CHANNEL
#define LED_CHANNEL 15    /* PK7 = ADC15 (A15). simavr no modela ADC8..15: para
                           * simular se compila con -DLED_CHANNEL=7 */
#endif
#define LED_T_MAX_MS 64   /* tiempo maximo de descarga */
#define LED_TARGET 400    /* lectura deseada con luz ambiente (~2 V) */
#define LED_DEBOUNCE 3    /* lecturas iguales seguidas (anti-rebote) */
#define LED_MIN_AMBIENT 20 /* ~100 mV: con menos no se distingue el toque */

static uint16_t led_ambient; /* lectura con luz ambiente (cuentas) */
static uint8_t led_covered;  /* estado actual: 1 = tapado */
static uint8_t led_t_ms = 1; /* tiempo de descarga calibrado */

/* 1) y 2): carga la union en inversa y la deja flotando */
static void led_charge(void)
{
    DDRK |= (1 << PK7);            /* anodo: salida...           */
    PORTK &= (uint8_t)~(1 << PK7); /* ...en 0 V -> 5 V en inversa */
    _delay_us(10);                 /* tau = 1K * pF = ns: de sobra */
    DDRK &= (uint8_t)~(1 << PK7);  /* entrada; PORTK7 = 0 -> sin pull-up */
}

/* 4): S/H a 0 V (canal GND) y luego lectura del anodo */
static uint16_t led_read(void)
{
    (void)ADC_Read(ADC_CH_GND);
    return ADC_Read(LED_CHANNEL);
}

/* Bloqueante (solo al arrancar): una medicion completa con tiempo t */
static uint16_t led_measure(uint8_t t)
{
    led_charge();
    while (t--)
        _delay_ms(1);
    return led_read();
}

static void LED_Sensor_Ini(void)
{
    uint16_t sum;
    uint8_t i;

    DDRB |= (1 << PB4);  /* catodo: salida en 1 (5 V) fijo,  Lo tenia al revez de entrada*/
    PORTB |= (1 << PB4); 

    /* Calibracion: T = 1, 2, 4 ... 64 ms hasta llegar a LED_TARGET */
    for (led_t_ms = 1;; led_t_ms = (uint8_t)(led_t_ms << 1))
    {
        sum = 0;
        for (i = 0; i < 4; i++)
            sum = (uint16_t)(sum + led_measure(led_t_ms));
        led_ambient = (uint16_t)(sum / 4);
        if (led_ambient >= LED_TARGET || led_t_ms >= LED_T_MAX_MS)
            break;
    }
    led_covered = 0;
    led_charge(); /* deja lista la primera medicion de LED_Pressed() */
}

#if USE_LED_TRIGGER
/* No bloqueante: cada llamada revisa si ya pasaron led_t_ms desde la carga;
 * si si, lee, evalua y vuelve a cargar. Regresa 1 SOLO en el flanco
 * "se tapo" (una vez por toque). */
static uint8_t LED_Pressed(void)
{
    static uint64_t t_charge;
    static uint8_t cnt;
    uint16_t v;
    uint8_t now_covered;

    if ((millis() - t_charge) < led_t_ms)
        return 0; /* el LED todavia se esta descargando */

    v = led_read();
    led_charge(); /* 1) y 2) de la siguiente medicion */
    t_charge = millis();

    if (led_covered)
        now_covered = (uint8_t)(v < (led_ambient >> 1) + (led_ambient >> 2)); /* suelta arriba de 3/4 */
    else
        now_covered = (uint8_t)(v < (led_ambient >> 1)); /* tapado abajo de 1/2 */

    if (now_covered == led_covered)
    {
        cnt = 0;
        /* Sin tapar: el ambiente se adapta lento (filtro 15/16) por si
         * cambia la luz del cuarto */
        if (!led_covered)
            led_ambient = (uint16_t)((led_ambient * 15U + v) / 16U);
        return 0;
    }
    if (++cnt < LED_DEBOUNCE)
        return 0; /* todavia puede ser ruido */

    cnt = 0;
    led_covered = now_covered;
    return led_covered; /* 1 al tapar, 0 al destapar */
}
#endif

/* ------------------------------------------------------------------------ */
/*                             Muestreo y menu                               */
/* ------------------------------------------------------------------------ */
static uint8_t sampling = 0; /* 1 = tomando lecturas */

static void Sampling_Toggle(void)
{
    sampling = (uint8_t)!sampling;
    UART_setColor(COM_PC, YELLOW);
    UART_puts(COM_PC, sampling ? "\n\r[ Muestreo INICIADO ]" : "\n\r[ Muestreo DETENIDO ]");
    color_off();
}

void Process_Sampling(void)
{
    static uint64_t t_last;
    uint16_t value;

    if (!sampling)
        return;
    /* No bloqueante: millis() del Timer0 (P8) en vez de _delay_ms(), asi el
     * menu y el LED se siguen atendiendo entre muestras */
    if ((millis() - t_last) < sampling_speed_ms[speed_index])
        return;
    t_last = millis();

    value = ADC_Read(ADC_CHANNEL);
    Process_ADC_Sampling(value);

    /* Fix-me, update data display as requested and use sampling_speed_ms[speed_index]
    // ADC Test example
    value = ADC_read(1);
    for(uint8_t i=0; i < (value >> 4); i++)
    {
        UART_putchar(0,'.');
    }
    itoa(value,str,10);
    UART_puts(0,str);
    UART_puts(0,"\n\r");
    */
}

void Process_Menu(void)
{
    char c;

    /* Fix-me, check for keypress of '+'/'-' to update speed_index accordingly
     * speed_index should persist between each reset (EEPROM) */
    if (!UART_available(COM_PC))
        return; /* no bloqueante */
    c = UART_getchar(COM_PC);

    switch (c)
    {
    case '+': /* mas rapido -> periodo mas corto */
        if (speed_index > 0)
        {
            speed_index--;
            Config_Save();
        }
        Show_Speed();
        break;
    case '-': /* mas lento -> periodo mas largo */
        if (speed_index < NUM_SPEEDS - 1)
        {
            speed_index++;
            Config_Save();
        }
        Show_Speed();
        break;
    case ' ': /* respaldo del LED: ESPACIO tambien inicia/detiene */
        Sampling_Toggle();
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------------ */
int main(void)
{
    char str[8];
    uint8_t cfg_ok;

    UART_Ini(COM_PC, UART_BAUD, 8, 0, 1); /* 8N1, habilita interrupciones */
    Timer0_Ini();                         /* millis() con base de 1 ms     */
    ADC_Ini();                            /* ADC + offset                  */
    cfg_ok = Config_Load();               /* velocidad guardada en EEPROM  */
    LED_Sensor_Ini();                     /* D2 como sensor (puntos extra) */

    UART_clrscr(COM_PC);
    UART_puts(COM_PC, "Practica 11 - ADC1 + EEPROM   (offset ADC = ");
    itoa(ADC_Offset(), str, 10);
    UART_puts(COM_PC, str);
    UART_puts(COM_PC, cfg_ok ? ", config. leida de EEPROM)" : ", EEPROM sin config.: valores por defecto)");
    UART_puts(COM_PC, "\n\rAfter sampling has started, use '+'/'-' to increase/decrease the sampling speed");
#if USE_LED_TRIGGER
    UART_puts(COM_PC, "\n\r\"Presiona\" (tapa) el LED D2 o pulsa ESPACIO para iniciar/detener. Luz ambiente D2 = ");
    itoa(led_ambient, str, 10);
    UART_puts(COM_PC, str);
    UART_puts(COM_PC, " (T = ");
    itoa(led_t_ms, str, 10);
    UART_puts(COM_PC, str);
    UART_puts(COM_PC, " ms)");
    if (led_ambient < LED_MIN_AMBIENT)
        UART_puts(COM_PC, "  (poca luz: usa ESPACIO)");
#else
    UART_puts(COM_PC, "\n\rPress any key to start ADC sampling.");
    UART_getchar(COM_PC);
    sampling = 1;
#endif
    Show_Speed();

    /* Codigo de ejemplo del profe:
    UART_Ini(0,1000000,8,0,1);
    ADC_Init();
    UART_clrscr(0);
    UART_puts(0,"Press any key to start ADC sampling.\r\n");
    UART_puts(0,"After sampling has started, use '+'/'-' to increase/decrease the sampling speed");
    UART_getchar(0);
    */

    while (1)
    { /* == main loop == */
#if USE_LED_TRIGGER
        if (led_ambient >= LED_MIN_AMBIENT && LED_Pressed())
            Sampling_Toggle();
#endif
        Process_Sampling();
        Process_Menu();
    } /* fin del loop principal */

    return 1; /* <-- no se llega aqui */
}

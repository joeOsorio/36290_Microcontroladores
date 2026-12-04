# Práctica 9 – Notas de estudio (Timer2 asíncrono + chat por UART2)

> Código final: `Solucion/` → `Main.c`, `Timer2.c/.h`, `Timer0.c/.h` (P8), `UART.c/.h` (P7).
> Compilar: desde `Solucion/`, `compilar.sh --bin` (ya está `bin/compilar.conf` con `NOMBRE='Main'`).
> Los archivos originales del repo (`Timer_Chat.c`, `Timer2.c`, `Timer2.h` de la raíz) se dejaron intactos como referencia.

---

## 0. Antes de ir al laboratorio (checklist)

- [ ] **¿Tu tarjeta tiene cristal de 32.768 kHz?** La T-Juino sí (X2 entre PG3/TOSC2 y PG4/TOSC1, con C12/C13 de 12 pF). **La Elegoo/Arduino Mega NO**, y PG3/PG4 ni siquiera salen a los headers.
  - Con T-Juino: deja `TIMER2_CLK_INTERNO 0` en `Timer2.h`.
  - Con la Elegoo: cambia a `1` (Timer2 con el reloj de 16 MHz). Funciona todo, **pero la pregunta d) ya no aplica**: los dos timers salen del mismo oscilador y la diferencia es 0. Dilo así si te preguntan.
- [ ] Ponte de acuerdo con tu compañero (la tarjeta "invitado") en: **baud de UART2 (115200 8N1)**, **byte 0xD1 del preámbulo**, **qué es Length** y **cómo se calculan los checksums** (ver sección 4). Si no coinciden, los paquetes se descartan y no ves nada.
- [ ] Cables: **TX2 (D16) → RX2 (D17) del otro**, **RX2 → TX2 del otro**, y **GND con GND** (sin tierra común no funciona).
- [ ] PuTTY: Serial, COM de la tarjeta, 8N1, sin control de flujo. Al arrancar teclea **`U` o ENTER** (autobaud de la P8).

---

## 1. Lo que pide la práctica (resumen)

| Inciso | Qué se hizo | Dónde |
|---|---|---|
| a) `Timer2_Ini(baseT)` 1..8 s con cristal de 32.768 kHz | Modo asíncrono (AS2) + CTC, prescalador 1024, `OCR2A = 32·baseT − 1` | `Timer2.c` |
| b) Reloj 24 h `hh:mm:ss` por UART0 | Renglón 2 de la terminal | `Main.c` |
| c) `Clock_Ini`, `Clock_Update`, `Clock_Display` | Reloj en horas/minutos/segundos con acarreo | `Main.c` |
| d) Comparar contra `millis()` | Renglón 3: `millis`, tiempo del Timer2 y `dif` | `Main.c` |
| Parte 2: chat | `SendPacket`, `ReceivePacket` (máquina de estados), `ProcessChat` no bloqueante | `Main.c` |

---

## 2. Teoría que te pueden preguntar: Timer/Counter2

### 2.1 ¿Qué tiene de especial el Timer2?
- Es de **8 bits** como el Timer0, pero es el **único que puede funcionar asíncrono**: su reloj puede venir de un **cristal de reloj (32.768 kHz) en TOSC1/TOSC2** en vez del reloj del CPU. Por eso se usa como **RTC (Real Time Counter)** y sigue contando en modo *Power-save*.
- Sección del datasheet: **20 "8-bit Timer/Counter2 with PWM and Asynchronous Operation"**; la operación asíncrona está en **20.8 (pág. 179)**.

### 2.2 ¿Por qué 32.768 kHz?
- 32,768 = **2¹⁵**. Dividiéndolo entre potencias de 2 se llega exacto a 1 Hz. Con el prescalador de 1024: 32,768 / 1024 = **32 Hz** → 32 cuentas = 1 segundo exacto.

### 2.3 El cálculo (apréndetelo)
```
f_T2   = 32,768 Hz / 1024 = 32 Hz      (1 cuenta = 31.25 ms)
periodo CTC = (OCR2A + 1) / 32 Hz
OCR2A  = 32 · baseT − 1
baseT = 1 → 31     baseT = 4 → 127     baseT = 7 → 223     baseT = 8 → 255
```
**¿Por qué solo de 1 a 8 s?** Porque con 9 s sería `OCR2A = 287` y el registro es de 8 bits (máx. 255). 8 s es justo el máximo: 256 cuentas.

### 2.4 Registros
| Registro | Para qué | Valor usado |
|---|---|---|
| `ASSR` | **AS2**=1: reloj desde TOSC1/2. **EXCLK**=0: cristal (1 = señal externa). Banderas *busy*: `TCN2UB`, `OCR2AUB`, `OCR2BUB`, `TCR2AUB`, `TCR2BUB` | `1<<AS2` |
| `TCCR2A` | `WGM21:0` (modo) y `COM2x` (salidas OC2A/OC2B) | `1<<WGM21` → CTC |
| `TCCR2B` | `WGM22` y `CS22:0` (prescalador) | `111` → clkT2S/1024 |
| `TCNT2` | cuenta actual | 0 |
| `OCR2A` | TOP en CTC | `32·baseT−1` |
| `TIMSK2` | `OCIE2A`, `OCIE2B`, `TOIE2` | `1<<OCIE2A` |
| `TIFR2` | banderas `OCF2A`, `OCF2B`, `TOV2` (se limpian escribiendo **1**) | se limpian |
| `GTCCR` | `PSRASY`: reinicia el prescalador asíncrono | `1<<PSRASY` |

> Ojo: el Timer2 tiene sus propios valores de prescalador: 1, 8, **32**, 64, **128**, 256, 1024 (el Timer0 no tiene 32 ni 128).

### 2.5 La secuencia obligatoria (pregunta casi segura)
Del datasheet, al cambiar entre reloj síncrono y asíncrono los registros se pueden corromper, así que:
1. Deshabilitar interrupciones del Timer2 (`TIMSK2 = 0`).
2. Poner `AS2`.
3. Escribir `TCNT2`, `OCR2A`, `TCCR2A`, `TCCR2B`.
4. **Esperar** a que `TCN2UB`, `OCR2AUB`, `TCR2AUB`, `TCR2BUB` de `ASSR` bajen a 0.
5. Limpiar banderas en `TIFR2`.
6. Habilitar la interrupción (`OCIE2A`) y `sei()`.

**¿Por qué hay que esperar (paso 4)?** Porque el timer vive en otro dominio de reloj (32 kHz). Lo que escribes se guarda en un registro temporal y se copia al registro real **después de 2 flancos de subida de TOSC1** (~61 µs). Si escribes otra vez antes, se pierde.

### 2.6 Otras cosas del modo asíncrono que pueden salir
- El reloj del CPU debe ser **más de 4 veces** la frecuencia del oscilador (16 MHz ≫ 4·32 kHz ✔).
- El oscilador de 32 kHz **puede tardar hasta 1 s en estabilizarse** al encender: el datasheet recomienda esperar ≥ 1 s antes de usar el Timer2.
- `PSRASY` reinicia el prescalador para que el **primer** periodo sea completo (si no, el primer IRQ puede llegar antes).
- Con AS2=1, PG3/PG4 dejan de ser pines de E/S.

### 2.7 La ISR
- Nombre actual: **`TIMER2_COMPA_vect`**. El esqueleto usa `SIG_OUTPUT_COMPARE2A`, que es el **nombre viejo** (obsoleto en avr-libc).
- Solo hace `Flag = 1`. El trabajo pesado (imprimir) se hace en el `main`, no en la ISR.
- `Flag` debe ser **`volatile`** (en el esqueleto no lo era): la cambia la ISR y la lee el main; sin `volatile` el compilador puede dejarla en un registro y nunca ver el cambio.

---

## 3. El reloj (incisos b y c)

```c
Clock_Ini(23, 59, 50);           // hh, mm, ss
Clock_Update(TIME_INTERVAL);     // suma 7 s con acarreo: s→min→h, y 24h → 00
Clock_Display();                 // "hh:mm:ss" con ceros a la izquierda
```
- `Clock_Update` hace `s = seg + n; seg = s % 60; min += s / 60; ...; hr %= 24`.
- Arrancar en **23:59:50** es a propósito: a los 14 s ya se ve el cambio de día **23:59:57 → 00:00:04**.
- Con `TIME_INTERVAL = 7` el reloj **salta de 7 en 7 segundos**, y las horas del chat también. Si el profe quiere ver segundo a segundo: `#define TIME_INTERVAL 1`.

---

## 4. Pregunta d) — ¿Por qué difieren los milisegundos? (respuesta para el reporte/oral)

El Timer0 cuenta milisegundos con el **oscilador de 16 MHz** y el Timer2 cuenta segundos con el **cristal de 32.768 kHz**. Son **dos osciladores físicos distintos e independientes**; ninguno es exacto:

- Cada cristal tiene una **tolerancia de fábrica** (típ. ±20 a ±50 ppm; un resonador cerámico ±0.5 % = 5000 ppm).
- La frecuencia cambia con la **temperatura** (el de 32 kHz tipo diapasón tiene curva parabólica, ≈ −0.034 ppm/°C²), con los **capacitores de carga** de la placa y con el **envejecimiento**.
- Por lo tanto "1 segundo" del Timer0 (16,000,000 ciclos) y "1 segundo" del Timer2 (32,768 ciclos) no duran exactamente lo mismo, y la diferencia **crece linealmente con el tiempo** (se acumula, no se corrige sola).

Cuentas rápidas:
```
error (ms) = Δppm × 10⁻⁶ × tiempo (ms)
50 ppm en 10 min  → 50e-6 × 600,000 ms = 30 ms
100 ppm en 294 s → ≈ 29 ms   (lo comprobé en simavr: dif = +29 ms)
0.5 % en 1 hora   → 18 s
```
Para saber **cuál está mal** necesitas una tercera referencia (GPS, NTP, reloj de la PC). El de 32.768 kHz suele ser el más estable para medir tiempo (para eso está hecho), por eso se usa como RTC.

Si el profe te dice "¿y si los dos usaran el mismo cristal?" → **la diferencia desaparece** (lo puedes demostrar con `TIMER2_CLK_INTERNO 1`).

Detalles menores (no son la causa raíz): latencia del main al leer la bandera, que el Timer0 y el Timer2 no arrancan exactamente en el mismo instante, y el arranque lento del cristal de 32 kHz.

---

## 5. Parte 2 — El chat

### 5.1 Trama
```
Preámbulo        Encabezado        Carga útil
C0  D1  CE  |  Length  Chksm8  |  Data0 ... Data(N-1)  Chksm16_L  Chksm16_H
```
Ejemplo real ("Hola invitado!", 14 bytes):
```
C0 D1 CE 0E F2 48 6F 6C 61 20 69 6E 76 69 74 61 64 6F 21 DD FA
```

### 5.2 Checksum por complemento a 2 (lo que más te van a preguntar)
- **Idea:** el emisor manda el negativo (complemento a 2) de la suma. El receptor **suma todo, incluido el checksum, y debe dar 0**.
- `Chksm8 = 0x100 − Length` → `Length + Chksm8 = 0x00` (mod 256). Ej.: 0x0E + 0xF2 = 0x100 → 0x00.
- `Chksm16 = 0x10000 − Σdatos` → `Σdatos + Chksm16 = 0x0000` (mod 65536). Ej.: Σ = 0x0523 → Chksm16 = 0xFADD.
- Se manda **primero el byte bajo** (L) y después el alto (H) → little-endian, igual que el AVR.
- Complemento a 2 = invertir bits y sumar 1: `-x == ~x + 1`. En C: `(uint8_t)(0 - len)`.
- **Limitación:** un checksum por suma NO detecta bytes intercambiados de lugar ni errores que se cancelan (+1 en un byte y −1 en otro). Un **CRC** sí los detecta (es más robusto). Buena respuesta si preguntan "¿qué mejorarías?".
- ¿Por qué un checksum separado para el encabezado? Si `Length` llega dañado, el receptor esperaría una cantidad equivocada de bytes y se "comería" la siguiente trama. Con `Chksm8` se rechaza de inmediato.

### 5.3 Decisiones que tomé (la hoja es ambigua — díselo al profe si pregunta)
1. La hoja dice **`0xDI`**, que no es hexadecimal. Usé **`0xD1`** (C0-D1-CE = "CODICE"). Si tu compañero usó otro valor, no se van a entender.
2. **Length = número de bytes de datos** (Data0..Data(N−1)). La tabla dice "Data 0 … Data N", que se podría leer como N+1 bytes.
3. Chksm8 protege solo a `Length`; Chksm16 protege solo a los datos (no al preámbulo).
4. No se mandan tramas vacías (Length = 0 se rechaza).

### 5.4 `ReceivePacket` = máquina de estados (no bloqueante)
```
PRE0 → PRE1 → PRE2 → LEN → CHK8 → DATA (×Length) → CHK16L → CHK16H
```
- Cada llamada consume lo que haya en la cola de UART2 y **regresa en cuanto no hay más**, sin esperar. Regresa `Length` si completó una trama válida, 0 si no.
- Si llega un byte que no es el esperado en el preámbulo, regresa a buscar `0xC0` (si ese byte era `0xC0`, ya cuenta como inicio). Así se **resincroniza** con basura en la línea.
- **Timeout de 100 ms** entre bytes: si la trama se queda a medias (cable desconectado, byte perdido), se descarta para no quedarse atorado.
- Los datos se juntan en un **buffer estático interno** y solo se copian a `data` cuando la trama es válida (porque la trama puede llegar repartida en varias llamadas).
- Probado en simavr: trama con Chksm16 malo → descartada; trama con Chksm8 malo → descartada; basura antes del preámbulo → la trama siguiente sí se recibe.

### 5.5 ¿Por qué no bloqueante?
Si `ProcessChat` usara `UART_gets()` (que espera el ENTER), el programa se quedaría parado: no se actualizaría el reloj ni se recibirían mensajes del invitado. Por eso se lee carácter por carácter con `UART_available()`, igual que una "super loop" cooperativa.

### 5.6 Pantalla (VT100)
- Renglón 2 reloj, renglón 3 millis/dif, renglón 5 "Online/Offline" (estático, como pide la hoja), renglones 6–17 historial, renglón 19 "Yo > ".
- El historial usa **región de desplazamiento** `ESC[6;17r` (DECSTBM): cuando se llena, solo esas líneas hacen *scroll*, sin redibujar todo.
- Después de imprimir el reloj o un mensaje se regresa el cursor a la línea de captura (`Input_Cursor()`), si no, lo que escribes aparece en otro lado.
- Colores: Yo = cian (`ESC[36m`), Invitado = verde (`ESC[32m`), `ESC[0m` restaura.

### 5.7 Por qué subí `BUFFER_SIZE` de 64 a 128 (UART.h)
`UART_putchar` espera si la cola de TX está llena. Mientras el main está "atorado" escribiendo en la terminal, la cola de RX de UART2 se sigue llenando por interrupción; una trama puede medir hasta 262 bytes. A 9600 bauds en UART0 escribir el reloj tarda ~40 ms y por UART2 a 115200 llegan ~460 bytes en ese tiempo. Con cola más grande hay más margen; si aun así se pierde un byte, **el checksum lo detecta** y la trama se descarta (no se muestra basura). Usa una velocidad alta en PuTTY (115200).

---

## 6. Errores del esqueleto (`Timer_Chat.c`) que corregí — te pueden preguntar
| Error | Corrección |
|---|---|
| `UART_puts(0,'\n\r')` con comillas simples (es un `int`, no una cadena) | comillas dobles |
| `str` no declarada | `char str[8];` |
| `clrscr`, `gotoxy` no existen en mi librería; `gotoxy(5,3)` sin el número de UART | `UART_clrscr(0)`, `UART_gotoxy(0,x,y)` |
| Se define `Clock_Date_Display` pero se llama `Clock_Display` | una sola `Clock_Display()` |
| `itoa(millis())` solo convierte 16 bits (el comentario lo avisa: a los 65.5 s se "reinicia") | `put_u64()` |
| `ReceivePacket` sin `return` | regresa la cantidad de datos o 0 |
| `Flag` del Timer2 sin `volatile` | `static volatile uint8_t Flag;` |
| `ISR(SIG_OUTPUT_COMPARE2A)` (nombre obsoleto) | `ISR(TIMER2_COMPA_vect)` |
| `UART_Ini(0,12345,...)` | innecesario: `UART0_AutoBaudRate()` ya inicializa UART0 |

---

## 7. Preguntas probables del profesor (con respuesta corta)

1. **¿Qué valor pones en OCR2A para 4 s?** → 32·4 − 1 = **127**.
2. **¿Por qué el −1?** → En CTC el contador va de 0 a OCR2A, o sea OCR2A+1 cuentas.
3. **¿Por qué solo 1 a 8 s?** → OCR2A es de 8 bits; 8 s = 256 cuentas a 32 Hz.
4. **¿Qué hace AS2? ¿y EXCLK?** → AS2: reloj asíncrono desde TOSC1/2. EXCLK: 1 = señal de reloj externa en TOSC1, 0 = cristal.
5. **¿Para qué sirven los bits ...UB de ASSR?** → Indican que una escritura todavía no se copia al dominio de 32 kHz; hay que esperar a que valgan 0.
6. **¿Qué pasa si no esperas?** → La escritura puede perderse/corromperse; los registros pueden quedar con valores raros.
7. **¿Qué ventaja tiene el Timer2 asíncrono?** → Sigue contando en Power-save (CPU dormido) → RTC de bajo consumo; base de tiempo estable e independiente del reloj del CPU.
8. **¿Diferencia entre CTC y modo normal?** → En CTC el hardware reinicia TCNT2 al llegar a OCR2A; no hay que recargar en la ISR (sin error acumulado por latencia).
9. **¿Por qué `volatile`?** → La variable cambia en la ISR; sin volatile el compilador puede optimizar la lectura.
10. **¿Por qué `millis()` deshabilita interrupciones?** → Es de 64 bits; el AVR lo copia byte por byte y la ISR podría cambiarlo a la mitad (lectura atómica).
11. **¿Por qué difiere millis contra el Timer2?** → Ver sección 4: dos osciladores físicos con tolerancias/derivas distintas.
12. **¿Cómo funciona el checksum de complemento a 2?** → La suma de todo (datos + checksum) da 0; si no, hay error.
13. **¿Qué errores NO detecta?** → Bytes permutados, errores que se compensan. CRC es mejor.
14. **¿Qué pasa si se pierde un byte a mitad de trama?** → Los checksums fallan o salta el timeout de 100 ms; la máquina de estados vuelve a buscar el preámbulo.
15. **¿Por qué TX con RX cruzados y GND común?** → Lo que uno transmite lo debe recibir el otro; sin tierra común no hay referencia de voltaje para los niveles lógicos.
16. **¿Qué pines son UART2?** → TXD2 = PH1 (D16), RXD2 = PH0 (D17).
17. **¿Por qué 115200 en UART2 si el error es de 2.1 %?** → Con U2X, UBRR = 16 → 117,647 bauds (+2.1 %). Las dos tarjetas son iguales y tienen el mismo error, así que se entienden. Contra otro equipo convendría 57,600 (UBRR=34, −0.8 %) o 76,800 (0.2 %).
18. **¿Para qué el preámbulo de 3 bytes?** → Para encontrar el inicio de la trama en un flujo de bytes y resincronizar; 3 bytes hacen poco probable que aparezca por accidente dentro de los datos.
19. **¿Qué pasaría con un mensaje que contenga `C0 D1 CE`?** → Mientras el receptor está en estado DATA no busca preámbulo, así que no hay problema; solo podría confundir si se pierde la sincronía (por eso existen los checksums y el timeout).
20. **¿Online/Offline cómo lo harías dinámico?** (siguiente práctica, probablemente) → Mandar un paquete *heartbeat* cada N s; si no llega nada del otro en 2·N s, mostrar "Offline".

---

## 8. Cómo probarlo en la tarjeta

1. Compila (`compilar.sh --bin`) y carga.
2. Abre PuTTY, teclea `U`. Debe salir `Autobauding done. UBRR0=...`.
3. Espera 7 s: el reloj pasa de 23:59:50 a 23:59:57, luego a 00:00:04.
4. Sin compañero: puentea **TX2 con RX2 de tu propia tarjeta** (D16↔D17). Lo que escribas debe aparecer dos veces: como "Yo" y como "Invitado" (loopback). Buena prueba rápida.
5. Con compañero: cables cruzados + GND, escriban los dos.
6. Deja correr unos minutos y anota `dif` (pregunta d). Toma captura.

### Capturas que faltan en el reporte (marcadas con [ESPACIO PARA CAPTURA])
- Terminal con el reloj y `dif` después de unos minutos (T-Juino con cristal).
- Chat funcionando entre las dos tarjetas.
- Foto de las conexiones.

---

## 9. Simulación (lo que ya está verificado)
En simavr (ATmega2560 @ 16 MHz, Timer2 asíncrono a 32.768 kHz): autobaud a 115200 (UBRR0 = 16), reloj cada 7 s con cambio de día, chat en ambos sentidos, rechazo de tramas corruptas, resincronización con basura y scroll del historial. Con el reloj del CPU desviado +100 ppm, a los 294 s `dif = +29 ms`, igual a lo calculado.

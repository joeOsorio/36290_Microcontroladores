# Notas – 36290 Microcontroladores

## Compilar y cargar a la Mega 2560 (`compilar.sh`)

Script único en `0_Recursos/Scripts/compilar.sh`. Trabaja sobre la **carpeta actual**
(o, desde VS Code, la carpeta del archivo abierto): compila todos los `.c`,
ensambla todos los `.asm`/`.S`/`.s`, genera el `.hex` y lo carga.

| Comando | Qué hace |
|---|---|
| `compilar.sh` | Compila y carga con las opciones guardadas (la 1ª vez pregunta) |
| `compilar.sh compilar` | Solo genera el `.hex` |
| `compilar.sh cargar [x.hex]` | Solo carga el `.hex` |
| `compilar.sh config` | Cambiar placa, puerto, nombre, ruta del `.hex` |
| `compilar.sh ver` | Ver opciones guardadas |
| `compilar.sh copiar` | Copiar el script a la carpeta actual (para entregar la práctica) |

Las opciones se guardan en `compilar.conf` dentro de cada carpeta de proyecto.

En VS Code: `Ctrl+Shift+P` → **Tasks: Run Task** → `AVR: ...` (definidas en `9_Semestre/.vscode/tasks.json`).

### Placas

| | Elegoo Mega 2560 | Mega genérica |
|---|---|---|
| Chip USB | ATmega16U2 ("USB Serial Device") | CH340 ("USB-SERIAL CH340") |
| Bootloader | Oficial, **STK500v2** | Tipo Optiboot, **STK500v1** |
| avrdude | `-c stk500v2` + pulso DTR previo | `-c arduino` |

- El avrdude de WinAVR (2010) y el de XLoader **no traen `-c wiring`** y no reinician
  la Elegoo al abrir el puerto → `stk500v2_ReceiveMessage(): timeout`.
  Solución (lo que hace XLoader por dentro): pulsar DTR con PowerShell y lanzar
  avrdude con `stk500v2` justo después. El script ya lo hace.
- `stk500_getsync(): not in sync: resp=0x00` = se usó `-c arduino` (STK500v1) con
  una placa cuyo bootloader es STK500v2.

## Ensamblador AVR: dos sintaxis

Las instrucciones del micro son las mismas (`ldi`, `out`, `sbi`, `rjmp`...), pero las
directivas cambian según el ensamblador:

- **avrasm2** (Microchip/Atmel Studio): proyectos "Assembler" de Studio.
- **GNU as** (WinAVR, lo que usa avr-gcc y `compilar.sh`).

`compilar.sh` ensambla con avr-gcc, o sea en sintaxis **GNU as**.
Los `.asm` de Microchip Studio **no** ensamblan tal cual: hay que convertirlos.

| Microchip Studio (avrasm2) | GNU as (avr-gcc) |
|---|---|
| `.include "m2560def.inc"` | `#include <avr/io.h>` |
| `.def temp = r16` | `#define temp r16` |
| `.equ X = 5` | `.equ X, 5` |
| `.cseg` / `.dseg` | `.section .text` / `.section .data` |
| `.org 0x0000` + vectores a mano | lo hace el enlazador; entrada = `main` |
| `out DDRB, r16` | `out _SFR_IO_ADDR(DDRB), r16` |
| `; comentario` | `; comentario` (igual) |

Rutinas en `.asm` llamadas desde C: deben estar en GNU as y llevar `.global nombre`.

Ejemplo (parpadeo PB7) en GNU as:

```asm
#include <avr/io.h>
        .global main
        .section .text
main:   ldi r16, (1<<PB7)
        out _SFR_IO_ADDR(DDRB), r16
ciclo:  sbi _SFR_IO_ADDR(PINB), PB7
        rjmp ciclo
```

# Clonador de melodías para la rokola

## 1. Instalar (una vez)
    pip install librosa soundfile
Para mp3/m4a necesitas ffmpeg (`winget install ffmpeg`).

## 2. Clonar una canción
    python Main.py "mi cancion.mp3" --inicio 15 --duracion 20 --nombre micancion
- `--inicio/--duracion`: recorta solo el coro o la parte que quieres (recomendado).
- `--transponer 12` / `-12`: sube o baja una octava si suena muy grave/agudo.
- `--min-ms 100`: súbelo si salen demasiadas notitas cortas.

Genera `micancion.h` y `micancion_preview.wav` (escúchalo: así va a sonar el buzzer).

## 3. Cargar a la rokola
1. Copia `micancion.h` a `Reproductor/`.
2. En `Reproductor/Main.c`: `#include "micancion.h"` y agrega
   `{ cancion_micancion, CANCION_MICANCION_LEN },` a `gCanciones[]`.
3. Compila como siempre:
   `avr-gcc -mmcu=atmega2560 -DF_CPU=16000000UL -Os Main.c -o Main.elf && avr-objcopy -O ihex -R .eeprom Main.elf Main.hex`
4. Buzzer: pin 11 (PB5/OC1A) y GND.

## Funciona mejor con
Tarareos, silbidos, un instrumento solo, o canciones donde la voz/melodía va clara.
En canciones con mucha mezcla puede agarrar notas del bajo o de la guitarra: recorta
la parte donde la melodía se escucha más fuerte.

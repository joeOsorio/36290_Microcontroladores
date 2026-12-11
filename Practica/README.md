# Práctica · Ejercicios integradores (estilo E3 / ordinario)

Cada carpeta `EjercicioN` trae lo que daría el profe en el examen:

- `Descripcion.md`: el enunciado con el formato del profe (firma de cada función + puntos), la figura de conexiones, las prácticas con las que se relaciona y los puntos que suele revisar.
- `Main.c`: la plantilla con los prototipos vacíos. Compila tal cual, para que la llenes.
- `diagram.json` + `wokwi.toml`: el circuito para Wokwi. `wokwi.toml` apunta a `bin\main.elf`, la misma convención que `Ordinario_0`.
- `FiguraN.png`: el diagrama de conexiones con puertos y pines de la Mega.

Las soluciones completas están aparte, en `Soluciones/EjercicioN/Main.c`, para no verlas sin querer. Todas compilan con `avr-gcc -mmcu=atmega2560` y se probaron en simulador (simavr): tiempos de paso, secuencias del motor, conteo del cronómetro y número de pasos del A4988.

| # | Ejercicio | Timer0 | Timer2 | Charlieplexing | Puertos | ADC | Motor a pasos | Prácticas |
|---|---|:-:|:-:|:-:|:-:|:-:|:-:|---|
| 1 | Vúmetro charlieplexeado | CTC 1 ms + multiplexeo | | ✓ | ✓ | 10 bits, ADC0 | | P5, P8, P11 · E2-ej2 |
| 2 | Atenuador con respiración | CTC 1 ms + `millis` | Fast PWM OC2B | | botón sin bloqueo | 8 bits, ADC8 | | P8, P10, P11, P4 · Salón 2/3 · E3-ej2 |
| 3 | Cronómetro 0.0–9.9 s | base de botones | CTC exacto + `TIC`/`TOC` | | 2 displays de 7 seg | | | P4, P8, P9 · E3-ej1 |
| 4 | Motor a pasos por puerto | CTC 1 ms da los pasos | | | read-modify-write | 10 bits, ADC0 | completo / medio paso | P4, P8, P11, P12 |
| 5 | Posicionador con A4988 | muestreo de 100 ms | CTC toggle OC2A = STEP | | DIR / ENABLE | 8 bits, ADC8 | posición (servo) | P10, P12, P8, P11 · E3-ej2 |
| 6 | Persiana automática (integrador) | base de 1 ms | Fast PWM modo 7 OC2B | ✓ | switch | 10 bits, ADC3 | medio paso | Ordinario · P5, P8, P10, P11, P12 |

## Orden sugerido

1 → 4 → 2 → 3 → 5 → 6. Los ejercicios 1 y 4 son las piezas con las que se arma el 6. Haz cada uno a mano como en el examen, simúlalo en Wokwi y solo entonces compáralo con la solución.

## Cómo correrlos

1. Abre `EjercicioN/Main.c` y compila con tu tarea de VS Code (`compilar.sh`, salida `--bin` → `bin/main.elf`).
2. En VS Code: `F1` → *Wokwi: Start Simulator* con `diagram.json` abierto.
3. En el ejercicio 5 mueve el potenciómetro despacio: el motor va al ángulo y se detiene.

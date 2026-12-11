# Ejercicio 6 (100 points) · Integrador estilo ordinario: persiana automática

**Temas:** todo junto, como el ordinario: ADC + Timer0 (base de tiempo) + charlieplexing + motor a pasos por puerto + Timer2 PWM en OC2B + switch
**Prácticas relacionadas:** P5 (charlieplexing), P8 (Timer0), P10 (Timer2 PWM en OC2B), P11 (ADC, muestreo y promedio), P12 (Timer0 + generador de tono) · Ordinario (LM35 + Timer0 + OC2B + switch) · Ejercicios 1 y 4 de esta carpeta

## Preguntas cortas (15 pts)

1. **(5 pts)** Para generar 1 kHz al 50 % en OC2B con el Timer2 en Fast PWM modo 7 (TOP = OCR2A) a 16 MHz, ¿qué prescaler, OCR2A y OCR2B se usan? Escribe TCCR2A y TCCR2B en hex. ¿Por qué no sirve N = 8?
2. **(5 pts)** Un motor de 1.8° por paso trabaja en medio paso. ¿Cuántos medios pasos se necesitan para girar 90°? Si se da un medio paso cada 5 ms, ¿a cuántas RPM gira?
3. **(5 pts)** ¿Cuántos LEDs se pueden manejar con 4 líneas usando charlieplexing? ¿Por qué las líneas que no se usan deben ser entrada **sin** pull-up?

## Programa (85 pts)

Implementar una persiana automática. Un sensor de luz (en Wokwi, un potenciómetro) está conectado a **ADC3 (PF3)**. La persiana la mueve un motor a pasos bipolar en **medio paso** en PC0–PC3 (mismo esquema que la Figura 4). La posición se muestra en 6 LEDs charlieplexeados en PA0–PA2 (misma red que la Figura 1). Un switch **SW1 en PE4** selecciona AUTO/MANUAL y un buzzer en **OC2B (PH6)** avisa cuando la persiana llega a su posición. La frecuencia del CPU es 16 MHz.

![Figura 6](Figura6.png)

**Funcionamiento**

- Se toma **1 muestra cada 250 ms** con el Timer0 como base de tiempo, y **cada 1 s** se calcula el promedio de las 4 muestras. Ojo: no son 4 lecturas seguidas.
- **SW1 = 1 (AUTO):** la persiana se cierra en proporción a la luz: promedio 0 → 0 medios pasos (abierta) y promedio 1023 → 400 medios pasos (1 vuelta, cerrada).
- **SW1 = 0 (MANUAL):** la persiana se abre por completo (objetivo = 0).
- El motor avanza 1 medio paso cada 5 ms hacia el objetivo, desde la ISR del Timer0.
- Los 6 LEDs muestran la posición como barra (0 LEDs = abierta, 6 = cerrada), multiplexados a 1 ms por LED. Con cualquier movimiento desde 0 ya se enciende 1 LED.
- Al llegar al objetivo suena un beep de **1 kHz al 50 % durante 200 ms** en OC2B. El tiempo se lleva con contadores en la ISR, sin retardos bloqueantes.

**Rúbrica**

| Criterio | Pts |
|---|---|
| Configuración correcta del ADC | 10 |
| Configuración correcta del Timer0 (base de tiempo) | 10 |
| Charlieplexing correcto (`Charlie_SetLed` + multiplexeo) | 15 |
| Motor a pasos (secuencia de medio paso, solo PC3–PC0) | 15 |
| PWM en OC2B a 1 kHz (Timer2 configurado de verdad) | 10 |
| Funcionamiento correcto (250 ms / 1 s, AUTO/MANUAL, beep al llegar) | 25 |

**Restricciones:** sin `_delay_ms()`; no regresar apuntadores a arreglos locales; las variables de 16 bits compartidas con la ISR se escriben y leen de forma atómica.

---

## Errores del ordinario pasado que este ejercicio te obliga a evitar

- El Timer0 es solo la base de tiempo: 1 ms en CTC y contar en la ISR. No intentes que 250 ms quepan en 8 bits.
- Si usas OC2B, el Timer2 tiene que estar configurado. `OCR2B = 440` no cabe en 8 bits.
- El vector de la ISR tiene que coincidir con el bit habilitado: `OCIE0A` ↔ `TIMER0_COMPA_vect`.
- El patrón del buzzer va con contadores en la ISR, no con `delay_ms` en el lazo.

## Para simular

Compila a `bin/main.elf` y abre `diagram.json` en Wokwi. Pon SW1 en AUTO y mueve el potenciómetro: después de ≤ 1 s el motor se mueve, la barra crece y al llegar suena el beep. Si pasas SW1 a MANUAL, la persiana regresa a 0.

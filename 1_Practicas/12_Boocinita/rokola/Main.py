#!/usr/bin/env python3
"""
Main.py - Clonador de melodias para la rokola (ATmega2560 + buzzer)

Recibe un audio (mp3, wav, m4a, ogg...), detecta la melodia nota por nota
y genera:
  1) <nombre>.h        -> arreglo en PROGMEM {frecuencia_Hz, duracion_ms}
  2) <nombre>_preview.wav -> como va a sonar en el buzzer (onda cuadrada)
  3) Lista de notas en consola (Do, Re, Mi...)

Uso basico:
  python Main.py cancion.mp3
  python Main.py cancion.mp3 --inicio 30 --duracion 20      (recorta 20 s desde el seg 30)
  python Main.py cancion.mp3 --nombre mario --transponer 12  (sube una octava)

Requiere: pip install librosa soundfile   (y ffmpeg para mp3/m4a)
"""

import argparse
import os
import re
import sys

import numpy as np

try:
    import librosa
    import soundfile as sf
except ImportError:
    sys.exit("Falta instalar: pip install librosa soundfile")

NOMBRES = ["Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"]
SR = 22050
HOP = 256  # ~11.6 ms por frame


def nombre_nota(midi):
    return f"{NOMBRES[midi % 12]}{midi // 12 - 1}"


def midi_a_hz(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def cargar_audio(ruta, inicio, duracion):
    """Carga cualquier formato. Si soundfile no lo soporta (m4a, mp3...), usa ffmpeg."""
    try:
        return librosa.load(ruta, sr=SR, mono=True, offset=inicio, duration=duracion)[0]
    except Exception:
        pass
    import shutil
    import subprocess
    if not shutil.which("ffmpeg"):
        sys.exit("Para este formato necesitas ffmpeg (Windows: winget install ffmpeg)")
    cmd = ["ffmpeg", "-loglevel", "error", "-ss", str(inicio)]
    if duracion:
        cmd += ["-t", str(duracion)]
    cmd += ["-i", ruta, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"]
    r = subprocess.run(cmd, capture_output=True)
    if r.returncode != 0:
        sys.exit("ffmpeg no pudo leer el archivo:\n" + r.stderr.decode(errors="ignore"))
    return np.frombuffer(r.stdout, dtype=np.float32).copy()


def detectar_notas(y, sr, nota_min, nota_max, min_ms, quitar_bateria):
    """Regresa lista de (midi o None para silencio, duracion_ms)."""
    y_original = y
    if quitar_bateria:
        # Separa lo armonico (voz, instrumentos) de lo percusivo (bateria)
        y = librosa.effects.harmonic(y, margin=3.0)

    f0, voiced, prob = librosa.pyin(
        y, sr=sr, hop_length=HOP,
        fmin=librosa.midi_to_hz(nota_min),
        fmax=librosa.midi_to_hz(nota_max),
    )

    # Volumen por frame para no confundir ruido bajito con notas
    rms = librosa.feature.rms(y=y, hop_length=HOP)[0]
    rms = np.pad(rms, (0, max(0, len(f0) - len(rms))))[: len(f0)]
    umbral = 0.1 * np.percentile(rms, 95)

    midi = np.full(len(f0), -1, dtype=int)
    ok = voiced & ~np.isnan(f0) & (rms > umbral)
    midi[ok] = np.round(librosa.hz_to_midi(f0[ok])).astype(int)

    # Filtro de mediana para quitar saltitos de 1-2 frames
    k = 5
    pad = np.pad(midi, k // 2, mode="edge")
    midi = np.array([int(np.median(pad[i:i + k])) for i in range(len(midi))])

    # Ataques (golpes de nota) para separar notas repetidas: Do-Do no es un Do largo
    # Solo se mira la banda de la melodia (>180 Hz) para que el bombo no cuente
    S = librosa.feature.melspectrogram(y=y_original, sr=sr, hop_length=HOP, fmin=180, n_mels=96)
    fuerza = librosa.onset.onset_strength(S=librosa.power_to_db(S), sr=sr, hop_length=HOP)
    espera = max(1, int(min_ms / (1000.0 * HOP / sr)))
    ataques = set(librosa.onset.onset_detect(
        onset_envelope=fuerza, sr=sr, hop_length=HOP, delta=0.15, wait=espera))

    # Agrupar frames iguales consecutivos en notas; un ataque inicia nota nueva
    ms_frame = 1000.0 * HOP / sr
    notas = []  # [midi, duracion_ms, empieza_con_ataque]
    actual, cuenta, ataque = midi[0], 0, True
    for i, m in enumerate(midi):
        nuevo_golpe = i in ataques and m != -1 and cuenta * ms_frame >= min_ms
        if m == actual and not nuevo_golpe:
            cuenta += 1
        else:
            notas.append([actual, cuenta * ms_frame, ataque])
            actual, cuenta, ataque = m, 1, nuevo_golpe
    notas.append([actual, cuenta * ms_frame, ataque])

    # Absorber notas demasiado cortas en la anterior (son ruido o transiciones)
    limpias = []
    for m, d, golpe in notas:
        if d < min_ms and limpias:
            limpias[-1][1] += d
        elif limpias and limpias[-1][0] == m and not golpe:
            limpias[-1][1] += d
        else:
            limpias.append([m, d])

    # Quitar silencio al inicio y al final
    while limpias and limpias[0][0] == -1:
        limpias.pop(0)
    while limpias and limpias[-1][0] == -1:
        limpias.pop()

    return [(None if m == -1 else m, int(round(d))) for m, d in limpias]


def ajustar_rango(notas, transponer, buzzer_min, buzzer_max):
    """Transpone y mete las notas al rango que suena bien en un buzzer."""
    salida = []
    for m, d in notas:
        if m is not None:
            m += transponer
            while m < buzzer_min:
                m += 12
            while m > buzzer_max:
                m -= 12
        salida.append((m, d))
    return salida


def escribir_header(notas, nombre, ruta):
    ident = re.sub(r"\W", "_", nombre).lower()
    if ident[0].isdigit():
        ident = "c_" + ident
    guarda = ident.upper() + "_H"
    total = sum(d for _, d in notas) / 1000

    lineas = [
        f"/* {nombre}.h - generado por Main.py ({len(notas)} notas, {total:.1f} s) */",
        f"#ifndef {guarda}",
        f"#define {guarda}",
        "",
        "#include <avr/pgmspace.h>",
        "#include \"Nota.h\"",
        "",
        f"const sNota_t cancion_{ident}[] PROGMEM = {{",
    ]
    for m, d in notas:
        if m is None:
            lineas.append(f"  {{    0, {d:5d} }},  /* silencio */")
        else:
            lineas.append(f"  {{ {int(round(midi_a_hz(m))):4d}, {d:5d} }},  /* {nombre_nota(m)} */")
    lineas += [
        "};",
        f"#define CANCION_{ident.upper()}_LEN (sizeof(cancion_{ident}) / sizeof(sNota_t))",
        "",
        f"#endif /* {guarda} */",
        "",
    ]
    with open(ruta, "w", encoding="utf-8") as f:
        f.write("\n".join(lineas))
    return ident


def escribir_preview(notas, ruta, sr=SR):
    """Sintetiza onda cuadrada (como suena un buzzer) para escuchar el resultado."""
    partes = []
    for m, d in notas:
        n = int(sr * d / 1000)
        if m is None or n == 0:
            partes.append(np.zeros(n))
            continue
        t = np.arange(n) / sr
        onda = 0.25 * np.sign(np.sin(2 * np.pi * midi_a_hz(m) * t))
        # pequena separacion entre notas, igual que en el micro
        corte = min(n, int(sr * 0.01))
        onda[-corte:] = 0
        partes.append(onda)
    sf.write(ruta, np.concatenate(partes) if partes else np.zeros(1), sr)


def main():
    p = argparse.ArgumentParser(description="Clona la melodia de un audio para la rokola")
    p.add_argument("audio", help="archivo de audio (mp3, wav, m4a, ...)")
    p.add_argument("--nombre", help="nombre de la cancion (default: nombre del archivo)")
    p.add_argument("--inicio", type=float, default=0, help="segundo donde empezar")
    p.add_argument("--duracion", type=float, default=None, help="segundos a procesar")
    p.add_argument("--transponer", type=int, default=0, help="semitonos (+12 = una octava arriba)")
    p.add_argument("--min-ms", type=int, default=70, help="duracion minima de una nota")
    p.add_argument("--con-bateria", action="store_true", help="no intentar quitar la percusion")
    p.add_argument("--salida", default=".", help="carpeta de salida")
    a = p.parse_args()

    nombre = a.nombre or os.path.splitext(os.path.basename(a.audio))[0]
    os.makedirs(a.salida, exist_ok=True)

    print(f"Cargando {a.audio} ...")
    y, sr = cargar_audio(a.audio, a.inicio, a.duracion), SR
    if len(y) == 0:
        sys.exit("El audio esta vacio (revisa --inicio/--duracion)")

    print("Detectando notas (puede tardar unos segundos)...")
    notas = detectar_notas(
        y, sr,
        nota_min=librosa.note_to_midi("C2"), nota_max=librosa.note_to_midi("C7"),
        min_ms=a.min_ms, quitar_bateria=not a.con_bateria,
    )
    # Rango comodo para buzzer piezo: Do4 (262 Hz) a Do7 (2093 Hz)
    notas = ajustar_rango(notas, a.transponer, 60, 96)

    if not any(m is not None for m, _ in notas):
        sys.exit("No se detectaron notas. Prueba con un fragmento donde se escuche clara la melodia.")

    ruta_h = os.path.join(a.salida, f"{nombre}.h")
    ruta_wav = os.path.join(a.salida, f"{nombre}_preview.wav")
    ident = escribir_header(notas, nombre, ruta_h)
    escribir_preview(notas, ruta_wav)

    print("\nNotas detectadas:")
    print("  " + "  ".join(f"{nombre_nota(m) if m is not None else '--'}({d})" for m, d in notas[:40]))
    if len(notas) > 40:
        print(f"  ... y {len(notas) - 40} mas")
    print(f"\nListo: {len(notas)} notas")
    print(f"  Header : {ruta_h}   -> usa cancion_{ident} y CANCION_{ident.upper()}_LEN")
    print(f"  Preview: {ruta_wav}  (escuchalo antes de cargarlo al micro)")
    print(f"  Flash  : ~{len(notas) * 4} bytes")


if __name__ == "__main__":
    main()

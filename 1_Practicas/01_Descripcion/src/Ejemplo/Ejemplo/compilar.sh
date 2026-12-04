#!/bin/bash
# =============================================================================
#  compilar.sh  -  Compila (C + ASM) y carga el programa a una Mega 2560
#  Requiere WinAVR en el PATH (avr-gcc, avr-objcopy, avr-size, avrdude).
#
#  Uso:
#    ./compilar.sh                  compila y carga (usa las opciones guardadas)
#    ./compilar.sh compilar         solo compila y genera el .hex
#    ./compilar.sh cargar [x.hex]   solo carga el .hex (o el que le indiques)
#    ./compilar.sh config           cambiar placa, puerto, ruta del .hex, etc.
#    ./compilar.sh ver              mostrar las opciones guardadas
#    ./compilar.sh copiar           copia este script a la carpeta actual
#
#  Trabaja sobre la CARPETA ACTUAL (donde estas parado o, desde VS Code, la
#  carpeta del archivo abierto). Asi hay una sola copia del script para todas
#  las practicas: 0_Recursos/Scripts/compilar.sh
#
#  Las opciones se guardan en "compilar.conf" dentro de cada carpeta de
#  proyecto (la primera vez se preguntan). Tambien puedes editarlo a mano.
#
#  Fuentes: compila TODOS los .c y ensambla TODOS los .asm / .S / .s de la
#  carpeta (con avr-gcc -x assembler-with-cpp, sintaxis GNU as).
#
#  Placas:
#   - elegoo   : USB con ATmega16U2 ("USB Serial Device"), bootloader oficial
#                STK500v2. Hay que reiniciarla con un pulso DTR antes de avrdude.
#   - generica : USB con CH340, bootloader STK500v1 (-c arduino); se reinicia
#                sola al abrir el puerto.
# =============================================================================

SCRIPT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/$(basename "${BASH_SOURCE[0]}")"
DIR_SCRIPT="$(pwd)"          # carpeta del proyecto = carpeta actual
CONF="${DIR_SCRIPT}/compilar.conf"
MCU="atmega2560"

# ---------- Valores por defecto (se sobrescriben con compilar.conf) ----------
PLACA="elegoo"
PUERTO="COM3"
F_CPU="16000000UL"
if [ -f "${DIR_SCRIPT}/main.c" ]; then NOMBRE="main"; else NOMBRE="$(basename "$DIR_SCRIPT")"; fi
RUTA_HEX=""          # vacio = <carpeta del proyecto>/<NOMBRE>.hex

# ------------------------------- Utilidades ----------------------------------
error() { echo "ERROR: $*" >&2; exit 1; }

# Convierte rutas tipo Windows (C:\...) a formato Git Bash (/c/...)
a_ruta_unix() {
  local r="$1"
  r="${r%\"}"; r="${r#\"}"                       # quita comillas si las pegaste
  if [[ "$r" == *\\* || "$r" =~ ^[A-Za-z]: ]]; then
    if command -v cygpath >/dev/null 2>&1; then r="$(cygpath -u "$r")"; else r="${r//\\//}"; fi
  fi
  echo "$r"
}

# Ruta final del .hex (absoluta; si es carpeta, le agrega <NOMBRE>.hex)
ruta_hex_final() {
  local r="${RUTA_HEX:-${DIR_SCRIPT}/${NOMBRE}.hex}"
  [[ "$r" = /* ]] || r="${DIR_SCRIPT}/${r}"
  if [ -d "$r" ] || [[ "$r" == */ ]]; then r="${r%/}/${NOMBRE}.hex"; fi
  echo "$r"
}

guardar_config() {
  q() { printf "'%s'" "${1//\'/\'\\\'\'}"; }
  {
    echo "# Opciones de compilar.sh  (cambialas con ./compilar.sh config o aqui mismo)"
    echo "PLACA=$(q "$PLACA")        # elegoo | generica"
    echo "PUERTO=$(q "$PUERTO")"
    echo "NOMBRE=$(q "$NOMBRE")      # nombre del .elf/.hex"
    echo "RUTA_HEX=$(q "$RUTA_HEX")  # vacio = carpeta del proyecto"
    echo "F_CPU=$(q "$F_CPU")"
  } > "$CONF"
  echo "Opciones guardadas en compilar.conf"
}

mostrar_config() {
  echo "  Placa   : $PLACA"
  echo "  Puerto  : $PUERTO"
  echo "  Nombre  : $NOMBRE"
  echo "  .hex    : $(ruta_hex_final)"
  echo "  F_CPU   : $F_CPU"
}

preguntar() {   # preguntar "Texto" valor_actual  -> imprime la respuesta (Enter = actual)
  local resp
  read -r -p "$1 [$2]: " resp
  echo "${resp:-$2}"
}

configurar() {
  echo "=== Configuracion (Enter = dejar el valor actual) ==="
  while true; do
    echo "Placa:  1) elegoo   (ATmega16U2 / 'USB Serial Device', STK500v2)"
    echo "        2) generica (CH340, STK500v1)"
    local r; r="$(preguntar "Opcion" "$PLACA")"
    case "$r" in
      1|elegoo)   PLACA="elegoo";   break ;;
      2|generica) PLACA="generica"; break ;;
      *) echo "Opcion no valida." ;;
    esac
  done
  PUERTO="$(preguntar "Puerto COM (ver Administrador de dispositivos)" "$PUERTO")"
  PUERTO="${PUERTO^^}"
  NOMBRE="$(preguntar "Nombre del programa (.elf/.hex)" "$NOMBRE")"
  echo "Ruta del .hex: carpeta o archivo; puedes pegar la ruta de Windows."
  echo "  Escribe '-' para usar la carpeta del proyecto."
  local h; h="$(preguntar "Ruta del .hex" "${RUTA_HEX:--}")"
  if [ "$h" = "-" ]; then RUTA_HEX=""; else RUTA_HEX="$(a_ruta_unix "$h")"; fi
  F_CPU="$(preguntar "Frecuencia F_CPU" "$F_CPU")"
  guardar_config
  echo; mostrar_config
}

# ------------------------------- Compilar ------------------------------------
compilar() {
  cd "$DIR_SCRIPT" || error "No pude entrar a $DIR_SCRIPT"
  local OBJS=() f ext obj
  for f in *; do
    [ -f "$f" ] || continue
    ext="${f##*.}"; ext="${ext,,}"
    case "$ext" in
      c)
        obj="${f%.*}.o"
        echo "Compilando  $f..."
        avr-gcc -mmcu=${MCU} -DF_CPU=${F_CPU} -Os -Wall -c "$f" -o "$obj" \
          || error "al compilar $f. No se genero el .hex."
        OBJS+=("$obj") ;;
      asm|s)
        obj="${f%.*}_asm.o"
        echo "Ensamblando $f..."
        avr-gcc -mmcu=${MCU} -DF_CPU=${F_CPU} -x assembler-with-cpp -c "$f" -o "$obj" \
          || error "al ensamblar $f. No se genero el .hex."
        OBJS+=("$obj") ;;
    esac
  done
  [ ${#OBJS[@]} -gt 0 ] || error "No hay archivos .c ni .asm en $DIR_SCRIPT"

  echo "Enlazando ${OBJS[*]}..."
  avr-gcc -mmcu=${MCU} -o "${NOMBRE}.elf" "${OBJS[@]}" || error "al enlazar. No se genero el .hex."

  local HEX; HEX="$(ruta_hex_final)"
  mkdir -p "$(dirname "$HEX")" || error "No pude crear la carpeta de $HEX"
  avr-objcopy -O ihex -R .eeprom "${NOMBRE}.elf" "$HEX" || error "al generar el .hex"
  avr-size --mcu=${MCU} -C "${NOMBRE}.elf"
  echo "Listo: $HEX"
}

# -------------------------------- Cargar -------------------------------------
reset_dtr() {   # Pulso DTR para que el ATmega16U2 reinicie al 2560 (lo que hace XLoader)
  echo "Reiniciando la placa en ${PUERTO} (pulso DTR)..."
  powershell.exe -NoProfile -Command "\$p = New-Object System.IO.Ports.SerialPort '${PUERTO}',115200; \$p.DtrEnable = \$true; \$p.Open(); Start-Sleep -Milliseconds 100; \$p.DtrEnable = \$false; \$p.Close()" \
    || error "No se pudo abrir ${PUERTO}. Esta ocupado o el puerto es otro? (./compilar.sh config)"
}

cargar() {
  local HEX="${1:-$(ruta_hex_final)}"
  HEX="$(a_ruta_unix "$HEX")"
  [[ "$HEX" = /* ]] || HEX="$(pwd)/$HEX"
  [ -f "$HEX" ] || error "No existe el .hex: $HEX  (compila primero)"

  local PROG
  case "$PLACA" in
    elegoo)   PROG="stk500v2"; reset_dtr ;;
    generica) PROG="arduino" ;;
    *) error "Placa desconocida '$PLACA' (./compilar.sh config)" ;;
  esac

  echo "Cargando $(basename "$HEX") a la placa $PLACA en $PUERTO..."
  # avrdude se confunde con la "C:" de las rutas en -U, por eso se usa
  # el nombre del archivo desde su propia carpeta.
  ( cd "$(dirname "$HEX")" && \
    avrdude -c ${PROG} -p m2560 -P "${PUERTO}" -b 115200 -D -U "flash:w:$(basename "$HEX"):i" ) \
    || error "avrdude fallo. Revisa placa/puerto con ./compilar.sh config"
}

# --------------------------------- Main --------------------------------------
ACCION="${1:-todo}"

if [ -f "$CONF" ]; then
  # shellcheck disable=SC1090
  source "$CONF"
elif [[ "$ACCION" == todo || "$ACCION" == compilar || "$ACCION" == cargar ]]; then
  echo "Primera vez: configura tus opciones."
  configurar; echo
fi

case "$ACCION" in
  todo)
    echo "--- Placa: $PLACA | Puerto: $PUERTO | (./compilar.sh config para cambiar) ---"
    compilar && cargar ;;
  compilar) compilar ;;
  cargar)   cargar "$2" ;;
  config)   configurar ;;
  ver)      echo "Proyecto: $DIR_SCRIPT"; mostrar_config ;;
  copiar)
    if [ "$SCRIPT" = "${DIR_SCRIPT}/compilar.sh" ]; then echo "Ya estas en la carpeta del script."
    else cp "$SCRIPT" "${DIR_SCRIPT}/compilar.sh" && echo "Copiado a ${DIR_SCRIPT}/compilar.sh"; fi ;;
  ayuda|-h|--help) sed -n '2,31p' "$SCRIPT" | sed 's/^# \{0,1\}//' ;;
  *) echo "Accion desconocida: $ACCION"; echo "Usa: compilar.sh [compilar|cargar|config|ver|copiar|ayuda]"; exit 1 ;;
esac

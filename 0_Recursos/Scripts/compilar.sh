#!/bin/bash
# =============================================================================
#  compilar.sh  -  Compila (C + ASM) y carga el programa a una Mega 2560
#  Usa el avr-gcc de AVR Studio 5.1 (o WinAVR si no esta). avrdude: WinAVR o
#  el que trae XLoader (AVRDUDE_EXE en compilar.conf).
#
#  Uso:
#    ./compilar.sh                  compila y carga (usa las opciones guardadas)
#    ./compilar.sh compilar         solo compila y genera el .hex
#    ./compilar.sh cargar [x.hex]   solo carga el .hex (o el que le indiques)
#    ./compilar.sh config           cambiar placa, puerto, ruta del .hex, etc.
#    ./compilar.sh ver              mostrar las opciones guardadas
#    ./compilar.sh copiar           copia este script a la carpeta actual
#    ./compilar.sh depurar          compila con -g -O1 a debug.elf (para simavr + avr-gdb)
#
#  Opcion --bin (en cualquier posicion, ej. ./compilar.sh todo --bin):
#    los temporales (.o, .elf, .hex y compilar.conf) van a la subcarpeta
#    "bin/" del proyecto en vez de quedar junto al codigo.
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
#   - generica : USB con CH340. Se reinicia con pulso DTR y se prueba primero
#                STK500v2 (bootloader normal de la Mega 2560); si no responde,
#                se reintenta con STK500v1 (-c arduino).
#   - tjuino   : T-Juino (UABC) con ATmega1280, bootloader STK500v1
#                (-c arduino) a 57600 baudios; compila con -mmcu=atmega1280.
# =============================================================================

SCRIPT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/$(basename "${BASH_SOURCE[0]}")"
DIR_SCRIPT="$(pwd)"          # carpeta del proyecto = carpeta actual

# --bin: temporales (.o .elf .hex .conf) en <proyecto>/bin
SALIDA="."                   # relativa a DIR_SCRIPT
ARGS=()
for a in "$@"; do
  if [ "$a" = "--bin" ]; then SALIDA="bin"; else ARGS+=("$a"); fi
done
set -- "${ARGS[@]}"
DIR_SALIDA="${DIR_SCRIPT}/${SALIDA}"; DIR_SALIDA="${DIR_SALIDA%/.}"
CONF="${DIR_SALIDA}/compilar.conf"
MCU="atmega2560"
OPT="-Os"                    # optimizacion normal; "depurar" usa -g -O1

# ---------- Valores por defecto (se sobrescriben con compilar.conf) ----------
PLACA="elegoo"
PUERTO="COM3"
F_CPU="16000000UL"
if [ -f "${DIR_SCRIPT}/main.c" ]; then NOMBRE="main"; else NOMBRE="$(basename "$DIR_SCRIPT")"; fi
RUTA_HEX=""          # vacio = <carpeta de salida>/<NOMBRE>.hex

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
  local r="${RUTA_HEX:-${DIR_SALIDA}/${NOMBRE}.hex}"
  [[ "$r" = /* ]] || r="${DIR_SCRIPT}/${r}"
  if [ -d "$r" ] || [[ "$r" == */ ]]; then r="${r%/}/${NOMBRE}.hex"; fi
  echo "$r"
}

guardar_config() {
  q() { printf "'%s'" "${1//\'/\'\\\'\'}"; }
  mkdir -p "$DIR_SALIDA" || error "No pude crear $DIR_SALIDA"
  {
    echo "# Opciones de compilar.sh  (cambialas con ./compilar.sh config o aqui mismo)"
    echo "PLACA=$(q "$PLACA")        # elegoo | generica | tjuino"
    echo "PUERTO=$(q "$PUERTO")"
    echo "NOMBRE=$(q "$NOMBRE")      # nombre del .elf/.hex"
    echo "RUTA_HEX=$(q "$RUTA_HEX")  # vacio = carpeta de salida (proyecto, o bin/ con --bin)"
    echo "F_CPU=$(q "$F_CPU")"
    echo "AVR_BIN=$(q "$AVR_BIN")    # vacio = AVR Studio 5.1 (automatico)"
    echo "AVRDUDE_EXE=$(q "$AVRDUDE_EXE")  # vacio = buscar avrdude (WinAVR); o el de XLoader"
  } > "$CONF"
  echo "Opciones guardadas en ${SALIDA}/compilar.conf"
}

mostrar_config() {
  echo "  Placa   : $PLACA"
  echo "  Puerto  : $PUERTO"
  echo "  Nombre  : $NOMBRE"
  echo "  Salida  : ${DIR_SALIDA}  (.o .elf .conf)"
  echo "  .hex    : $(ruta_hex_final)"
  echo "  F_CPU   : $F_CPU"
}

preguntar() {   # preguntar "Texto" valor_actual  -> imprime la respuesta (Enter = actual)
  local resp
  read -r -p "$1 [$2]: " resp
  echo "${resp:-$2}"
}

# Lista los puertos COM conectados (con su nombre, ej. "USB-SERIAL CH340 (COM9)")
PUERTOS=()
listar_puertos() {
  local l n=0
  echo "Puertos disponibles:"
  while IFS= read -r l; do
    l="${l%$'\r'}"; [ -n "$l" ] || continue
    n=$((n+1)); PUERTOS+=("$(grep -oE 'COM[0-9]+' <<<"$l" | tail -1)")
    echo "  $n) $l"
  done < <(powershell.exe -NoProfile -Command "Get-CimInstance Win32_PnPEntity | Where-Object { \$_.Name -match '\(COM[0-9]+\)' } | Sort-Object Name | ForEach-Object { \$_.Name }" 2>/dev/null)
  [ $n -gt 0 ] || echo "  (no encontre ninguno; conecta la placa o escribe el COM a mano)"
}

configurar() {
  echo "=== Configuracion (Enter = dejar el valor actual) ==="
  while true; do
    echo "Placa:  1) elegoo   (ATmega16U2 / 'USB Serial Device', STK500v2)"
    echo "        2) generica (CH340; prueba STK500v2 y luego STK500v1)"
    echo "        3) tjuino   (T-Juino, ATmega1280, STK500v1 a 57600)"
    local r; r="$(preguntar "Opcion" "$PLACA")"
    case "$r" in
      1|elegoo)   PLACA="elegoo";   break ;;
      2|generica) PLACA="generica"; break ;;
      3|tjuino)   PLACA="tjuino";   break ;;
      *) echo "Opcion no valida." ;;
    esac
  done
  listar_puertos
  local pr; pr="$(preguntar "Puerto (numero de la lista o COMx)" "$PUERTO")"
  if [[ "$pr" =~ ^[0-9]+$ ]] && [ "$pr" -ge 1 ] && [ "$pr" -le ${#PUERTOS[@]} ]; then
    PUERTO="${PUERTOS[$((pr-1))]}"
  else
    PUERTO="${pr^^}"
  fi
  echo "  -> $PUERTO"
  NOMBRE="$(preguntar "Nombre del programa (.elf/.hex)" "$NOMBRE")"
  echo "Ruta del .hex: carpeta o archivo; puedes pegar la ruta de Windows."
  echo "  Escribe '-' para usar la carpeta de salida (${SALIDA})."
  local h; h="$(preguntar "Ruta del .hex" "${RUTA_HEX:--}")"
  if [ "$h" = "-" ]; then RUTA_HEX=""; else RUTA_HEX="$(a_ruta_unix "$h")"; fi
  F_CPU="$(preguntar "Frecuencia F_CPU" "$F_CPU")"
  guardar_config
  echo; mostrar_config
}

# ----------------------- Buscar el toolchain AVR -----------------------------
# Se usa de preferencia el compilador de AVR Studio 5.1. Las herramientas se
# llaman con su ruta completa (NO se toca el PATH, porque la carpeta de AVR
# Studio trae copias viejas de mkdir/cat/dirname que chocarian con Git Bash).
# Orden de busqueda:
#   1) AVR_BIN='C:\ruta\bin' en compilar.conf (si lo pones)
#   2) AVR Studio 5.1
#   3) lo que haya en el PATH
#   4) WinAVR / Atmel Studio 7 / Arduino
# Para avrdude (AVR Studio no lo trae) puedes poner en compilar.conf:
#   AVRDUDE_EXE='C:\ruta\XLoader\avrdude.exe'
RUTAS_PREFERIDAS=(
  "/c/Program Files (x86)/Atmel/AVR Studio 5.1/extensions/Atmel/AVRGCC/"*"/AVRToolchain/bin"
)
RUTAS_RESPALDO=(
  "/c/WinAVR-20100110/bin"
  "/c/WinAVR/bin"
  "/c/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin"
  "/c/Program Files (x86)/Arduino/hardware/tools/avr/bin"
  "/c/Program Files/Arduino/hardware/tools/avr/bin"
)

buscar_herramienta() {   # buscar_herramienta <programa>  -> imprime la ruta completa
  local d
  for d in ${AVR_BIN:+"$(a_ruta_unix "$AVR_BIN")"} "${RUTAS_PREFERIDAS[@]}"; do
    [ -f "$d/$1.exe" ] && { echo "$d/$1.exe"; return 0; }
    [ -f "$d/$1" ]     && { echo "$d/$1";     return 0; }
  done
  command -v "$1" 2>/dev/null && return 0
  for d in "${RUTAS_RESPALDO[@]}"; do
    [ -f "$d/$1.exe" ] && { echo "$d/$1.exe"; return 0; }
    [ -f "$d/$1" ]     && { echo "$d/$1";     return 0; }
  done
  return 1
}

requiere_compilador() {
  AVR_GCC="$(buscar_herramienta avr-gcc)" \
    || error "No encontre avr-gcc (ni el de AVR Studio 5.1). Pon AVR_BIN='C:\ruta\al\bin' en compilar.conf"
  AVR_OBJCOPY="$(buscar_herramienta avr-objcopy)" || error "No encontre avr-objcopy junto a $AVR_GCC"
  AVR_SIZE="$(buscar_herramienta avr-size)"       || AVR_SIZE=""
  echo "Compilador: $AVR_GCC"
}

requiere_avrdude() {
  if [ -n "$AVRDUDE_EXE" ]; then
    AVRDUDE="$(a_ruta_unix "$AVRDUDE_EXE")"
    [ -f "$AVRDUDE" ] || error "AVRDUDE_EXE apunta a un archivo que no existe: $AVRDUDE_EXE"
  else
    AVRDUDE="$(buscar_herramienta avrdude)" \
      || error "No encontre avrdude (AVR Studio no lo trae). Carga $(basename "$(ruta_hex_final)") con XLoader, o pon AVRDUDE_EXE='C:\ruta\XLoader\avrdude.exe' en compilar.conf"
  fi
}

# ------------------------------- Compilar ------------------------------------
compilar() {
  [ "$PLACA" = "tjuino" ] && MCU="atmega1280"   # elegoo/generica siguen con atmega2560
  echo "MCU: $MCU"
  requiere_compilador
  cd "$DIR_SCRIPT" || error "No pude entrar a $DIR_SCRIPT"
  mkdir -p "$SALIDA" || error "No pude crear la carpeta $SALIDA"
  local OBJS=() f ext obj ELF="${SALIDA}/${NOMBRE}.elf"
  for f in *; do
    [ -f "$f" ] || continue
    ext="${f##*.}"; ext="${ext,,}"
    case "$ext" in
      c)
        obj="${SALIDA}/${f%.*}.o"
        echo "Compilando  $f..."
        "$AVR_GCC" -mmcu=${MCU} -DF_CPU=${F_CPU} ${OPT} -Wall -c "$f" -o "$obj" \
          || error "al compilar $f. No se genero el .hex."
        OBJS+=("$obj") ;;
      asm|s)
        obj="${SALIDA}/${f%.*}_asm.o"
        echo "Ensamblando $f..."
        "$AVR_GCC" -mmcu=${MCU} -DF_CPU=${F_CPU} ${OPT%%-O*} -x assembler-with-cpp -c "$f" -o "$obj" \
          || error "al ensamblar $f. No se genero el .hex."
        OBJS+=("$obj") ;;
    esac
  done
  [ ${#OBJS[@]} -gt 0 ] || error "No hay archivos .c ni .asm en $DIR_SCRIPT"

  echo "Enlazando ${OBJS[*]}..."
  "$AVR_GCC" -mmcu=${MCU} -o "$ELF" "${OBJS[@]}" || error "al enlazar. No se genero el .hex."

  local HEX; HEX="$(ruta_hex_final)"
  mkdir -p "$(dirname "$HEX")" || error "No pude crear la carpeta de $HEX"
  "$AVR_OBJCOPY" -O ihex -R .eeprom "$ELF" "$HEX" || error "al generar el .hex"
  [ -n "$AVR_SIZE" ] && { "$AVR_SIZE" --mcu=${MCU} -C "$ELF" 2>/dev/null || "$AVR_SIZE" "$ELF"; }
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
  requiere_avrdude

  local PROG PARTE="m2560" BAUD="115200"
  case "$PLACA" in
    elegoo)   PROG="stk500v2"; reset_dtr ;;
    generica) PROG="stk500v2"; reset_dtr ;;
    tjuino)   PROG="arduino"; PARTE="m1280"; BAUD="57600" ;;
    *) error "Placa desconocida '$PLACA' (./compilar.sh config)" ;;
  esac

  echo "Cargando $(basename "$HEX") a la placa $PLACA en $PUERTO..."
  # avrdude se confunde con la "C:" de las rutas en -U, por eso se usa
  # el nombre del archivo desde su propia carpeta.
  ( cd "$(dirname "$HEX")" && \
    "$AVRDUDE" -c ${PROG} -p ${PARTE} -P "${PUERTO}" -b ${BAUD} -D -U "flash:w:$(basename "$HEX"):i" ) && return 0

  if [ "$PLACA" = "generica" ]; then   # respaldo: bootloader viejo STK500v1
    echo "STK500v2 no respondio; reintentando con STK500v1 (-c arduino)..."
    ( cd "$(dirname "$HEX")" && \
      "$AVRDUDE" -c arduino -p ${PARTE} -P "${PUERTO}" -b ${BAUD} -D -U "flash:w:$(basename "$HEX"):i" ) && return 0
  fi
  error "avrdude fallo. Revisa placa/puerto con ./compilar.sh config"
}

# --------------------------------- Main --------------------------------------
ACCION="${1:-todo}"

# Con --bin: si ya habia un compilar.conf en el proyecto, se mueve a bin/
if [ "$SALIDA" != "." ] && [ ! -f "$CONF" ] && [ -f "${DIR_SCRIPT}/compilar.conf" ]; then
  mkdir -p "$DIR_SALIDA" && mv "${DIR_SCRIPT}/compilar.conf" "$CONF" \
    && echo "compilar.conf movido a ${SALIDA}/"
fi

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
  depurar)
    # -O1 y no -O0: con -O0 _delay_ms() no funciona bien (avr-gcc 4.3 no tiene -Og)
    OPT="-g -O1"; NOMBRE="debug"; RUTA_HEX=""
    compilar ;;
  cargar)   cargar "$2" ;;
  config)   configurar ;;
  ver)      echo "Proyecto: $DIR_SCRIPT"; mostrar_config ;;
  copiar)
    if [ "$SCRIPT" = "${DIR_SCRIPT}/compilar.sh" ]; then echo "Ya estas en la carpeta del script."
    else cp "$SCRIPT" "${DIR_SCRIPT}/compilar.sh" && echo "Copiado a ${DIR_SCRIPT}/compilar.sh"; fi ;;
  ayuda|-h|--help) sed -n '2,37p' "$SCRIPT" | sed 's/^# \{0,1\}//' ;;
  *) echo "Accion desconocida: $ACCION"; echo "Usa: compilar.sh [compilar|cargar|depurar|config|ver|copiar|ayuda] [--bin]"; exit 1 ;;
esac

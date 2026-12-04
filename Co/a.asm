; taller para el examen 

%include "pc_io.inc"

SECTION .bss
    num1 resd 1
    buffer resb 1
SECTION .data

global _start
SECTION .text
_start:

; Preparar registros
    mov eax, 0
    mov edi, 0
    mov ebx, 0
    mov esi, buffer

; 1.- Guardar en num1 1234FFFFh, usar direccionamiento de memoria
    mov edx, num1
    mov ebx, 0x1234FFFF
    mov dword [num1], ebx
    mov eax, [edx]
    call printHex
; 2.- Mostrar con printHex unicamente el 12h, saldra 00000012 = eax
    call salto
    mov eax, 0
    ; 1234FF12h
    mov al, byte [edx + 3]
    call printHex

; 3.- ahora mostrar el FFh(indice 1) de num1, saldra 000000FF
    call salto
    mov eax, 0
    mov al, byte [edx + 1]
    call printHex

; 4.- Sumar con add 1 a FF (indice 1) del paso 3
; 5.- Guardar el resultado de la suma en donde estaba el bute FFh
    call salto
    mov eax, 0
    add byte [edx + 1], 1

; 6.- Toma de memoria num1 y mostrarlo con printHex
    mov eax, dword [num1]
    call printHex



exit:
    call salto
    mov eax, 1
    mov ebx, 0
    int 80h

salto:
    pushad
    mov al, 13
    call putchar
    mov al, 10
    call putchar
    popad
    ret

    ;en eax el valor a convertir mostrar en hexadecimal
printHex:
    pushad
    mov edx, eax
    mov ebx, 0fh
    mov cl, 28
    .nxt: shr eax,cl
    .msk: and eax,ebx
    cmp al, 9
    jbe .menor
    add al,7
    .menor:add al,'0'
    mov byte [esi],al
    inc esi
    mov eax, edx
    cmp cl, 0
    je .print
    sub cl, 4
    cmp cl, 0
    ja .nxt
    je .msk
    .print: mov eax, 4
    mov ebx, 1
    sub esi, 8
    mov ecx, esi
    mov edx, 8
    int 80h
    popad
    ret
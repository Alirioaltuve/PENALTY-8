; Memoria: carga y almacenamiento en memoria de datos
; Carga LDI a un registro, luego STORE a memoria, luego LOAD de vuelta
; Usa direcciones 0x00 y 0x01 en memoria de datos
LDI R0, 0xAA    ; Valor a almacenar
ST  R0, 0x00    ; Almacenar en dirección 0x00 de memoria de datos
LDI R1, 0x00    ; Dirección base
LDI R2, 0x01    ; Otra dirección
LD  R3, 0x00    ; Cargar desde dirección 0x00 a R2
; Al final: R2 debería tener 0xAA, R3 también 0xAA
HALT

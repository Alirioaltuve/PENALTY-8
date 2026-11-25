; Constants: usa las constantes definidas en programa_lanzamiento.h
; MAX_X = 31, MAX_Y = 15, MAX_P = 100
; CENTRO_X = 16, CENTRO_Y = 8
; Este programa carga las constantes y las usa para calcular
LDI R0, 31      ; MAX_X (constante desde programa_lanzamiento.h)
LDI R1, 15      ; MAX_Y
LDI R2, 100     ; MAX_P
; Ahora podemos usarlos para cálculos simples
; Ejemplo: comprobar si R0 > R1
MOV R3, R0      ; Mover R0 a R3
; Demo simple: mover R0 a R4
MOV R4, R0      ; Mover R0 a R4 (usando formato MOV Rd, Rs1)
HALT
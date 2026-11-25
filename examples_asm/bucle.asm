; Bucle: suma 1 a R1 cinco veces mediante salto hacia atras
; R0 = contador, R1 = acumulador, R7 = 1 ( constante)
LDI R0, 5       ; 5 iteraciones
LDI R1, 0       ; acumulador en cero
LDI R7, 1       ; unidad para incrementar
bucle: ADD R1, R1, R7  ; R1 = R1 + 1
SUB R0, R0, R7  ; R0 = R0 - 1
JNE bucle     ; si Z=0 (R0 != 0), continúa
HALT

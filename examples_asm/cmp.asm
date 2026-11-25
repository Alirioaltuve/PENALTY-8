; Comparacion: CMP seguido de JEQ
; Resultado esperado: R5 = 1 (R0 == R1)
LDI R0, 7
LDI R1, 7
CMP R0, R1, R1  ; R0 - R1, actualiza Z y C (formato R: Rd,Rs1,Rs2)
JEQ iguales
LDI R5, 0
JMP fin
iguales: LDI R5, 1
fin: HALT
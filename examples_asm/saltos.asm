; Saltos: prueba de saltos condicionales JEQ, JNE, JGE, JLT
; Usa R0 y R1 para comparar y activar/banderas
LDI R0, 5
LDI R1, 5
CMP R0, R1, R1  ; R0 - R1, actualiza Z y C (formato R: Rd,Rs1,Rs2)
; Caso: Z=1 (R0 == R1), así JEQ debería saltar
JEQ igual
; Si no saltó, R0 != R1
LDI R1, 3
; Ahora R0=5, R1=3, R0 > R1, así C=1 (A>=B en resta) y Z=0
; JGE salta si C=1
JGE mayor
; Si no saltó, entonces A < B (no posible en este caso, pero probamos)
LDI R1, 1
; Ahora R0=5, R1=1, C=1 otra vez
JGE otro_mayor
; Etc. - probaremos JNE también
; Al final, HALT con diferentes valores en registros
HALT
igual:  ; Aqui llego si R0==R1 originalmente
; Puedo poner un valor en R3 para indicar que se cumplio la condicion
LDI R3, 1
HALT
mayor:  ; Aqui llego si R0 > R1 (C=1)
LDI R3, 2
HALT
otro_mayor: ; Caso adicional
LDI R3, 3
HALT
; Logic: demuestran operaciones AND y OR a nivel de bits
; R0 = 0xF0 (11110000), R1 = 0x0F (00001111)
; Despues AND: R2 = 0x00, OR: R3 = 0xFF
LDI R0, 0xF0
LDI R1, 0x0F
AND R2, R0, R1  ; R2 = R0 & R1 = 0x00
OR  R3, R0, R1  ; R3 = R0 | R1 = 0xFF
; Mostrar resultado: los registros quedaran con esos valores
HALT

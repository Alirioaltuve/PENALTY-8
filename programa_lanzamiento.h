// [PROGRAMA] programa_lanzamiento.h - programa de STRIKER-8
// 99 palabras de 16 bits: lee entradas, calcula el disparo, manda
// 5 bytes al buzon, guarda los 6 de respuesta y acaba en HALT.
// El reset no borra la memoria: se carga una vez al arrancar.

#ifndef STRIKER_PROGRAMA_LANZAMIENTO_H
#define STRIKER_PROGRAMA_LANZAMIENTO_H

#include <cstdint>
#include <cstddef>

// ~[PROGRAMA] 99 palabras de 16 bits (13 filas de 8 y una de 3)
static const uint16_t programa_striker[] = {
    /* palabras  0- 7 */ 0x5000, 0x5101, 0x5202, 0x5303, 0x46EA, 0x3078, 0x680A, 0x40E7,
    /* palabras  8-15 */ 0x41E8, 0x42E9, 0x47E0, 0x301C, 0x900E, 0x08E0, 0x47E1, 0x303C,
    /* palabras 16-23 */ 0x9012, 0x09E0, 0x47E2, 0x305C, 0x9016, 0x0AE0, 0x0C40, 0x1484,
    /* palabras 24-31 */ 0x47E2, 0x309C, 0x901C, 0x0CE0, 0x42E3, 0x3008, 0x7822, 0x0E40,
    /* palabras 32-39 */ 0x1EC0, 0x6024, 0x0E00, 0x1EC8, 0x42E4, 0x3028, 0x782A, 0x0F40,
    /* palabras 40-47 */ 0x1FE4, 0x602C, 0x0F20, 0x1FE8, 0x45E5, 0x15B8, 0x15BC, 0x42E2,
    /* palabras 48-55 */ 0x1A50, 0x15A8, 0x4810, 0x4911, 0x4D12, 0x4C13, 0x4E14, 0x4F15,
    /* palabras 56-63 */ 0x42E6, 0x4A16, 0x3A00, 0x4A38, 0x42E6, 0x5A19, 0x581A, 0x591B,
    /* palabras 64-71 */ 0x5D1C, 0x5C1D, 0x3A01, 0x5A10, 0x3B40, 0x3E00, 0x5211, 0x3058,
    /* palabras 72-79 */ 0x704F, 0x3E01, 0x1B78, 0x3E00, 0x3078, 0x7046, 0x6062, 0x521E,
    /* palabras 80-87 */ 0x4A30, 0x521F, 0x4A31, 0x5220, 0x4A32, 0x5221, 0x4A33, 0x5222,
    /* palabras 88-95 */ 0x4A34, 0x5223, 0x4A35, 0x5217, 0x4A36, 0x5218, 0x4A37, 0x3A01,
    /* palabras 96-98 */ 0x4A38, 0x5A11, 0x9800
};

// [PROGRAMA] Numero de palabras (99)
static const size_t TAMANO_PROGRAMA_STRIKER =
    sizeof(programa_striker) / sizeof(programa_striker[0]);

// [MEMORIA] Resultados del calculo en memoria de datos (0x10..0x16)
enum DireccionResultadoStriker {
    RES_X  = 0x10, ///< coordenada X final
    RES_Y  = 0x11, ///< coordenada Y final
    RES_T  = 0x12, ///< tiempo de vuelo
    RES_P  = 0x13, ///< potencia final
    RES_DX = 0x14, ///< distancia horizontal al centro
    RES_DY = 0x15, ///< distancia vertical al centro
    RES_ID = 0x16  ///< identificador del mensaje (0xA1)
};

// [MAILBOX] Respuesta del portero y ticks (0x30..0x38)
enum DireccionRespuestaStriker {
    RES_RESPUESTA_0 = 0x30, ///< respuesta byte 0
    RES_RESPUESTA_1 = 0x31, ///< respuesta byte 1
    RES_RESPUESTA_2 = 0x32, ///< respuesta byte 2
    RES_RESPUESTA_3 = 0x33, ///< respuesta byte 3
    RES_RESPUESTA_4 = 0x34, ///< respuesta byte 4
    RES_RESPUESTA_5 = 0x35, ///< respuesta byte 5
    RES_TICKS_L     = 0x36, ///< reaction_ticks, byte bajo
    RES_TICKS_H     = 0x37, ///< reaction_ticks, byte alto
    RES_ESTADO      = 0x38  ///< 0 = timeout, 1 = respuesta recibida
};

// [MAILBOX] ID del mensaje (0xA1); vuelve como eco
static const unsigned ID_MENSAJE_STRIKER = 0xA1;

// [MAILBOX] Peticion 5 bytes, respuesta 6 bytes
static const unsigned TAMANO_PETICION_STRIKER  = 5;
static const unsigned TAMANO_RESPUESTA_STRIKER = 6;

// [ISA] Puertos de entrada del usuario (0x00..0x03)
enum PuertoEntradaStriker {
    PUERTO_X        = 0x00,
    PUERTO_Y        = 0x01,
    PUERTO_POTENCIA = 0x02,
    PUERTO_MODO     = 0x03
};

// [MAILBOX] Mapa del buzon local (0x10..0x25)
enum PuertoMailboxStriker {
    MB_REQ      = 0x10, ///< W: 1 inicia la peticion.  R: transaccion activa
    MB_ACK      = 0x11, ///< R: respuesta completa.  W: 1 confirma y limpia ACK
    MB_STATE    = 0x12, ///< R: bit0 busy, bit1 pendiente, bit2 listo, bit3 error
    MB_REQ_IDX  = 0x13, ///< W/R: indice 0..4 para REQ_DATA
    MB_REQ_DATA = 0x14, ///< W/R: byte de peticion seleccionado
    MB_RESP_IDX = 0x15, ///< W/R: indice 0..5 para RESP_DATA
    MB_RESP_DATA= 0x16, ///< R: byte de respuesta seleccionado
    MB_TICKS_L  = 0x17, ///< R: reaction_ticks, byte bajo
    MB_TICKS_H  = 0x18, ///< R: reaction_ticks, byte alto
    MB_REQ_0    = 0x19, ///< W/R: peticion byte 0
    MB_REQ_1    = 0x1A, ///< W/R: peticion byte 1
    MB_REQ_2    = 0x1B, ///< W/R: peticion byte 2
    MB_REQ_3    = 0x1C, ///< W/R: peticion byte 3
    MB_REQ_4    = 0x1D, ///< W/R: peticion byte 4
    MB_RESP_0   = 0x1E, ///< R: respuesta byte 0
    MB_RESP_1   = 0x1F, ///< R: respuesta byte 1
    MB_RESP_2   = 0x20, ///< R: respuesta byte 2
    MB_RESP_3   = 0x21, ///< R: respuesta byte 3
    MB_RESP_4   = 0x22, ///< R: respuesta byte 4
    MB_RESP_5   = 0x23, ///< R: respuesta byte 5
    MB_CLEAR    = 0x24, ///< W: 1 limpia todo el buzon
    MB_IRQ      = 0x25  ///< R: 1 si hay respuesta lista
};

// [PROGRAMA] Constante del banco: direccion y valor
struct ConstanteStriker {
    uint8_t direccion;
    uint8_t valor;
};

// [PROGRAMA] Rejilla 32x16, centro y valores automaticos
static const ConstanteStriker constantes_striker[] = {
    { 0xE0, 31  }, // MAX_X
    { 0xE1, 15  }, // MAX_Y
    { 0xE2, 100 }, // MAX_P
    { 0xE3, 16  }, // CENTRO_X
    { 0xE4, 8   }, // CENTRO_Y
    { 0xE5, 20  }, // BASE_T
    { 0xE6, 0xA1}, // ID del mensaje
    { 0xE7, 28  }, // AUTO_X (esquina automatica)
    { 0xE8, 12  }, // AUTO_Y
    { 0xE9, 90  }, // AUTO_P
    { 0xEA, 0   }  // CERO
};

// [PROGRAMA] Numero de constantes (11)
static const size_t NUM_CONSTANTES_STRIKER =
    sizeof(constantes_striker) / sizeof(constantes_striker[0]);

#endif // STRIKER_PROGRAMA_LANZAMIENTO_H
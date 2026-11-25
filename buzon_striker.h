// ============================================================
// [MAILBOX] buzon_striker.h - buzon REQ/ACK de STRIKER-8
// Mapa 0x10..0x25, peticion de 5 bytes, respuesta de 6 y reaction_ticks.
// Es la interfaz que PuentePenalty8 traduce hacia GOALKEEPER-8.
// ============================================================

#ifndef STRIKER_BUZON_STRIKER_H
#define STRIKER_BUZON_STRIKER_H

#include <systemc.h>
#include <cstdint>

// ---- [MAILBOX] Buzon REQ/ACK con GOALKEEPER-8; peticion 5 bytes, respuesta 6 ----
// [MAILBOX] REQ 0x10, ACK 0x11, STATE 0x12, indices 0x13..0x16.
// [MAILBOX] Ticks 0x17/0x18, peticion 0x19..0x1D, respuesta 0x1E..0x23.
// [MAILBOX] CLEAR 0x24, IRQ 0x25. Los 6 bytes llegan en orden 0..5.
// [MAILBOX] Flujo: escribir 5 bytes, REQ=1, leer 6 bytes y ACK=1.
// [MAILBOX] reaction_ticks: ciclos desde REQ hasta el primer byte.
SC_MODULE(CommunicationMailbox) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    // Lado CPU
    sc_in<bool>        escribe;         ///< la CPU escribe un puerto
    sc_in<sc_uint<8>>  puerto;          ///< numero de puerto
    sc_in<sc_uint<8>>  dato_escritura;  ///< byte escrito
    sc_out<sc_uint<8>> dato_lectura;    ///< lectura combinacional

    // Lado GOALKEEPER-8 (el puente lo traduce al bus st_*)
    sc_out<bool>        req_valid;      ///< pulso: peticion lista
    sc_out<sc_uint<8>>  req_byte[5];    ///< bytes 0..4 de la peticion
    sc_in<bool>         resp_valid;     ///< llega un byte de respuesta
    sc_in<sc_uint<3>>   resp_indice;    ///< indice 0..5
    sc_in<sc_uint<8>>   resp_dato;      ///< byte de respuesta
    sc_out<sc_uint<8>>  resp_byte[6];   ///< bytes 0..5 de la respuesta
    sc_out<bool>        busy;           ///< transaccion en curso
    sc_out<bool>        resp_ready;     ///< respuesta completa (ACK)
    sc_out<bool>        error;          ///< error de protocolo
    sc_out<sc_uint<16>> reaction_ticks; ///< ciclos hasta la primera respuesta

    SC_CTOR(CommunicationMailbox) {
        limpiar_estado();
        SC_METHOD(procesar);
        sensitive << clk.pos();
        dont_initialize();
    }

    /// [MAILBOX] Procesa escrituras, respuestas y el contador de ticks.
    void procesar();

    /// [MAILBOX] Lectura combinacional de un puerto.
    unsigned leer(unsigned p) const;

    /// [MAILBOX] Byte i de la peticion; fuera de rango da 0.
    unsigned contenido_solicitud(unsigned i) const {
        return (i < 5) ? req[i] : 0u;
    }

    /// [MAILBOX] Byte i de la respuesta; fuera de rango da 0.
    unsigned contenido_respuesta(unsigned i) const {
        return (i < 6) ? resp[i] : 0u;
    }

    /// [MAILBOX] True si ya hay los 5 bytes de peticion.
    bool solicitud_completa() const { return req_mask == 0x1Fu; }

    /// [MAILBOX] True si la respuesta de 6 bytes esta completa.
    bool respuesta_completa() const { return listo_reg; }

    /// [MAILBOX] True si hubo error de protocolo.
    bool hay_error() const { return error_reg; }

    /// [MAILBOX] Valor actual de reaction_ticks.
    unsigned valor_ticks() const { return ticks_reg; }

private:
    uint8_t  req[5];          ///< bytes de la peticion
    uint8_t  resp[6];         ///< bytes de la respuesta
    unsigned req_mask;        ///< bit i = byte i escrito
    unsigned req_idx;         ///< indice para REQ_DATA
    unsigned resp_idx;        ///< indice para RESP_DATA
    unsigned resp_count;      ///< bytes recibidos (0..6)
    bool     busy_reg;        ///< transaccion activa
    bool     pendiente;       ///< REQ aceptada, falta respuesta
    bool     listo_reg;       ///< respuesta completa (ACK)
    bool     error_reg;       ///< error hasta CLEAR
    bool     ticks_congelados; ///< ticks ya congelados
    uint16_t ticks_reg;       ///< valor de reaction_ticks

    /// [MAILBOX] Deja el buzon en su estado inicial.
    void limpiar_estado();
};

#endif // STRIKER_BUZON_STRIKER_H
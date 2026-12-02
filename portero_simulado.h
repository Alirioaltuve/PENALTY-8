// ============================================================
// [PRUEBAS] portero_simulado.h - portero de apoyo para la demo
// [MAILBOX] Ve el pulso REQ y entrega 6 bytes en orden con ACK.
// NO es el GOALKEEPER-8 real; solo responde a STRIKER-8 en las pruebas.
// ============================================================

#ifndef STRIKER_PORTERO_SIMULADO_H
#define STRIKER_PORTERO_SIMULADO_H

#include <systemc.h>
#include <cstdint>

// ---- [MAILBOX] Portero simulado: 6 bytes, retardo y habilitacion ----
SC_MODULE(RespondedorPortero) {
    sc_in<bool> clk, reset, req_valid;
    sc_out<bool> resp_valid;
    sc_out<sc_uint<3>> resp_indice;
    sc_out<sc_uint<8>> resp_dato;

    uint8_t datos[6];
    int retardo, espera, indice;
    bool habilitado, arrancar, activo;

    SC_CTOR(RespondedorPortero) {
        for (int i = 0; i < 6; ++i) datos[i] = 0;
        retardo = 2; espera = 0; indice = 0;
        habilitado = true; arrancar = false; activo = false;

        SC_METHOD(despertar);
        sensitive << req_valid.pos();
        dont_initialize();
        SC_METHOD(procesar);
        sensitive << clk.pos();
        dont_initialize();
    }

    // [MAILBOX] Fija los 6 bytes, el retardo y si el portero responde.
    void configurar(const uint8_t* d, int r, bool habilitar_portero) {
        for (int i = 0; i < 6; ++i) datos[i] = d[i];
        retardo = r;
        habilitado = habilitar_portero;
        activo = false;
        arrancar = false;
    }

    // [PRUEBAS] Activa o desactiva las respuestas del portero.
    void habilitar(bool valor) {
        habilitado = valor;
        if (!habilitado) { activo = false; arrancar = false; }
    }

    void despertar() { if (habilitado) arrancar = true; }

    void procesar() {
        if (reset.read()) {
            activo = false; arrancar = false; espera = 0; indice = 0;
            resp_valid.write(false); resp_indice.write(0); resp_dato.write(0);
            return;
        }

        resp_valid.write(false);
        if (arrancar && !activo) {
            arrancar = false; activo = true; espera = retardo; indice = 0;
        }
        if (!activo) return;
        if (espera > 0) { --espera; return; }

        if (indice < 6) {
            resp_indice.write(indice);
            resp_dato.write(datos[indice]);
            resp_valid.write(true);
            ++indice;
            if (indice == 6) activo = false;
        }
    }
};

#endif // STRIKER_PORTERO_SIMULADO_H
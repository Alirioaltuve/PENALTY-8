# ============================================================
# [STRIKER-8] Makefile del computador y sus pruebas
#   make        compila pruebas_striker
#   make run    pasa los 15 grupos (561 comprobaciones)
#   make asm    ensambla y ejecuta programa.asm
# ============================================================

# [MAKE] Fuentes, cabeceras y fichero .asm por defecto.
CXX        ?= g++
PKG_CONFIG ?= pkg-config

PRUEBAS   := pruebas_striker
# Un .cpp por modulo: CPU, ALU, control, registros, memorias y buzon.
FUENTES   := cpu_striker.cpp alu8.cpp unidad_control.cpp \
             banco_registros.cpp memorias.cpp buzon_striker.cpp \
             ensamblador_asm.cpp pruebas_striker.cpp
CABECERAS := $(wildcard *.h)
ASM       ?= programa.asm

# [MAKE] Windows con SystemC 2.3.4; Linux con pkg-config.
ifeq ($(OS),Windows_NT)
  EXE             := .exe
  SYSTEMC_HOME    ?= C:/SystemC/systemc-2.3.4
  SYSTEMC_CFLAGS  ?= -I$(SYSTEMC_HOME)/src
  SYSTEMC_LDFLAGS ?= -L$(SYSTEMC_HOME)/build_mingw/src/.libs
  SYSTEMC_LIBS    ?= -lsystemc -lws2_32
  CXXSTD          ?= -std=c++20
else
  EXE :=
  ifeq ($(shell $(PKG_CONFIG) --exists systemc 2>/dev/null && echo yes),yes)
    SYSTEMC_CFLAGS  := $(shell $(PKG_CONFIG) --cflags systemc)
    SYSTEMC_LIBDIR  :=
    SYSTEMC_LIBS    := $(shell $(PKG_CONFIG) --libs systemc)
  else
    SYSTEMC_CFLAGS  :=
    SYSTEMC_LIBDIR  :=
    SYSTEMC_LIBS    := -lsystemc -lpthread
  endif
  SYSTEMC_LDFLAGS :=
  CXXSTD          ?= -std=c++17
endif

# [MAKE] Optimizacion y avisos.
CXXFLAGS := $(CXXSTD) -O2 -Wall -Wextra $(SYSTEMC_CFLAGS)

# ---- [STRIKER-8] Un solo binario para pruebas y ensamblador ----
all: $(PRUEBAS)$(EXE)

$(PRUEBAS)$(EXE): $(FUENTES) $(CABECERAS)
	$(CXX) $(CXXFLAGS) $(FUENTES) -o $@ $(SYSTEMC_LDFLAGS) $(SYSTEMC_LIBS)

# [PRUEBAS] Bateria completa.
run: $(PRUEBAS)$(EXE)
	./$(PRUEBAS)$(EXE)

# [ENSAMBLADOR] Dos pasadas y ejecucion hasta HALT.
# Si ASM contiene una barra (/), se usa la ruta directamente.
# De lo contrario, se busca primero en examples_asm/ y si no hay
# alli, se usa la ruta proporcionada como fallback.
asm: $(PRUEBAS)$(EXE)
	@if echo "$(ASM)" | grep -q "/"; then \
		./$(PRUEBAS)$(EXE) "$(ASM)"; \
	else \
		if [ -f "examples_asm/$(ASM)" ]; then \
			./$(PRUEBAS)$(EXE) "examples_asm/$(ASM)"; \
		else \
			./$(PRUEBAS)$(EXE) "$(ASM)"; \
		fi; \
	fi

# ---- [LIMPIEZA] ----
clean:
ifeq ($(OS),Windows_NT)
	-@if exist $(PRUEBAS).exe del /Q $(PRUEBAS).exe
	-@if exist $(PRUEBAS) del /Q $(PRUEBAS)
else
	-$(RM) $(PRUEBAS)
endif

.PHONY: all run asm clean
#ifndef DATOS_DEMO_H
#define DATOS_DEMO_H

#include "sqlite3.h"

/*
 * Carga datos de ejemplo (equipos, productos, mantenimientos y movimientos) para
 * probar y demostrar el programa. Pide confirmacion y no se repite si ya estan cargados.
 */
void demo_cargar(sqlite3 *db);

#endif

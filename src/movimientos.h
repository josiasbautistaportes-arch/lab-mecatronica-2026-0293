#ifndef MOVIMIENTOS_H
#define MOVIMIENTOS_H

#include "sqlite3.h"

/* Muestra el submenu de movimientos de inventario y atiende sus opciones hasta volver. */
void movimientos_menu(sqlite3 *db);

#endif

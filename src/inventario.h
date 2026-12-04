#ifndef INVENTARIO_H
#define INVENTARIO_H

#include "sqlite3.h"

/* Muestra el submenu de inventario y atiende sus opciones hasta que se elija volver. */
void inventario_menu(sqlite3 *db);

#endif

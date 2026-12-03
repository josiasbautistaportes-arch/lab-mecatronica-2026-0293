#ifndef MANTENIMIENTO_H
#define MANTENIMIENTO_H

#include "sqlite3.h"

/* Muestra el submenu de mantenimiento y atiende sus opciones hasta que se elija volver. */
void mantenimiento_menu(sqlite3 *db);

#endif

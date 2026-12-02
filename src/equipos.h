#ifndef EQUIPOS_H
#define EQUIPOS_H

#include "sqlite3.h"

/* Muestra el submenu de equipos y atiende sus opciones hasta que se elija volver. */
void equipos_menu(sqlite3 *db);

#endif

#ifndef REPORTES_H
#define REPORTES_H

#include "sqlite3.h"

/* Muestra el submenu de reportes y atiende sus opciones hasta que se elija volver. */
void reportes_menu(sqlite3 *db);

#endif

#ifndef DB_H
#define DB_H

#include "sqlite3.h"

/*
 * Abre (o crea) la base de datos en 'ruta', activa las claves foraneas
 * y crea las tablas, triggers e indices si todavia no existen.
 * Devuelve 0 si todo salio bien. Si algo falla, muestra el error,
 * deja *db en NULL y devuelve 1.
 */
int db_abrir(sqlite3 **db, const char *ruta);

/* Cierra la conexion (acepta NULL sin problema). */
void db_cerrar(sqlite3 *db);

#endif

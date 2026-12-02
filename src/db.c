#include <stdio.h>
#include "db.h"
#include "esquema.h"

/* Comprueba que SQLite tenga realmente activadas las claves foraneas. */
static int claves_foraneas_activas(sqlite3 *db) {
    sqlite3_stmt *st = NULL;
    int activas = 0;

    if (sqlite3_prepare_v2(db, "PRAGMA foreign_keys;", -1, &st, NULL) != SQLITE_OK) {
        return 0;
    }
    if (sqlite3_step(st) == SQLITE_ROW) {
        activas = sqlite3_column_int(st, 0);
    }
    sqlite3_finalize(st);
    return activas == 1;
}

int db_abrir(sqlite3 **db, const char *ruta) {
    char *mensaje = NULL;

    if (sqlite3_open(ruta, db) != SQLITE_OK) {
        fprintf(stderr, "Error: no se pudo abrir la base de datos '%s': %s\n",
                ruta, sqlite3_errmsg(*db));
        sqlite3_close(*db);
        *db = NULL;
        return 1;
    }

    /* SQLite NO aplica las claves foraneas por defecto: se activan en cada conexion. */
    if (sqlite3_exec(*db, "PRAGMA foreign_keys = ON;", NULL, NULL, &mensaje) != SQLITE_OK) {
        fprintf(stderr, "Error al activar las claves foraneas: %s\n", mensaje);
        sqlite3_free(mensaje);
        db_cerrar(*db);
        *db = NULL;
        return 1;
    }
    if (!claves_foraneas_activas(*db)) {
        fprintf(stderr, "Error: las claves foraneas no quedaron activadas.\n");
        db_cerrar(*db);
        *db = NULL;
        return 1;
    }

    /* Crear tablas, triggers e indices (usan IF NOT EXISTS: es seguro repetirlo). */
    if (sqlite3_exec(*db, ESQUEMA_SQL, NULL, NULL, &mensaje) != SQLITE_OK) {
        fprintf(stderr, "Error al crear el esquema: %s\n", mensaje);
        sqlite3_free(mensaje);
        db_cerrar(*db);
        *db = NULL;
        return 1;
    }

    return 0;
}

void db_cerrar(sqlite3 *db) {
    if (db != NULL) {
        sqlite3_close(db);
    }
}

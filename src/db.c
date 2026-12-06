#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include "db.h"
#include "esquema.h"

/*
 * Crea la carpeta que contendra la base de datos (por ejemplo "data" en "data/laboratorio.db")
 * si todavia no existe. Asi el programa funciona aunque se ejecute desde otra carpeta o
 * desde un ZIP recien descomprimido. Si no se puede crear, sqlite3_open informara el error.
 */
static void crear_carpeta_de(const char *ruta) {
    char carpeta[260];
    const char *barra = strrchr(ruta, '/');
    size_t n;

    if (barra == NULL) {
        return;                              /* la ruta no incluye carpeta */
    }
    n = (size_t)(barra - ruta);
    if (n == 0 || n >= sizeof carpeta) {
        return;
    }
    memcpy(carpeta, ruta, n);
    carpeta[n] = '\0';
#ifdef _WIN32
    _mkdir(carpeta);
#else
    mkdir(carpeta, 0755);
#endif
}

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

    crear_carpeta_de(ruta);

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
